// Checks for the FM-16 OS Bluetooth protocol code (pi/src/btproto.hpp) against
// a simulated HID-over-GATT controller laid out like an Xbox Wireless
// Controller: GAP, Device Information with a PnP ID, and a HID service with a
// report map longer than one ATT packet, an input report and a rumble output;
// and against a keyboard with boot protocol characteristics and two inputs.
// Also the classic pieces: bonds with link keys and HID records, inquiry data
// and the SDP client against a simulated server that splits its replies.
#include "btproto.hpp"
#include <cstdio>
#include <cstdlib>
#include <map>

using namespace pi::bt;

namespace {
int failures = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                      \
        }                                                                    \
    } while (0)

struct Attribute {
    unsigned type; // 16-bit UUID
    Bytes value;
};

// A small ATT server over a handle -> attribute table.
class Server {
public:
    std::map<unsigned, Attribute> db;
    unsigned mtu = 23;
    bool encrypted = true;
    std::map<unsigned, Bytes> writes;

    void service(unsigned h, unsigned uuid) { db[h] = {uuidPrimary, {std::uint8_t(uuid), std::uint8_t(uuid >> 8)}}; }
    void characteristic(unsigned h, std::uint8_t props, unsigned uuid, Bytes value) {
        Bytes decl{props};
        put16(decl, h + 1);
        put16(decl, uuid);
        db[h] = {uuidCharacteristic, decl};
        db[h + 1] = {uuid, std::move(value)};
    }
    void descriptor(unsigned h, unsigned uuid, Bytes value) { db[h] = {uuid, std::move(value)}; }

    Bytes handle(const Bytes &req) {
        const std::uint8_t *p = req.data();
        auto err = [&](unsigned h, std::uint8_t code) {
            Bytes b{att::error, p[0]};
            put16(b, h);
            b.push_back(code);
            return b;
        };
        switch (p[0]) {
        case att::mtuReq: {
            mtu = std::min(get16(p + 1), 185u);
            Bytes b{att::mtuRsp};
            put16(b, 185);
            return b;
        }
        case att::readByGroupReq: {
            unsigned from = get16(p + 1), to = get16(p + 3);
            Bytes b{att::readByGroupRsp, 6};
            for (auto it = db.lower_bound(from); it != db.end() && it->first <= to; ++it) {
                if (it->second.type != uuidPrimary) continue;
                auto nextService = std::next(it);
                while (nextService != db.end() && nextService->second.type != uuidPrimary) ++nextService;
                unsigned end = nextService == db.end() ? 0xFFFF : nextService->first - 1;
                if (b.size() + 6 > mtu) break;
                put16(b, it->first);
                put16(b, end);
                b.insert(b.end(), it->second.value.begin(), it->second.value.end());
            }
            return b.size() > 2 ? b : err(from, att::notFound);
        }
        case att::readByTypeReq: {
            unsigned from = get16(p + 1), to = get16(p + 3), type = get16(p + 5);
            Bytes b{att::readByTypeRsp, 7};
            for (auto it = db.lower_bound(from); it != db.end() && it->first <= to; ++it) {
                if (it->second.type != type) continue;
                if (b.size() + 7 > mtu) break;
                put16(b, it->first);
                b.insert(b.end(), it->second.value.begin(), it->second.value.end());
            }
            return b.size() > 2 ? b : err(from, att::notFound);
        }
        case att::findInfoReq: {
            unsigned from = get16(p + 1), to = get16(p + 3);
            Bytes b{att::findInfoRsp, 1};
            for (auto it = db.lower_bound(from); it != db.end() && it->first <= to; ++it) {
                if (b.size() + 4 > mtu) break;
                put16(b, it->first);
                put16(b, it->second.type);
            }
            return b.size() > 2 ? b : err(from, att::notFound);
        }
        case att::readReq:
        case att::readBlobReq: {
            unsigned h = get16(p + 1), offset = p[0] == att::readBlobReq ? get16(p + 3) : 0;
            auto it = db.find(h);
            if (it == db.end()) return err(h, att::invalidHandle);
            if (!encrypted && it->second.type == uuidReportMap) return err(h, att::insufficientEncryption);
            auto &v = it->second.value;
            if (offset > v.size()) return err(h, att::invalidOffset);
            Bytes b{std::uint8_t(p[0] == att::readReq ? att::readRsp : att::readBlobRsp)};
            b.insert(b.end(), v.begin() + offset, v.begin() + std::min<size_t>(v.size(), offset + mtu - 1));
            return b;
        }
        case att::writeReq: {
            unsigned h = get16(p + 1);
            writes[h] = Bytes(req.begin() + 3, req.end());
            return {att::writeRsp};
        }
        }
        return err(0, att::notSupported);
    }
};

