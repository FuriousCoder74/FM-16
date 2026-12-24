// Bluetooth protocol pieces for FM-16 OS that need no Linux interfaces, so
// the desktop tests can run them: advertising and inquiry data, the bond
// file, the kernel's management-interface key records, a GATT client that
// finds a HID-over-GATT device's report map and reports and turns its
// notifications into HID input reports, and an SDP client that reads a
// classic Bluetooth HID device's descriptor.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace pi::bt {
using Bytes = std::vector<std::uint8_t>;

inline void put16(Bytes &b, unsigned v) {
    b.push_back(std::uint8_t(v));
    b.push_back(std::uint8_t(v >> 8));
}
inline unsigned get16(const std::uint8_t *p) { return p[0] | p[1] << 8; }

// Management-interface address types: 0 classic (BR/EDR), 1 LE public, 2 LE random.
constexpr std::uint8_t bredr = 0, lePublic = 1, leRandom = 2;

struct Address {
    std::array<std::uint8_t, 6> b{}; // little endian, as on the air
    std::uint8_t type = lePublic;
    bool operator==(const Address &o) const { return b == o.b && type == o.type; }
    bool operator<(const Address &o) const { return b != o.b ? b < o.b : type < o.type; }
    std::string text() const {
        char s[18];
        snprintf(s, sizeof s, "%02X:%02X:%02X:%02X:%02X:%02X", b[5], b[4], b[3], b[2], b[1], b[0]);
        return s;
    }
    static std::optional<Address> parse(const std::string &s, int type) {
        Address a;
        unsigned v[6];
        if (s.size() != 17 || sscanf(s.c_str(), "%2x:%2x:%2x:%2x:%2x:%2x", &v[5], &v[4], &v[3], &v[2], &v[1],
                                     &v[0]) != 6)
            return std::nullopt;
        for (int i = 0; i < 6; ++i) a.b[i] = std::uint8_t(v[i]);
        if (type != bredr && type != lePublic && type != leRandom) return std::nullopt;
        a.type = std::uint8_t(type);
        return a;
    }
    bool classic() const { return type == bredr; }
    void write(Bytes &out) const {
        out.insert(out.end(), b.begin(), b.end());
        out.push_back(type);
    }
    static Address read(const std::uint8_t *p) {
        Address a;
        std::copy_n(p, 6, a.b.begin());
        a.type = p[6];
        return a;
    }
};

// What a device's advertising and scan response data say about it.
struct Advert {
    std::string name;
    bool discoverable = false; // general or limited discoverable: ready to pair
    int flags = -1;            // the flags field, -1 when absent
    bool hid = false;          // lists the HID service (0x1812)
    unsigned appearance = 0;
    unsigned deviceClass = 0;  // classic Bluetooth class of device, 0 when absent
};

inline Advert parseAdvert(const std::uint8_t *p, size_t n) {
    Advert a;
    for (size_t i = 0; i < n;) {
        size_t len = p[i];
        if (!len || i + 1 + len > n) break;
        std::uint8_t type = p[i + 1];
        const std::uint8_t *d = p + i + 2;
        size_t dn = len - 1;
        if (type == 0x01 && dn >= 1) {
            a.flags = d[0];
            a.discoverable = d[0] & 0x03;
        }
        if ((type == 0x02 || type == 0x03) && dn >= 2)
            for (size_t k = 0; k + 1 < dn; k += 2)
                if (get16(d + k) == 0x1812) a.hid = true;
        if ((type == 0x08 || type == 0x09) && (type == 0x09 || a.name.empty()))
            a.name.assign(reinterpret_cast<const char *>(d), dn);
        if (type == 0x19 && dn >= 2) a.appearance = get16(d);
        if (type == 0x0D && dn >= 3) a.deviceClass = d[0] | d[1] << 8 | d[2] << 16;
        i += 1 + len;
    }
    return a;
}

// The HID appearance category (0x03C0-0x03CF): keyboard 0x03C1, mouse 0x03C2,
// joystick 0x03C3, gamepad 0x03C4, and tablets, card readers and the like.
inline bool hidAppearance(unsigned appearance) { return (appearance >> 6) == 0x0F; }

// What to call a device that has not sent a name.
inline const char *kindName(unsigned appearance) {
    switch (appearance) {
    case 0x03C1: return "keyboard";
    case 0x03C2: return "mouse";
    case 0x03C3:
    case 0x03C4: return "controller";
    default: return "device";
    }
}