Bytes reportMap() {
    // Long enough to need two Read Blob requests at a 185-byte MTU.
    Bytes m{0x05, 0x01, 0x09, 0x05, 0xA1, 0x01, 0x85, 0x01};
    while (m.size() < 400) m.push_back(std::uint8_t(m.size()));
    m.push_back(0xC0);
    return m;
}

Server xbox() {
    Server s;
    s.service(1, 0x1800);
    s.characteristic(2, 0x02, 0x2A00, {'X', 'b', 'o', 'x'});
    s.service(0x10, uuidDeviceInfo);
    s.characteristic(0x11, 0x02, uuidPnpId, {0x02, 0x5E, 0x04, 0x13, 0x0B, 0x07, 0x05});
    s.service(0x20, uuidHid);
    s.characteristic(0x21, 0x02, 0x2A4A, {0x11, 0x01, 0x00, 0x02});
    s.characteristic(0x23, 0x02, uuidReportMap, reportMap());
    s.characteristic(0x25, 0x12, uuidReport, Bytes(16));   // input, notify
    s.descriptor(0x27, uuidCccd, {0, 0});
    s.descriptor(0x28, uuidReportReference, {0x01, 0x01});
    s.characteristic(0x29, 0x0E, uuidReport, Bytes(8));    // output, write
    s.descriptor(0x2B, uuidReportReference, {0x03, 0x02});
    s.characteristic(0x2C, 0x0A, 0x2A4C, {0});             // control point
    s.service(0x30, 0x180F);
    s.characteristic(0x31, 0x12, 0x2A19, {100});
    s.descriptor(0x33, uuidCccd, {0, 0});
    return s;
}

// Drive the client against the server until it settles.
Gatt::Event run(Gatt &g, Server &s, int *requests = nullptr) {
    std::vector<Bytes> queue{g.start()};
    Gatt::Event last = Gatt::Event::None;
    for (int guard = 0; !queue.empty() && guard < 200; ++guard) {
        Bytes req = queue.front();
        queue.erase(queue.begin());
        if (requests) ++*requests;
        Bytes rsp = s.handle(req);
        auto r = g.receive(rsp.data(), rsp.size());
        if (r.event == Gatt::Event::NeedSecurity) {
            s.encrypted = true; // as the kernel would after BT_SECURITY
            queue.push_back(g.resend());
            continue;
        }
        if (r.event != Gatt::Event::None) last = r.event;
        if (r.event == Gatt::Event::Failed) std::fprintf(stderr, "failed: %s\n", r.error.c_str());
        for (auto &b : r.send) queue.push_back(b);
    }
    return last;
}