// A HID device waiting to pair: discoverable, and listing the HID service or
// a HID appearance (a keyboard, mouse, joystick or gamepad). A device named as
// an Xbox controller counts whatever its flags say: the user has just asked
// to pair.
inline bool pairable(const Advert &a) {
    bool gamepad = a.appearance == 0x03C4 || a.appearance == 0x03C3;
    if (a.name.rfind("Xbox", 0) == 0 && (a.hid || gamepad || a.name.find("Controller") != std::string::npos))
        return true;
    return a.discoverable && (a.hid || hidAppearance(a.appearance));
}

// Classic Bluetooth class of device: the major class (bits 8-12) is 5 for
// peripherals, whose minor class says keyboard (0x40), pointing device (0x80),
// both (0xC0), joystick (0x04) or gamepad (0x08).
inline bool peripheralClass(unsigned cod) { return ((cod >> 8) & 0x1F) == 5; }
inline bool keyboardClass(unsigned cod) { return peripheralClass(cod) && (cod & 0x40); }
inline const char *className(unsigned cod) {
    if (!peripheralClass(cod)) return "device";
    if (cod & 0x40) return "keyboard";
    if (cod & 0x80) return "mouse";
    unsigned minor = (cod >> 2) & 0x0F;
    return minor == 1 || minor == 2 ? "controller" : "device";
}

// A classic device answering an inquiry is discoverable already: a keyboard,
// mouse or game controller among them is ready to pair. Other peripherals
// (remote controls, card readers, pen tablets) are left alone.
inline bool classicPairable(const Advert &a) {
    return peripheralClass(a.deviceClass) && std::string(className(a.deviceClass)) != "device";
}

// A long term key, as the kernel reports and reloads it (mgmt_ltk_info).
struct Ltk {
    std::uint8_t keyType = 0, central = 0, encSize = 16;
    std::uint16_t ediv = 0;
    std::uint64_t rand = 0;
    std::array<std::uint8_t, 16> value{};
    bool operator==(const Ltk &o) const {
        return keyType == o.keyType && central == o.central && encSize == o.encSize && ediv == o.ediv &&
               rand == o.rand && value == o.value;
    }
};

// A classic link key, as the kernel reports and reloads it (mgmt_link_key_info).
struct LinkKey {
    std::uint8_t keyType = 0, pinLength = 0;
    std::array<std::uint8_t, 16> value{};
    bool operator==(const LinkKey &o) const {
        return keyType == o.keyType && pinLength == o.pinLength && value == o.value;
    }
};

// What a classic HID device's SDP records say: the report descriptor and the
// fields the kernel's HIDP driver takes with it.
struct HidRecord {
    Bytes descriptor;
    std::uint16_t vendor = 0, product = 0, version = 0, parser = 0x0111;
    std::uint8_t subclass = 0, country = 0;
    std::string name; // the HID service name, if any
    bool operator==(const HidRecord &o) const {
        return descriptor == o.descriptor && vendor == o.vendor && product == o.product && version == o.version &&
               parser == o.parser && subclass == o.subclass && country == o.country;
    }
};

// One bonded device, by identity address: LE keys, or a classic link key and
// the HID record read when it paired (so a reconnection needs no SDP).
struct Bond {
    Address addr;
    std::string name;
    std::vector<Ltk> ltks;
    std::optional<std::array<std::uint8_t, 16>> irk;
    std::optional<LinkKey> linkKey = std::nullopt;
    std::optional<HidRecord> hid = std::nullopt;
};

constexpr size_t ltkInfoSize = 36, irkInfoSize = 23, linkKeyInfoSize = 25;

inline void writeLinkKey(Bytes &out, const Address &a, const LinkKey &k) {
    a.write(out);
    out.push_back(k.keyType);
    out.insert(out.end(), k.value.begin(), k.value.end());
    out.push_back(k.pinLength);
}

inline std::pair<Address, LinkKey> readLinkKey(const std::uint8_t *p) {
    LinkKey k;
    k.keyType = p[7];
    std::copy_n(p + 8, 16, k.value.begin());
    k.pinLength = p[24];
    return {Address::read(p), k};
}

inline void writeLtk(Bytes &out, const Address &a, const Ltk &k) {
    a.write(out);
    out.push_back(k.keyType);
    out.push_back(k.central);
    out.push_back(k.encSize);
    put16(out, k.ediv);
    for (int i = 0; i < 8; ++i) out.push_back(std::uint8_t(k.rand >> (8 * i)));
    out.insert(out.end(), k.value.begin(), k.value.end());
}

inline std::pair<Address, Ltk> readLtk(const std::uint8_t *p) {
    Ltk k;
    k.keyType = p[7];
    k.central = p[8];
    k.encSize = p[9];
    k.ediv = std::uint16_t(get16(p + 10));
    for (int i = 0; i < 8; ++i) k.rand |= std::uint64_t(p[12 + i]) << (8 * i);
    std::copy_n(p + 20, 16, k.value.begin());
    return {Address::read(p), k};
}

inline std::string hex(const std::uint8_t *p, size_t n) {
    std::string s;
    char b[3];
    for (size_t i = 0; i < n; ++i) {
        snprintf(b, sizeof b, "%02x", p[i]);
        s += b;
    }
    return s;
}

inline bool unhex(const std::string &s, std::uint8_t *out, size_t n) {
    if (s.size() != 2 * n) return false;
    for (size_t i = 0; i < n; ++i) {
        unsigned v;
        if (sscanf(s.c_str() + 2 * i, "%2x", &v) != 1) return false;
        out[i] = std::uint8_t(v);
    }
    return true;
}

// The bond file is plain text on the FAT partition:
//   device <address> <type> <name...>
//   ltk <address> <type> <key type> <central> <size> <ediv> <rand> <value>
//   irk <address> <type> <value>
//   linkkey <address> <type> <key type> <pin length> <value>
//   hid <address> <type> <vendor> <product> <version> <parser> <subclass> <country> <descriptor>
inline std::string saveBonds(const std::vector<Bond> &bonds) {
    std::ostringstream o;
    o << "# FM-16 Bluetooth devices, written by FM-16 OS. Delete this file to\n"
         "# forget them all, or use Bluetooth devices in the FM-16 menu.\n";
    for (auto &b : bonds) {
        auto who = b.addr.text() + " " + std::to_string(b.addr.type);
        o << "device " << who << " " << (b.name.empty() ? "Controller" : b.name) << "\n";
        for (auto &k : b.ltks) {
            std::uint8_t r[8];
            for (int i = 0; i < 8; ++i) r[i] = std::uint8_t(k.rand >> (8 * i));
            o << "ltk " << who << " " << int(k.keyType) << " " << int(k.central) << " " << int(k.encSize) << " "
              << k.ediv << " " << hex(r, 8) << " " << hex(k.value.data(), 16) << "\n";
        }
        if (b.irk) o << "irk " << who << " " << hex(b.irk->data(), 16) << "\n";
        if (b.linkKey)
            o << "linkkey " << who << " " << int(b.linkKey->keyType) << " " << int(b.linkKey->pinLength) << " "
              << hex(b.linkKey->value.data(), 16) << "\n";
        if (b.hid)
            o << "hid " << who << " " << b.hid->vendor << " " << b.hid->product << " " << b.hid->version << " "
              << b.hid->parser << " " << int(b.hid->subclass) << " " << int(b.hid->country) << " "
              << hex(b.hid->descriptor.data(), b.hid->descriptor.size()) << "\n";
    }
    return o.str();
}

inline std::vector<Bond> loadBonds(const std::string &text) {
    std::vector<Bond> bonds;
    std::istringstream in(text);
    std::string line;
    auto find = [&](const Address &a) -> Bond * {
        for (auto &b : bonds)
            if (b.addr == a) return &b;
        return nullptr;
    };
    while (std::getline(in, line)) {
        std::istringstream f(line);
        std::string kind, addr;
        int type = 0;
        if (!(f >> kind >> addr >> type) || kind[0] == '#') continue;
        auto a = Address::parse(addr, type);
        if (!a) continue;
        if (kind == "device") {
            std::string name;
            std::getline(f >> std::ws, name);
            if (!find(*a)) bonds.push_back({*a, name, {}, std::nullopt});
        } else if (kind == "ltk") {
            Bond *b = find(*a);
            int keyType, central, size;
            unsigned ediv;
            std::string rand, value;
            Ltk k;
            std::uint8_t r[8];
            if (!b || !(f >> keyType >> central >> size >> ediv >> rand >> value) || !unhex(rand, r, 8) ||
                !unhex(value, k.value.data(), 16))
                continue;
            k.keyType = std::uint8_t(keyType);
            k.central = std::uint8_t(central);
            k.encSize = std::uint8_t(size);
            k.ediv = std::uint16_t(ediv);
            for (int i = 0; i < 8; ++i) k.rand |= std::uint64_t(r[i]) << (8 * i);
            b->ltks.push_back(k);
        } else if (kind == "irk") {
            Bond *b = find(*a);
            std::string value;
            std::array<std::uint8_t, 16> v{};
            if (b && f >> value && unhex(value, v.data(), 16)) b->irk = v;
        } else if (kind == "linkkey") {
            Bond *b = find(*a);
            int keyType, pin;
            std::string value;
            LinkKey k;
            if (b && f >> keyType >> pin >> value && unhex(value, k.value.data(), 16)) {
                k.keyType = std::uint8_t(keyType);
                k.pinLength = std::uint8_t(pin);
                b->linkKey = k;
            }
        } else if (kind == "hid") {
            Bond *b = find(*a);
            unsigned vendor, product, version, parser, subclass, country;
            std::string value;
            HidRecord h;
            if (b && f >> vendor >> product >> version >> parser >> subclass >> country >> value &&
                value.size() % 2 == 0 && !value.empty()) {
                h.descriptor.resize(value.size() / 2);
                if (!unhex(value, h.descriptor.data(), h.descriptor.size())) continue;
                h.vendor = std::uint16_t(vendor);
                h.product = std::uint16_t(product);
                h.version = std::uint16_t(version);
                h.parser = std::uint16_t(parser);
                h.subclass = std::uint8_t(subclass);
                h.country = std::uint8_t(country);
                b->hid = h;
            }
        }
    }
    return bonds;
}