void discovery() {
    Server s = xbox();
    Gatt g;
    int requests = 0;
    CHECK(run(g, s, &requests) == Gatt::Event::Ready);
    CHECK(g.ready());
    CHECK(g.mtuSize() == 185);
    auto &h = g.hid();
    CHECK(h.reportMap == reportMap());
    CHECK(h.vendor == 0x045E && h.product == 0x0B13 && h.version == 0x0507);
    CHECK(h.usesIds);
    CHECK(h.reports.size() == 2);
    if (h.reports.size() == 2) {
        CHECK(h.reports[0].value == 0x26 && h.reports[0].cccd == 0x27 && h.reports[0].id == 1 &&
              h.reports[0].type == 1);
        CHECK(h.reports[1].value == 0x2A && h.reports[1].cccd == 0 && h.reports[1].id == 3 &&
              h.reports[1].type == 2);
    }
    // Notifications enabled on the input report only, not on the battery level.
    CHECK(s.writes.size() == 1 && s.writes[0x27] == (Bytes{1, 0}));
    CHECK(requests < 40);

    // A notification becomes a HID input report with its ID.
    Bytes note{att::notify, 0x26, 0x00, 0xAA, 0xBB, 0xCC};
    auto r = g.receive(note.data(), note.size());
    CHECK(r.event == Gatt::Event::Input && r.input == (Bytes{1, 0xAA, 0xBB, 0xCC}));
    // An indication on the same report is confirmed.
    note[0] = att::indicate;
    r = g.receive(note.data(), note.size());
    CHECK(r.event == Gatt::Event::Input && r.send.size() == 1 && r.send[0] == (Bytes{att::confirm}));
    // Notifications from other characteristics (battery) are ignored.
    Bytes battery{att::notify, 0x32, 0x00, 90};
    CHECK(g.receive(battery.data(), battery.size()).event == Gatt::Event::None);

    // Rumble from the HID driver: report 3 becomes a Write Command without the ID.
    std::uint8_t rumble[] = {3, 0x03, 0, 0, 50, 50, 0xFF, 0, 0xFF};
    auto w = g.output(rumble, sizeof rumble, 2);
    CHECK(w && (*w)[0] == att::writeCmd && get16(w->data() + 1) == 0x2A && w->size() == 3 + 8);
    CHECK(!g.output(rumble, sizeof rumble, 3)); // no feature report 3
}

// A keyboard laid out as most BLE keyboards are: boot protocol keyboard
// characteristics beside the report protocol ones, a keyboard input (ID 1),
// a media key input (ID 2) and the keyboard lights output (ID 1).
void keyboard() {
    Server s;
    s.service(1, 0x1800);
    s.characteristic(2, 0x02, 0x2A00, {'K', '3', '8', '0'});
    s.service(0x10, uuidHid);
    s.characteristic(0x11, 0x02, uuidReportMap, {0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x85, 0x01, 0xC0});
    s.characteristic(0x13, 0x12, 0x2A22, Bytes(8)); // boot keyboard input
    s.descriptor(0x15, uuidCccd, {0, 0});
    s.characteristic(0x16, 0x0E, 0x2A32, {0});      // boot keyboard output
    s.characteristic(0x18, 0x12, uuidReport, Bytes(8));
    s.descriptor(0x1A, uuidCccd, {0, 0});
    s.descriptor(0x1B, uuidReportReference, {0x01, 0x01});
    s.characteristic(0x1C, 0x12, uuidReport, Bytes(2));
    s.descriptor(0x1E, uuidCccd, {0, 0});
    s.descriptor(0x1F, uuidReportReference, {0x02, 0x01});
    s.characteristic(0x20, 0x0E, uuidReport, Bytes(1));
    s.descriptor(0x22, uuidReportReference, {0x01, 0x02});
    Gatt g;
    CHECK(run(g, s) == Gatt::Event::Ready);
    CHECK(g.hid().reports.size() == 3);
    // Both report protocol inputs notify; the boot keyboard input stays off.
    CHECK(s.writes.size() == 2 && s.writes[0x1A] == (Bytes{1, 0}) && s.writes[0x1E] == (Bytes{1, 0}));
    Bytes key{att::notify, 0x19, 0x00, 0x00, 0x00, 0x04, 0, 0, 0, 0, 0};
    auto r = g.receive(key.data(), key.size());
    CHECK(r.event == Gatt::Event::Input && r.input.size() == 9 && r.input[0] == 1 && r.input[3] == 0x04);
    Bytes media{att::notify, 0x1D, 0x00, 0xE9, 0x00};
    r = g.receive(media.data(), media.size());
    CHECK(r.event == Gatt::Event::Input && r.input == (Bytes{2, 0xE9, 0x00}));
    Bytes boot{att::notify, 0x14, 0x00, 0, 0, 0x04, 0, 0, 0, 0, 0};
    CHECK(g.receive(boot.data(), boot.size()).event == Gatt::Event::None);
    // Caps lock from the HID driver: output report 1 goes to its own handle.
    std::uint8_t lights[] = {1, 0x02};
    auto w = g.output(lights, sizeof lights, 2);
    CHECK(w && get16(w->data() + 1) == 0x21 && w->size() == 4 && (*w)[3] == 0x02);
}