// ATT opcodes and the UUIDs this client looks for.
namespace att {
constexpr std::uint8_t error = 0x01, mtuReq = 0x02, mtuRsp = 0x03, findInfoReq = 0x04, findInfoRsp = 0x05,
                       readByTypeReq = 0x08, readByTypeRsp = 0x09, readReq = 0x0A, readRsp = 0x0B,
                       readBlobReq = 0x0C, readBlobRsp = 0x0D, readByGroupReq = 0x10, readByGroupRsp = 0x11,
                       writeReq = 0x12, writeRsp = 0x13, notify = 0x1B, indicate = 0x1D, confirm = 0x1E,
                       writeCmd = 0x52;
constexpr std::uint8_t notFound = 0x0A, invalidHandle = 0x01, notSupported = 0x06, invalidOffset = 0x07,
                       notLong = 0x0B, insufficientAuthentication = 0x05, insufficientEncryption = 0x0F;
} // namespace att

constexpr unsigned uuidPrimary = 0x2800, uuidCharacteristic = 0x2803, uuidCccd = 0x2902,
                   uuidReportReference = 0x2908, uuidHid = 0x1812, uuidDeviceInfo = 0x180A,
                   uuidReportMap = 0x2A4B, uuidReport = 0x2A4D, uuidPnpId = 0x2A50;

struct Report {
    std::uint16_t value = 0, cccd = 0, reference = 0;
    std::uint8_t props = 0, id = 0, type = 1; // type: 1 input, 2 output, 3 feature
};

struct HidInfo {
    Bytes reportMap;
    std::vector<Report> reports;
    std::uint16_t vendor = 0, product = 0, version = 0;
    bool usesIds = false;
};

// GATT client for one connection. It sends one request at a time: discovery,
// the report map (with long reads), report references and the PnP ID, then
// enables notifications. receive() also answers the server's own requests.
class Gatt {
public:
    enum class Event { None, Ready, Input, Failed, NeedSecurity };
    struct Result {
        std::vector<Bytes> send;
        Event event = Event::None;
        Bytes input;       // for Input: a HID input report, with its ID if the map uses IDs
        std::string error; // for Failed
    };

    explicit Gatt(unsigned wantMtu = 247) : want(wantMtu) {}

    Bytes start() {
        step = Step::Mtu;
        Bytes b{att::mtuReq};
        put16(b, want);
        return remember(b);
    }

    Result receive(const std::uint8_t *p, size_t n) {
        Result r;
        if (!n) return r;
        std::uint8_t op = p[0];
        if (op == att::notify || op == att::indicate) {
            if (op == att::indicate) r.send.push_back({att::confirm});
            if (n >= 3 && step == Step::Done) input(get16(p + 1), p + 3, n - 3, r);
            return r;
        }
        if (op == att::mtuReq) { // the server's own exchange
            Bytes b{att::mtuRsp};
            put16(b, want);
            r.send.push_back(b);
            if (n >= 3) mtu = std::max(23u, std::min(want, get16(p + 1)));
            return r;
        }
        if (op != att::error && op != att::writeCmd && (op & 1) == 0 && op != att::confirm) {
            // Any other request from the server: this host has no attributes.
            Bytes b{att::error, op, 0, 0, std::uint8_t(op == att::findInfoReq || op == att::readByTypeReq ||
                                                               op == 0x06 || op == att::readByGroupReq
                                                           ? att::notFound
                                                           : att::notSupported)};
            r.send.push_back(b);
            return r;
        }
        if (op == att::confirm || op == att::writeCmd) return r;
        if (step == Step::Done || step == Step::Idle) return r; // nothing outstanding
        if (op == att::error) {
            if (n < 5) return fail(r, "short error response");
            std::uint8_t code = p[4];
            if (code == att::insufficientEncryption || code == att::insufficientAuthentication) {
                r.event = Event::NeedSecurity; // the caller raises security and calls resend()
                return r;
            }
            return failed(code, r);
        }
        return response(op, p + 1, n - 1, r);
    }

    Bytes resend() const { return last; }
    const HidInfo &hid() const { return info; }
    unsigned mtuSize() const { return mtu; }
    bool ready() const { return step == Step::Done; }

    // A Write Command carrying an output report from the HID driver.
    std::optional<Bytes> output(const std::uint8_t *data, size_t n, std::uint8_t type) const {
        if (!ready() || !n) return std::nullopt;
        std::uint8_t id = info.usesIds ? data[0] : 0;
        for (auto &rep : info.reports)
            if (rep.type == type && rep.id == id) {
                Bytes b{att::writeCmd};
                put16(b, rep.value);
                size_t skip = info.usesIds ? 1 : 0;
                b.insert(b.end(), data + skip, data + std::min(n, skip + mtu - 3));
                return b;
            }
        return std::nullopt;
    }

private:
    enum class Step { Idle, Mtu, Services, Chars, Descriptors, ReportMap, References, Pnp, Notify, Done };
    struct Service { unsigned start, end, uuid; };
    struct Characteristic { unsigned decl, value, end, uuid; std::uint8_t props; };

    unsigned want, mtu = 23;
    Step step = Step::Idle;
    Bytes last;
    std::vector<Service> services;
    std::vector<Characteristic> chars;
    Service hidService{0, 0, 0};
    size_t serviceIndex = 0, item = 0;
    unsigned next = 1;
    std::uint16_t pnp = 0;
    HidInfo info;

    Bytes remember(Bytes b) {
        last = b;
        return b;
    }
    Result &fail(Result &r, const std::string &why) {
        step = Step::Idle;
        r.event = Event::Failed;
        r.error = why;
        return r;
    }
    Result &send(Result &r, Bytes b) {
        r.send.push_back(remember(std::move(b)));
        return r;
    }

    Bytes readByGroup(unsigned from) {
        Bytes b{att::readByGroupReq};
        put16(b, from);
        put16(b, 0xFFFF);
        put16(b, uuidPrimary);
        return b;
    }
    Bytes readByType(unsigned from, unsigned to) {
        Bytes b{att::readByTypeReq};
        put16(b, from);
        put16(b, to);
        put16(b, uuidCharacteristic);
        return b;
    }
    Bytes findInfo(unsigned from, unsigned to) {
        Bytes b{att::findInfoReq};
        put16(b, from);
        put16(b, to);
        return b;
    }
    Bytes read(unsigned handle) {
        Bytes b{att::readReq};
        put16(b, handle);
        return b;
    }

    // Characteristics are discovered in the HID service and Device Information.
    std::vector<Service> wanted() const {
        std::vector<Service> v;
        if (hidService.uuid) v.push_back(hidService);
        for (auto &s : services)
            if (s.uuid == uuidDeviceInfo) v.push_back(s);
        return v;
    }

    Result &response(std::uint8_t op, const std::uint8_t *p, size_t n, Result &r) {
        switch (step) {
        case Step::Mtu:
            if (op != att::mtuRsp || n < 2) return fail(r, "bad mtu response");
            mtu = std::max(23u, std::min(want, get16(p)));
            step = Step::Services;
            return send(r, readByGroup(1));
        case Step::Services: {
            if (op != att::readByGroupRsp || n < 1 || p[0] < 6) return fail(r, "bad service list");
            size_t len = p[0];
            unsigned end = 0;
            for (size_t i = 1; i + len <= n; i += len) {
                unsigned uuid = len == 6 ? get16(p + i + 4) : 0;
                services.push_back({get16(p + i), end = get16(p + i + 2), uuid});
                if (uuid == uuidHid && !hidService.uuid) hidService = services.back();
            }
            if (end >= 0xFFFF || !end) return servicesDone(r);
            return send(r, readByGroup(end + 1));
        }
        case Step::Chars: {
            if (op != att::readByTypeRsp || n < 1 || p[0] < 7) return fail(r, "bad characteristic list");
            size_t len = p[0];
            unsigned lastDecl = 0;
            for (size_t i = 1; i + len <= n; i += len) {
                Characteristic c{get16(p + i), get16(p + i + 3), 0, len == 7 ? get16(p + i + 5) : 0, p[i + 2]};
                chars.push_back(c);
                lastDecl = c.decl;
            }
            auto list = wanted();
            if (!lastDecl || lastDecl >= list[serviceIndex].end) return nextService(r);
            return send(r, readByType(lastDecl + 1, list[serviceIndex].end));
        }
        case Step::Descriptors: {
            if (op != att::findInfoRsp || n < 1) return fail(r, "bad descriptor list");
            size_t len = p[0] == 1 ? 4 : 18;
            unsigned lastHandle = 0;
            for (size_t i = 1; i + len <= n; i += len) {
                unsigned h = get16(p + i), uuid = len == 4 ? get16(p + i + 2) : 0;
                lastHandle = h;
                Report *owner = nullptr;
                for (auto &rep : info.reports)
                    if (rep.value < h && (!owner || rep.value > owner->value)) owner = &rep;
                // Only descriptors after a report value and before the next declaration.
                if (!owner || !belongs(owner->value, h)) continue;
                if (uuid == uuidCccd) owner->cccd = std::uint16_t(h);
                if (uuid == uuidReportReference) owner->reference = std::uint16_t(h);
            }
            if (!lastHandle || lastHandle >= hidService.end) return descriptorsDone(r);
            next = lastHandle + 1;
            return send(r, findInfo(next, hidService.end));
        }
        case Step::ReportMap:
            if (op != att::readRsp && op != att::readBlobRsp) return fail(r, "bad report map read");
            info.reportMap.insert(info.reportMap.end(), p, p + n);
            if (n == mtu - 1 && info.reportMap.size() < 4096) {
                Bytes b{att::readBlobReq};
                put16(b, reportMapHandle());
                put16(b, unsigned(info.reportMap.size()));
                return send(r, b);
            }
            return referencesStart(r);
        case Step::References:
            if (op != att::readRsp) return fail(r, "bad report reference");
            if (n >= 2) {
                info.reports[item].id = p[0];
                info.reports[item].type = p[1];
            }
            ++item;
            return referencesNext(r);
        case Step::Pnp:
            if (op == att::readRsp && n >= 7) {
                info.vendor = std::uint16_t(get16(p + 1));
                info.product = std::uint16_t(get16(p + 3));
                info.version = std::uint16_t(get16(p + 5));
            }
            item = 0;
            return notifyNext(r);
        case Step::Notify:
            if (op != att::writeRsp) return fail(r, "bad notification setup");
            ++item;
            return notifyNext(r);
        default:
            return r;
        }
    }