void serverRequests() {
    Server s = xbox();
    Gatt g;
    CHECK(run(g, s) == Gatt::Event::Ready);
    // The controller may exchange MTU and browse this host's (empty) database.
    Bytes mtu{att::mtuReq, 0x40, 0x00};
    auto r = g.receive(mtu.data(), mtu.size());
    CHECK(r.send.size() == 1 && r.send[0][0] == att::mtuRsp);
    Bytes browse{att::readByGroupReq, 1, 0, 0xFF, 0xFF, 0x00, 0x28};
    r = g.receive(browse.data(), browse.size());
    CHECK(r.send.size() == 1 && r.send[0] == (Bytes{att::error, att::readByGroupReq, 0, 0, att::notFound}));
    Bytes write{att::writeReq, 5, 0, 1};
    r = g.receive(write.data(), write.size());
    CHECK(r.send.size() == 1 && r.send[0][0] == att::error);
    Bytes cmd{att::writeCmd, 5, 0, 1};
    CHECK(g.receive(cmd.data(), cmd.size()).send.empty());
}

void security() {
    // Before encryption the report map read fails; the client asks for
    // security and resumes with the same request.
    Server s = xbox();
    s.encrypted = false;
    Gatt g;
    CHECK(run(g, s) == Gatt::Event::Ready);
    CHECK(g.hid().reportMap == reportMap());
}

void smallMtu() {
    // A server that keeps the default 23-byte MTU (and rejects the exchange).
    Server s = xbox();
    Gatt g(23);
    CHECK(run(g, s) == Gatt::Event::Ready);
    CHECK(g.mtuSize() == 23);
    CHECK(g.hid().reportMap == reportMap());
    CHECK(g.hid().reports.size() == 2);
}

void noHid() {
    Server s;
    s.service(1, 0x1800);
    s.characteristic(2, 0x02, 0x2A00, {'x'});
    Gatt g;
    CHECK(run(g, s) == Gatt::Event::Failed);
}