    // A failed request: "not found" ends a discovery loop; optional reads are skipped.
    Result &failed(std::uint8_t code, Result &r) {
        switch (step) {
        case Step::Services:
            if (code == att::notFound) return servicesDone(r);
            break;
        case Step::Chars:
            if (code == att::notFound) return nextService(r);
            break;
        case Step::Descriptors:
            if (code == att::notFound) return descriptorsDone(r);
            break;
        case Step::ReportMap:
            if ((code == att::invalidOffset || code == att::notLong) && !info.reportMap.empty())
                return referencesStart(r);
            break;
        case Step::References:
            ++item;
            return referencesNext(r);
        case Step::Pnp:
            item = 0;
            return notifyNext(r);
        case Step::Mtu:
            mtu = 23;
            step = Step::Services;
            return send(r, readByGroup(1));
        default:
            break;
        }
        char why[64];
        snprintf(why, sizeof why, "att error 0x%02x", code);
        return fail(r, why);
    }

    Result &servicesDone(Result &r) {
        if (!hidService.uuid) return fail(r, "no hid service");
        step = Step::Chars;
        serviceIndex = 0;
        auto list = wanted();
        return send(r, readByType(list[0].start, list[0].end));
    }

    Result &nextService(Result &r) {
        auto list = wanted();
        if (++serviceIndex < list.size()) return send(r, readByType(list[serviceIndex].start, list[serviceIndex].end));
        // Each characteristic's attributes end before the next declaration.
        std::sort(chars.begin(), chars.end(), [](auto &a, auto &b) { return a.decl < b.decl; });
        for (size_t i = 0; i < chars.size(); ++i) {
            unsigned serviceEnd = 0xFFFF;
            for (auto &s : list)
                if (chars[i].decl >= s.start && chars[i].decl <= s.end) serviceEnd = s.end;
            chars[i].end = i + 1 < chars.size() ? std::min(chars[i + 1].decl - 1, serviceEnd) : serviceEnd;
        }
        for (auto &c : chars) {
            bool inHid = c.decl >= hidService.start && c.decl <= hidService.end;
            if (inHid && c.uuid == uuidReport) info.reports.push_back({std::uint16_t(c.value), 0, 0, c.props, 0, 1});
            if (c.uuid == uuidPnpId) pnp = std::uint16_t(c.value);
        }
        if (!reportMapHandle()) return fail(r, "no report map");
        step = Step::Descriptors;
        next = hidService.start;
        return send(r, findInfo(next, hidService.end));
    }

    bool belongs(unsigned value, unsigned h) const {
        for (auto &c : chars)
            if (c.value == value) return h > value && h <= c.end;
        return false;
    }

    unsigned reportMapHandle() const {
        for (auto &c : chars)
            if (c.uuid == uuidReportMap && c.decl >= hidService.start && c.decl <= hidService.end) return c.value;
        return 0;
    }