void adverts() {
    // Flags (general discoverable), HID service, gamepad appearance, name.
    std::uint8_t pairing[] = {2, 0x01, 0x06, 3, 0x03, 0x12, 0x18, 3, 0x19, 0xC4, 0x03,
                              5, 0x09, 'X', 'b', 'o', 'x'};
    auto a = parseAdvert(pairing, sizeof pairing);
    CHECK(a.discoverable && a.hid && a.appearance == 0x03C4 && a.name == "Xbox");
    CHECK(pairable(a));
    // Reconnecting to a bonded host: not discoverable.
    std::uint8_t reconnect[] = {2, 0x01, 0x04, 3, 0x03, 0x12, 0x18};
    CHECK(!pairable(parseAdvert(reconnect, sizeof reconnect)));
    // An Xbox controller whose advert carries no discoverable flag.
    std::uint8_t xbox[] = {3, 0x19, 0xC4, 0x03, 25, 0x09, 'X', 'b', 'o', 'x', ' ', 'W', 'i', 'r', 'e', 'l', 'e', 's', 's',
                           ' ', 'C', 'o', 'n', 't', 'r', 'o', 'l', 'l', 'e', 'r'};
    auto x = parseAdvert(xbox, sizeof xbox);
    CHECK(x.flags == -1 && x.name == "Xbox Wireless Controller" && pairable(x));
    // Keyboards and mice in pairing mode, by appearance alone.
    std::uint8_t kb[] = {2, 0x01, 0x05, 3, 0x19, 0xC1, 0x03};
    auto k = parseAdvert(kb, sizeof kb);
    CHECK(pairable(k) && std::string(kindName(k.appearance)) == "keyboard");
    std::uint8_t mouse[] = {2, 0x01, 0x06, 3, 0x19, 0xC2, 0x03};
    auto m = parseAdvert(mouse, sizeof mouse);
    CHECK(pairable(m) && std::string(kindName(m.appearance)) == "mouse");
    // A keyboard reconnecting to another computer is left alone.
    std::uint8_t kbAway[] = {2, 0x01, 0x04, 3, 0x19, 0xC1, 0x03};
    CHECK(!pairable(parseAdvert(kbAway, sizeof kbAway)));
    // A discoverable keyboard-less non-HID device (a phone).
    std::uint8_t phone[] = {2, 0x01, 0x06, 3, 0x19, 0x40, 0x00};
    CHECK(!pairable(parseAdvert(phone, sizeof phone)));
    // Truncated data must not read past the end.
    std::uint8_t broken[] = {9, 0x09, 'X'};
    CHECK(parseAdvert(broken, sizeof broken).name.empty());
}

void bonds() {
    Bond b;
    b.addr = *Address::parse("98:7A:14:01:02:03", lePublic);
    b.name = "Xbox Wireless Controller";
    Ltk k;
    k.keyType = 2;
    k.encSize = 16;
    k.ediv = 0x1234;
    k.rand = 0x0102030405060708ULL;
    for (int i = 0; i < 16; ++i) k.value[i] = std::uint8_t(i * 17);
    b.ltks.push_back(k);
    std::array<std::uint8_t, 16> irk{};
    irk[0] = 0xAB;
    irk[15] = 0xCD;
    b.irk = irk;
    Bond other;
    other.addr = *Address::parse("C0:00:00:00:00:01", leRandom);
    auto text = saveBonds({b, other});
    auto back = loadBonds(text);
    CHECK(back.size() == 2);
    if (back.size() == 2) {
        CHECK(back[0].addr == b.addr && back[0].name == b.name);
        CHECK(back[0].ltks.size() == 1 && back[0].ltks[0] == k);
        CHECK(back[0].irk && *back[0].irk == irk);
        CHECK(back[1].addr.type == leRandom && back[1].name == "Controller" && back[1].ltks.empty());
    }
    CHECK(b.addr.text() == "98:7A:14:01:02:03");
    CHECK(loadBonds("garbage\nltk 11:22 1 2\ndevice ZZ 1 x\n").empty());

    // Management-interface key records round-trip.
    Bytes rec;
    writeLtk(rec, b.addr, k);
    CHECK(rec.size() == ltkInfoSize);
    auto [addr, key] = readLtk(rec.data());
    CHECK(addr == b.addr && key == k);
}