    Result &descriptorsDone(Result &r) {
        step = Step::ReportMap;
        return send(r, read(reportMapHandle()));
    }

    Result &referencesStart(Result &r) {
        step = Step::References;
        item = 0;
        return referencesNext(r);
    }

    Result &referencesNext(Result &r) {
        while (item < info.reports.size() && !info.reports[item].reference) ++item;
        if (item < info.reports.size()) return send(r, read(info.reports[item].reference));
        for (auto &rep : info.reports)
            if (rep.id) info.usesIds = true;
        if (pnp) {
            step = Step::Pnp;
            return send(r, read(pnp));
        }
        item = 0;
        return notifyNext(r);
    }

    Result &notifyNext(Result &r) {
        step = Step::Notify;
        while (item < info.reports.size() &&
               !(info.reports[item].type == 1 && info.reports[item].cccd && (info.reports[item].props & 0x30)))
            ++item;
        if (item < info.reports.size()) {
            auto &rep = info.reports[item];
            Bytes b{att::writeReq};
            put16(b, rep.cccd);
            put16(b, (rep.props & 0x10) ? 1 : 2);
            return send(r, b);
        }
        step = Step::Done;
        r.event = Event::Ready;
        return r;
    }

    void input(unsigned handle, const std::uint8_t *p, size_t n, Result &r) {
        for (auto &rep : info.reports)
            if (rep.value == handle && rep.type == 1) {
                r.event = Event::Input;
                if (info.usesIds) r.input.push_back(rep.id);
                r.input.insert(r.input.end(), p, p + n);
                return;
            }
    }
};

// SDP (the classic Service Discovery Protocol), as much as a HID host needs.
namespace sdp {
constexpr std::uint8_t errorRsp = 0x01, searchAttrReq = 0x06, searchAttrRsp = 0x07;
constexpr unsigned uuidHid = 0x1124, uuidDeviceId = 0x1200;
constexpr unsigned attrServiceName = 0x0100, attrParserVersion = 0x0201, attrSubclass = 0x0202,
                   attrCountry = 0x0203, attrDescriptorList = 0x0206, attrVendor = 0x0201,
                   attrProduct = 0x0202, attrVersion = 0x0203;

// One data element: its type (0 nil, 1 unsigned, 2 signed, 3 UUID, 4 text,
// 5 boolean, 6 sequence, 7 alternative, 8 URL) and where its value lies.
struct Element {
    unsigned type = 0;
    const std::uint8_t *data = nullptr;
    size_t size = 0;
    std::uint64_t number() const {
        std::uint64_t v = 0;
        for (size_t i = 0; i < size && i < 8; ++i) v = v << 8 | data[i]; // big endian
        return v;
    }
    Bytes bytes() const { return Bytes(data, data + size); }
};

// Reads the element at p[at], advancing at past it.
inline bool element(const std::uint8_t *p, size_t n, size_t &at, Element &e) {
    if (at >= n) return false;
    std::uint8_t h = p[at++];
    e.type = h >> 3;
    unsigned index = h & 7;
    size_t size;
    if (e.type == 0) size = 0;
    else if (index <= 4) size = size_t(1) << index;
    else {
        size_t extra = size_t(1) << (index - 5); // 1, 2 or 4 length bytes
        if (at + extra > n) return false;
        size = 0;
        for (size_t i = 0; i < extra; ++i) size = size << 8 | p[at + i];
        at += extra;
    }
    if (at + size > n) return false;
    e.data = p + at;
    e.size = size;
    at += size;
    return true;
}

// Calls f for every element of a sequence.
inline bool each(const Element &seq, const std::function<void(const Element &)> &f) {
    if (seq.type != 6 && seq.type != 7) return false;
    for (size_t at = 0; at < seq.size;) {
        Element e;
        if (!element(seq.data, seq.size, at, e)) return false;
        f(e);
    }
    return true;
}

// A ServiceSearchAttributeRequest for one 16-bit UUID, every attribute.
inline Bytes request(std::uint16_t tid, unsigned uuid, const Bytes &continuation) {
    Bytes params{0x35, 0x03, 0x19, std::uint8_t(uuid >> 8), std::uint8_t(uuid), // pattern
                 0x02, 0x00,                                                    // up to 512 bytes a reply
                 0x35, 0x05, 0x0A, 0x00, 0x00, 0xFF, 0xFF};                     // attributes 0-FFFF
    params.push_back(std::uint8_t(continuation.size()));
    params.insert(params.end(), continuation.begin(), continuation.end());
    Bytes b{searchAttrReq, std::uint8_t(tid >> 8), std::uint8_t(tid), std::uint8_t(params.size() >> 8),
            std::uint8_t(params.size())};
    b.insert(b.end(), params.begin(), params.end());
    return b;
}

// Walks the attribute lists of a complete reply: f(record, attribute, value).
inline bool attributes(const Bytes &lists, const std::function<void(int, unsigned, const Element &)> &f) {
    size_t at = 0;
    Element all;
    if (!element(lists.data(), lists.size(), at, all)) return false;
    int record = 0;
    bool ok = each(all, [&](const Element &rec) {
        bool pending = false;
        unsigned id = 0;
        each(rec, [&](const Element &e) {
            if (!pending) {
                if (e.type == 1) id = unsigned(e.number()), pending = true;
            } else {
                f(record, id, e);
                pending = false;
            }
        });
        ++record;
    });
    return ok;
}

// Fills a HID record from the HID service's attributes (the first record).
inline bool parseHid(const Bytes &lists, HidRecord &h) {
    bool found = false;
    attributes(lists, [&](int record, unsigned id, const Element &v) {
        if (record) return;
        if (id == attrServiceName && v.type == 4) h.name.assign(reinterpret_cast<const char *>(v.data), v.size);
        if (id == attrParserVersion && v.type == 1) h.parser = std::uint16_t(v.number());
        if (id == attrSubclass && v.type == 1) h.subclass = std::uint8_t(v.number());
        if (id == attrCountry && v.type == 1) h.country = std::uint8_t(v.number());
        if (id == attrDescriptorList)
            each(v, [&](const Element &d) {
                Element kind, value;
                size_t at = 0;
                if (found || !element(d.data, d.size, at, kind) || !element(d.data, d.size, at, value)) return;
                if (kind.number() == 0x22 && (value.type == 4 || value.type == 8)) {
                    h.descriptor = value.bytes();
                    found = !h.descriptor.empty();
                }
            });
    });
    while (!h.name.empty() && h.name.back() == '\0') h.name.pop_back();
    return found;
}

// Takes vendor, product and version from a Device ID record.
inline void parseDeviceId(const Bytes &lists, HidRecord &h) {
    attributes(lists, [&](int record, unsigned id, const Element &v) {
        if (record || v.type != 1) return;
        if (id == attrVendor) h.vendor = std::uint16_t(v.number());
        if (id == attrProduct) h.product = std::uint16_t(v.number());
        if (id == attrVersion) h.version = std::uint16_t(v.number());
    });
}

// Reads the HID record, then the Device ID record, over one SDP channel,
// following continuation states. One request at a time.
class Client {
public:
    struct Result {
        Bytes send;        // the next request, if any
        bool done = false; // record() is complete
        std::string error; // failed
    };