void classicBonds() {
    // A classic keyboard: link key and HID record survive the bond file.
    Bond b;
    b.addr = *Address::parse("28:EC:95:01:02:03", bredr);
    b.name = "Magic Keyboard";
    LinkKey k;
    k.keyType = 7;
    for (int i = 0; i < 16; ++i) k.value[i] = std::uint8_t(0xF0 - i);
    b.linkKey = k;
    HidRecord h;
    h.descriptor = {0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0xC0};
    h.vendor = 0x004C;
    h.product = 0x029C;
    h.version = 0x0100;
    h.subclass = 0x40;
    h.country = 0x21;
    b.hid = h;
    auto back = loadBonds(saveBonds({b}));
    CHECK(back.size() == 1);
    if (back.size() == 1) {
        CHECK(back[0].addr == b.addr && back[0].addr.classic() && back[0].name == b.name);
        CHECK(back[0].linkKey && *back[0].linkKey == k);
        CHECK(back[0].hid && *back[0].hid == h);
        CHECK(back[0].ltks.empty() && !back[0].irk);
    }
    Bytes rec;
    writeLinkKey(rec, b.addr, k);
    CHECK(rec.size() == linkKeyInfoSize);
    auto [addr, key] = readLinkKey(rec.data());
    CHECK(addr == b.addr && key == k);

    // Inquiry results carry a class of device.
    std::uint8_t keyboardEir[] = {4, 0x0D, 0x40, 0x25, 0x00, 6, 0x09, 'M', 'a', 'g', 'i', 'c'};
    auto a = parseAdvert(keyboardEir, sizeof keyboardEir);
    CHECK(a.deviceClass == 0x002540 && classicPairable(a) && keyboardClass(a.deviceClass));
    CHECK(std::string(className(0x002580)) == "mouse");
    CHECK(std::string(className(0x002508)) == "controller");
    CHECK(std::string(className(0x00250C)) == "device"); // remote control
    std::uint8_t remoteEir[] = {4, 0x0D, 0x0C, 0x25, 0x00};
    CHECK(!classicPairable(parseAdvert(remoteEir, sizeof remoteEir)));
    std::uint8_t phoneEir[] = {4, 0x0D, 0x0C, 0x02, 0x5A};   // smartphone
    CHECK(!classicPairable(parseAdvert(phoneEir, sizeof phoneEir)));
}

// SDP data elements, big endian as on the air.
Bytes de(std::uint8_t header, std::initializer_list<std::uint8_t> v) {
    Bytes b{header};
    b.insert(b.end(), v);
    return b;
}
Bytes u16(unsigned v) { return {0x09, std::uint8_t(v >> 8), std::uint8_t(v)}; }
Bytes u8(unsigned v) { return {0x08, std::uint8_t(v)}; }
Bytes seq(std::initializer_list<Bytes> items) {
    Bytes body;
    for (auto &i : items) body.insert(body.end(), i.begin(), i.end());
    Bytes b;
    if (body.size() < 256) b = {0x35, std::uint8_t(body.size())};
    else b = {0x36, std::uint8_t(body.size() >> 8), std::uint8_t(body.size())};
    b.insert(b.end(), body.begin(), body.end());
    return b;
}
Bytes text(const Bytes &v) {
    Bytes b;
    if (v.size() < 256) b = {0x25, std::uint8_t(v.size())};
    else b = {0x26, std::uint8_t(v.size() >> 8), std::uint8_t(v.size())};
    b.insert(b.end(), v.begin(), v.end());
    return b;
}

// SDP replies to whatever the client asks, split into parts of `chunk` bytes
// with continuation states, as a device with a small MTU would.
struct SdpServer {
    Bytes hid, deviceId; // complete attribute lists
    size_t chunk = 1000;
    bool noDeviceId = false;
    Bytes reply(const Bytes &req) {
        unsigned tid = req[1] << 8 | req[2];
        unsigned uuid = req[8] << 8 | req[9];
        size_t contAt = 5 + 14; // after the pattern, max count and attribute list
        size_t offset = 0;
        if (req[contAt] == 2) offset = req[contAt + 1] << 8 | req[contAt + 2];
        if (uuid == sdp::uuidDeviceId && noDeviceId)
            return {sdp::errorRsp, std::uint8_t(tid >> 8), std::uint8_t(tid), 0, 2, 0, 3};
        const Bytes &all = uuid == sdp::uuidHid ? hid : deviceId;
        size_t n = std::min(chunk, all.size() - offset);
        bool more = offset + n < all.size();
        Bytes params{std::uint8_t(n >> 8), std::uint8_t(n)};
        params.insert(params.end(), all.begin() + offset, all.begin() + offset + n);
        if (more) {
            size_t next = offset + n;
            params.insert(params.end(), {2, std::uint8_t(next >> 8), std::uint8_t(next)});
        } else {
            params.push_back(0);
        }
        Bytes b{sdp::searchAttrRsp, std::uint8_t(tid >> 8), std::uint8_t(tid), std::uint8_t(params.size() >> 8),
                std::uint8_t(params.size())};
        b.insert(b.end(), params.begin(), params.end());
        return b;
    }
};