    Bytes start() {
        step = Step::Hid;
        lists.clear();
        return request(++tid, sdp::uuidHid, {});
    }

    Result receive(const std::uint8_t *p, size_t n) {
        Result r;
        if (n < 5) return fail(r, "short sdp reply");
        if (p[0] == errorRsp) {
            if (step == Step::DeviceId) return finish(r); // no Device ID record: IDs stay 0
            return fail(r, "the device refused the sdp search");
        }
        if (p[0] != searchAttrRsp || (p[1] << 8 | p[2]) != tid) return fail(r, "unexpected sdp reply");
        size_t plen = size_t(p[3] << 8 | p[4]);
        if (5 + plen > n || plen < 3) return fail(r, "truncated sdp reply");
        size_t count = size_t(p[5] << 8 | p[6]);
        if (2 + count + 1 > plen) return fail(r, "bad sdp reply");
        lists.insert(lists.end(), p + 7, p + 7 + count);
        size_t c = 7 + count;
        size_t clen = p[c];
        if (c + 1 + clen > 5 + plen || clen > 16) return fail(r, "bad sdp continuation");
        if (clen) {
            r.send = request(++tid, step == Step::Hid ? sdp::uuidHid : sdp::uuidDeviceId, Bytes(p + c + 1, p + c + 1 + clen));
            return r;
        }
        if (step == Step::Hid) {
            if (!parseHid(lists, rec)) return fail(r, "no hid descriptor");
            step = Step::DeviceId;
            lists.clear();
            r.send = request(++tid, sdp::uuidDeviceId, {});
            return r;
        }
        parseDeviceId(lists, rec);
        return finish(r);
    }

    const HidRecord &record() const { return rec; }

private:
    enum class Step { Hid, DeviceId, Done } step = Step::Hid;
    std::uint16_t tid = 0;
    Bytes lists;
    HidRecord rec;

    Result &fail(Result &r, const char *why) {
        r.error = why;
        step = Step::Done;
        return r;
    }
    Result &finish(Result &r) {
        r.done = true;
        step = Step::Done;
        return r;
    }
};
} // namespace sdp

} // namespace pi::bt