bool runSdp(sdp::Client &c, SdpServer &s, std::string *error = nullptr) {
    Bytes req = c.start();
    for (int guard = 0; guard < 100; ++guard) {
        Bytes rsp = s.reply(req);
        auto r = c.receive(rsp.data(), rsp.size());
        if (!r.error.empty()) {
            if (error) *error = r.error;
            return false;
        }
        if (r.done) return true;
        req = r.send;
    }
    return false;
}

void sdpClient() {
    Bytes descriptor;
    for (int i = 0; i < 300; ++i) descriptor.push_back(std::uint8_t(i)); // needs a 2-byte length
    SdpServer s;
    s.hid = seq({seq({u16(0x0000), de(0x0A, {0, 1, 0, 0}),                       // record handle
                      u16(0x0001), seq({de(0x19, {0x11, 0x24})}),                // service class: HID
                      u16(0x0100), text({'W', 'i', 'r', 'e', 'l', 'e', 's', 's', ' ', 'C', 't', 'r', 'l', 0}),
                      u16(0x0201), u16(0x0111), u16(0x0202), u8(0x08), u16(0x0203), u8(0x00),
                      u16(0x0206), seq({seq({u8(0x22), text(descriptor)})}),
                      u16(0x0207), seq({seq({u16(0x0409), u16(0x0100)})})})});
    s.deviceId = seq({seq({u16(0x0200), u16(0x0103), u16(0x0201), u16(0x054C), u16(0x0202), u16(0x09CC),
                           u16(0x0203), u16(0x0100), u16(0x0205), u16(0x0002)})});
    for (size_t chunk : {size_t(1000), size_t(100), size_t(7)}) {
        s.chunk = chunk;
        sdp::Client c;
        CHECK(runSdp(c, s));
        auto &r = c.record();
        CHECK(r.descriptor == descriptor);
        CHECK(r.vendor == 0x054C && r.product == 0x09CC && r.version == 0x0100);
        CHECK(r.subclass == 0x08 && r.country == 0 && r.parser == 0x0111);
        CHECK(r.name == "Wireless Ctrl");
    }
    // No Device ID record: the HID record alone will do.
    s.noDeviceId = true;
    s.chunk = 1000;
    sdp::Client c;
    CHECK(runSdp(c, s) && c.record().descriptor == descriptor && c.record().vendor == 0);
    // No HID record at all.
    SdpServer none;
    none.hid = seq({});
    none.deviceId = seq({});
    sdp::Client d;
    std::string error;
    CHECK(!runSdp(d, none, &error) && error == "no hid descriptor");
    // Malformed replies fail instead of reading past the end.
    sdp::Client e;
    e.start();
    std::uint8_t junk[] = {sdp::searchAttrRsp, 0, 1, 0, 40, 0, 50, 0x35};
    CHECK(!e.receive(junk, sizeof junk).error.empty());
}
} // namespace

int main() {
    discovery();
    keyboard();
    serverRequests();
    security();
    smallMtu();
    noHid();
    adverts();
    bonds();
    classicBonds();
    sdpClient();
    if (failures) {
        std::fprintf(stderr, "%d bluetooth checks failed\n", failures);
        return 1;
    }
    std::puts("bluetooth checks passed");
    return 0;
}
