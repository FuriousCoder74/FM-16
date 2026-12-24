// Bluetooth LE controllers, keyboards and mice for FM-16 OS. See bluetooth.hpp.
//
// One thread polls these descriptors:
//   - the management socket (HCI_CHANNEL_CONTROL): adapter setup, discovery,
//     pairing, keys to keep, and reconnection of bonded devices;
//   - a listening ATT socket (L2CAP fixed channel 4): the kernel hands it every
//     LE connection, whether this host paired or reconnected it;
//   - each LE connection's ATT socket, run by the GATT client in btproto.hpp,
//     and its /dev/uhid descriptor, which becomes a HID device;
//   - for classic Bluetooth devices, listening sockets on the HID control and
//     interrupt PSMs (a bonded device reconnects by opening both), and per
//     device an SDP channel (read once, when it pairs) and its two HID
//     channels, which the kernel's HIDP driver takes over.
#include "bluetooth.hpp"
#include "btproto.hpp"
#include "host.hpp"
#include <atomic>
#include <cerrno>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <linux/uhid.h>
#include <map>
#include <mutex>
#include <poll.h>
#include <sys/eventfd.h>
#include <sys/ioctl.h>
#include <sys/klog.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

namespace pi {
namespace {
using namespace bt;

// Linux Bluetooth socket interface (from the kernel's net/bluetooth headers).
constexpr int protoL2cap = 0, protoHci = 1, protoHidp = 6;
constexpr unsigned short psmSdp = 0x0001, psmHidControl = 0x0011, psmHidInterrupt = 0x0013;
constexpr unsigned short devNone = 0xFFFF, channelControl = 3, attCid = 4;
constexpr int solBluetooth = 274, optSecurity = 4;
constexpr std::uint8_t securityLow = 1, securityMedium = 2, securityHigh = 3;
struct HciAddress {
    sa_family_t family;
    unsigned short dev, channel;
};
struct L2Address {
    sa_family_t family;
    unsigned short psm;
    std::uint8_t addr[6];
    unsigned short cid;
    std::uint8_t type;
};
struct Security {
    std::uint8_t level, keySize;
};
// The kernel's HIDP connection request (net/bluetooth/hidp/hidp.h).
struct HidpConnAdd {
    int ctrlSock, intrSock;
    std::uint16_t parser, rdSize;
    std::uint8_t *rdData;
    std::uint8_t country, subclass;
    std::uint16_t vendor, product, version;
    std::uint32_t flags, idleTimeout;
    char name[128];
};
const unsigned long hidpConnAdd = _IOW('H', 200, int);

// Management commands and events.
enum : unsigned {
    opReadIndexList = 0x0003, opSetPowered = 0x0005, opSetBondable = 0x0009, opSetSsp = 0x000B,
    opSetLe = 0x000D, opSetDevClass = 0x000E, opSetLocalName = 0x000F, opLoadLinkKeys = 0x0012,
    opPinCodeReply = 0x0016, opPinCodeNegReply = 0x0017, opConfirmName = 0x0025, opLoadLtks = 0x0013, opSetIoCapability = 0x0018, opPair = 0x0019, opCancelPair = 0x001A,
    opUnpair = 0x001B, opUserConfirmReply = 0x001C, opUserPasskeyNegReply = 0x001F, opStartDiscovery = 0x0023, opStopDiscovery = 0x0024,
    opSetBredr = 0x002A, opSetSecureConn = 0x002D, opLoadIrks = 0x0030, opAddDevice = 0x0033,
    opRemoveDevice = 0x0034, opReadUnconfigured = 0x0036,
};
enum : unsigned {
    evComplete = 0x0001, evStatus = 0x0002, evIndexAdded = 0x0004, evIndexRemoved = 0x0005, evNewLinkKey = 0x0009,
    evNewLtk = 0x000A, evPinCodeRequest = 0x000E,
    evConnected = 0x000B, evDisconnected = 0x000C, evUserConfirm = 0x000F, evUserPasskey = 0x0010,
    evAuthFailed = 0x0011, evPasskeyNotify = 0x0017,
    evDeviceFound = 0x0012, evDiscovering = 0x0013, evNewIrk = 0x0018, evUnconfiguredAdded = 0x001D,
};
// This host can show a number but has no keyboard of its own during
// pairing: a keyboard that wants a code gets one to type (passkey entry);
// controllers and mice have no input or output and pair with Just Works.
// Discovery covers classic inquiry and LE scanning (address types 0, 1, 2).
// Bonded LE devices go on the kernel's auto-connect list; bonded classic
// devices on its accept list, which turns on page scanning for them alone.
constexpr std::uint8_t displayYesNo = 1, scanAll = 0x07, allowIncoming = 1, autoConnect = 2;
constexpr double searchSeconds = 60, pairSeconds = 30, connectSeconds = 20, passkeySeconds = 60;

std::string mgmtStatus(unsigned code) {
    switch (code) {
    case 0x03: return "connection failed";
    case 0x04: return "controller busy";
    case 0x05: return "authentication failed";
    case 0x0A: return "busy";
    case 0x0E: return "pairing timed out";
    case 0x11: return "not powered";
    case 0x12: return "cancelled";
    default: return "error " + std::to_string(code);
    }
}
} // namespace

struct Bluetooth::Impl {
    struct Connection {
        int fd = -1, uhid = -1;
        Address addr;
        std::string name;
        Gatt gatt;
        bool waiting = true;  // for encryption: the socket is writable once secure
        bool started = false; // the GATT client has sent its first request
        bool resend = false;  // after raising security, repeat the last request
        int securityTries = 0;
        double deadline = 0;
    };

    std::string bondFile;
    int mgmt = -1, listener = -1, wake = -1;
    int index = -1; // the adapter in use
    bool powered = false;
    std::vector<Bond> bonds;
    std::map<Address, Bond> fresh;         // keys from the pairing in progress
    std::map<Address, Address> identities; // resolvable private address -> identity
    std::map<Address, std::string> names;  // from advertising data
    std::map<Address, unsigned> heard;     // devices logged in this search
    size_t kernelLines = 0; // kernel Bluetooth messages already copied to the log
    struct Candidate {
        Address addr;
        std::string name, kind;
    };
    std::vector<Candidate> candidates; // heard in pairing mode, for the user to choose
    int monitor = -1;                   // HCI monitor socket while capturing
    double captureUntil = 0;
    Bytes capture;                      // btsnoop records of this session's pairings
    std::map<int, Connection> connections; // by ATT socket

    // A classic HID device on its way to the HIDP driver, or running there.
    struct Classic {
        Address addr;
        std::string name;
        int sdp = -1, ctrl = -1, intr = -1;
        bool sdpConnecting = false, ctrlConnecting = false, intrConnecting = false;
        bool ctrlUp = false, intrUp = false;
        bool incoming = false; // the device opened the channels: it opens interrupt too
        bool running = false;  // handed to HIDP
        sdp::Client client;
        double deadline = 0;
    };
    std::map<Address, Classic> classics;
    std::map<Address, unsigned> classes; // class of device, from inquiry
    int controlListener = -1, interruptListener = -1, hidp = -1;

    enum class Pairing { Idle, Searching, Pairing } pairing = Pairing::Idle;
    Address target;
    double pairDeadline = 0;

    std::thread thread;
    std::atomic<bool> stop{false}, wantPair{false}, wantCancel{false};
    mutable std::mutex lock;
    std::vector<std::string> wantForget; // guarded by lock
    std::vector<std::string> wantPairWith; // guarded by lock
    Status shown;                        // guarded by lock

    // Status shared with the UI thread.
    void publishStatus(const std::string &message) {
        std::lock_guard g(lock);
        Status s;
        s.ready = powered;
        s.pairing = pairing != Pairing::Idle;
        s.searching = pairing == Pairing::Searching;
        s.message = message;
        for (auto &c : candidates)
            s.found.push_back({c.addr.text() + "/" + std::to_string(c.addr.type), c.name, c.kind, c.addr.classic()});
        for (auto &b : bonds) {
            Controller c{b.name.empty() ? "device" : b.name, b.addr.text(), false};
            for (auto &[fd, conn] : connections)
                if (conn.addr == b.addr && conn.gatt.ready()) c.connected = true;
            if (classics.count(b.addr) && classics.at(b.addr).running) c.connected = true;
            s.controllers.push_back(c);
        }
        s.version = shown.version + 1;
        shown = s;
    }
    std::string message() const {
        std::lock_guard g(lock);
        return shown.message;
    }
    void refresh() { publishStatus(message()); }

    void send(unsigned op, const Bytes &params = {}, int dev = -2) {
        Bytes b;
        put16(b, op);
        put16(b, dev == -2 ? unsigned(index) : unsigned(dev));
        put16(b, unsigned(params.size()));
        b.insert(b.end(), params.begin(), params.end());
        if (::send(mgmt, b.data(), b.size(), 0) < 0) log("bluetooth: command 0x%04x: %s", op, strerror(errno));
    }

    bool open() {
        mgmt = socket(AF_BLUETOOTH, SOCK_RAW | SOCK_CLOEXEC | SOCK_NONBLOCK, protoHci);
        if (mgmt < 0) {
            log("bluetooth: no kernel support (%s)", strerror(errno));
            return false;
        }
        HciAddress a{AF_BLUETOOTH, devNone, channelControl};
        if (bind(mgmt, reinterpret_cast<sockaddr *>(&a), sizeof a)) {
            log("bluetooth: management socket: %s", strerror(errno));
            return false;
        }
        listener = socket(AF_BLUETOOTH, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, protoL2cap);
        L2Address l{};
        l.family = AF_BLUETOOTH;
        l.cid = attCid;
        l.type = lePublic;
        if (listener < 0 || bind(listener, reinterpret_cast<sockaddr *>(&l), sizeof l) || listen(listener, 4)) {
            log("bluetooth: att socket: %s", strerror(errno));
            return false;
        }
        // Classic HID: the HIDP driver, and the two PSMs bonded devices reconnect to.
        hidp = socket(AF_BLUETOOTH, SOCK_RAW | SOCK_CLOEXEC, protoHidp);
        if (hidp < 0) log("bluetooth: no classic hid support (%s)", strerror(errno));
        controlListener = listenPsm(psmHidControl);
        interruptListener = listenPsm(psmHidInterrupt);
        // Xbox controllers on classic Bluetooth misbehave when the kernel offers
        // enhanced retransmission; HID does not use it.
        int f = ::open("/sys/module/bluetooth/parameters/disable_ertm", O_WRONLY | O_CLOEXEC);
        if (f >= 0) {
            ::write(f, "Y", 1);
            close(f);
        }
        return true;
    }

    static void setSecurity(int fd, std::uint8_t level) {
        Security s{level, 0};
        setsockopt(fd, solBluetooth, optSecurity, &s, sizeof s);
    }

    int listenPsm(unsigned short psm) {
        int fd = socket(AF_BLUETOOTH, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, protoL2cap);
        L2Address l{};
        l.family = AF_BLUETOOTH;
        l.psm = psm;
        l.type = bredr;
        if (fd < 0 || bind(fd, reinterpret_cast<sockaddr *>(&l), sizeof l)) {
            log("bluetooth: psm 0x%x: %s", psm, strerror(errno));
            if (fd >= 0) close(fd);
            return -1;
        }
        setSecurity(fd, securityMedium);
        if (listen(fd, 4)) {
            log("bluetooth: psm 0x%x: %s", psm, strerror(errno));
            close(fd);
            return -1;
        }
        return fd;
    }

    // Starts a non-blocking L2CAP connection to a classic device.
    int connectPsm(const Address &a, unsigned short psm, std::uint8_t level) {
        int fd = socket(AF_BLUETOOTH, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, protoL2cap);
        if (fd < 0) return -1;
        L2Address local{};
        local.family = AF_BLUETOOTH;
        local.type = bredr;
        L2Address peer{};
        peer.family = AF_BLUETOOTH;
        peer.psm = psm;
        std::copy(a.b.begin(), a.b.end(), peer.addr);
        peer.type = bredr;
        setSecurity(fd, level);
        if (bind(fd, reinterpret_cast<sockaddr *>(&local), sizeof local) ||
            (connect(fd, reinterpret_cast<sockaddr *>(&peer), sizeof peer) && errno != EINPROGRESS)) {
            log("bluetooth: %s psm 0x%x: %s", a.text().c_str(), psm, strerror(errno));
            close(fd);
            return -1;
        }
        return fd;
    }

    void loadBondFile() {
        auto bytes = readFile(bondFile, 1 << 20);
        bonds = loadBonds(std::string(bytes.begin(), bytes.end()));
        if (!bonds.empty()) log("bluetooth: %zu paired device(s)", bonds.size());
    }

    void saveBondFile() {
        if (bonds.empty()) {
            unlink(bondFile.c_str());
            sync();
            return;
        }
        auto text = saveBonds(bonds);
        if (!publish(bondFile, std::vector<std::uint8_t>(text.begin(), text.end()), true))
            log("bluetooth: cannot save %s", bondFile.c_str());
    }

    // Power up an adapter for classic and LE, as a computer that bonds and can
    // show a code. It is not connectable or discoverable to strangers: only
    // bonded classic devices can page it (the accept list).
    void setup(int dev) {
        index = dev;
        log("bluetooth: adapter hci%d", dev);
        publishStatus("starting");
        send(opSetLe, {1});
        send(opSetBredr, {1});
        send(opSetSsp, {1});
        send(opSetSecureConn, {1});
        send(opSetBondable, {1});
        send(opSetIoCapability, {displayYesNo});
        send(opSetDevClass, {0x01, 0x04}); // computer, desktop
        Bytes name(249 + 11, 0);
        std::memcpy(name.data(), "FM-16", 5);
        std::memcpy(name.data() + 249, "FM-16", 5);
        send(opSetLocalName, name);
        loadKeys();
        send(opSetPowered, {1});
        for (auto &b : bonds) allow(b.addr);
    }

    // Lets a bonded device reconnect: LE by auto-connect, classic by paging.
    void allow(const Address &a) {
        Bytes p;
        a.write(p);
        p.push_back(a.classic() ? allowIncoming : autoConnect);
        send(opAddDevice, p);
    }

    Bond *bondFor(const Address &a) {
        for (auto &b : bonds)
            if (b.addr == a) return &b;
        return nullptr;
    }

    void loadKeys() {
        Bytes ltks, irks;
        unsigned nl = 0, ni = 0;
        for (auto &b : bonds) {
            for (auto &k : b.ltks) {
                writeLtk(ltks, b.addr, k);
                ++nl;
            }
            if (b.irk) {
                b.addr.write(irks);
                irks.insert(irks.end(), b.irk->begin(), b.irk->end());
                ++ni;
            }
        }
        Bytes links;
        unsigned nk = 0;
        for (auto &b : bonds)
            if (b.linkKey) {
                writeLinkKey(links, b.addr, *b.linkKey);
                ++nk;
            }
        Bytes p{0}; // no debug keys
        put16(p, nk);
        p.insert(p.end(), links.begin(), links.end());
        send(opLoadLinkKeys, p);
        p.clear();
        put16(p, nl);
        p.insert(p.end(), ltks.begin(), ltks.end());
        send(opLoadLtks, p);
        p.clear();
        put16(p, ni);
        p.insert(p.end(), irks.begin(), irks.end());
        send(opLoadIrks, p);
    }

    void startPairing() {
        if (!powered) {
            publishStatus(index < 0 ? "no bluetooth adapter found" : "bluetooth is starting: try again");
            return;
        }
        if (pairing != Pairing::Idle) return;
        pairing = Pairing::Searching;
        startCapture();
        pairDeadline = now() + searchSeconds;
        heard.clear();
        candidates.clear();
        send(opStartDiscovery, {scanAll});
        log("bluetooth: searching for a device");
        publishStatus("searching: put the controller keyboard or mouse in pairing mode");
    }

    // Pairs with a device the search listed, whether or not it still searches.
    void pairWith(const std::string &id) {
        if (pairing == Pairing::Pairing) return;
        auto it = std::find_if(candidates.begin(), candidates.end(), [&](auto &c) {
            return c.addr.text() + "/" + std::to_string(c.addr.type) == id;
        });
        if (it == candidates.end()) return;
        if (pairing == Pairing::Searching) send(opStopDiscovery, {scanAll});
        if (!captureUntil) startCapture();
        target = it->addr;
        pairing = Pairing::Pairing;
        pairDeadline = now() + pairSeconds;
        Bytes p;
        target.write(p);
        p.push_back(displayYesNo);
        send(opPair, p);
        names[target] = it->name;
        log("bluetooth: pairing %s (%s)", it->name.c_str(), target.text().c_str());
        publishStatus("pairing " + it->name);
    }

    // Logs each device a search hears, once, and again when its name or
    // advertising data first gains something, so a failed search shows why.
    void noteHeard(const Address &a, int rssi, const Advert &ad, const std::uint8_t *eir, size_t n) {
        unsigned seen = (ad.name.empty() ? 0 : 1) | (ad.hid ? 2 : 0) | (ad.appearance ? 4 : 0) | (ad.flags >= 0 ? 8 : 0) |
                        (ad.deviceClass ? 16 : 0);
        auto it = heard.find(a);
        if (it != heard.end() && (it->second | seen) == it->second) return;
        if (it == heard.end() && heard.size() >= 60) return;
        heard[a] |= seen;
        std::string hex;
        char b[4];
        for (size_t i = 0; i < n && i < 62; ++i) {
            std::snprintf(b, sizeof b, "%02x", eir[i]);
            hex += b;
        }
        log("bluetooth: heard %s %s rssi %d name \"%s\" flags %d hid %d appearance 0x%04x class 0x%06x%s data %s",
            a.classic() ? "classic" : "le", a.text().c_str(), rssi, ad.name.c_str(), ad.flags, ad.hid,
            ad.appearance, ad.deviceClass, (a.classic() ? classicPairable(ad) : pairable(ad)) ? " (pairable)" : "",
            hex.c_str());
    }

    // Copies the kernel's Bluetooth messages (firmware loading, pairing
    // crypto, controller errors) into the log, each once: kernel.log is saved
    // before the radio starts.
    void logKernel() {
        int size = klogctl(10, nullptr, 0);
        if (size <= 0) return;
        std::string text(size_t(size), '\0');
        int n = klogctl(3, text.data(), size);
        if (n <= 0) return;
        text.resize(size_t(n));
        std::vector<std::string> lines;
        for (size_t at = 0; at < text.size();) {
            size_t end = text.find('\n', at);
            if (end == std::string::npos) end = text.size();
            std::string line = text.substr(at, end - at);
            at = end + 1;
            if (line.find("Bluetooth: ") != std::string::npos || line.find("hci0") != std::string::npos ||
                line.find("hci_uart") != std::string::npos)
                lines.push_back(line);
        }
        if (lines.size() < kernelLines) kernelLines = 0; // the ring buffer wrapped
        for (size_t i = kernelLines; i < lines.size() && i < kernelLines + 60; ++i)
            log("bluetooth: kernel: %s", lines[i].c_str());
        kernelLines = lines.size();
    }

    // A packet capture of each pairing attempt (search to a few seconds after
    // the result), from the kernel's HCI monitor channel, saved as
    // Logs/bluetooth.btsnoop for Wireshark or btmon.
    void startCapture() {
        captureUntil = now() + searchSeconds + passkeySeconds + 10;
        if (monitor >= 0) return;
        monitor = socket(AF_BLUETOOTH, SOCK_RAW | SOCK_CLOEXEC | SOCK_NONBLOCK, protoHci);
        HciAddress a{AF_BLUETOOTH, devNone, 2}; // HCI_CHANNEL_MONITOR
        if (monitor < 0 || bind(monitor, reinterpret_cast<sockaddr *>(&a), sizeof a)) {
            log("bluetooth: no packet capture (%s)", strerror(errno));
            if (monitor >= 0) close(monitor);
            monitor = -1;
            return;
        }
        if (capture.empty()) {
            const char magic[] = "btsnoop";
            capture.assign(magic, magic + 8);
            for (std::uint32_t v : {1u, 2001u}) // version 1, Linux monitor framing
                for (int s = 24; s >= 0; s -= 8) capture.push_back(std::uint8_t(v >> s));
        }
    }

    void readMonitor() {
        std::uint8_t buf[2048];
        ssize_t n;
        while ((n = recv(monitor, buf, sizeof buf, 0)) >= 6) {
            if (capture.size() > (4u << 20)) continue; // enough
            unsigned opcode = get16(buf), index = get16(buf + 2);
            std::uint32_t len = std::uint32_t(n - 6);
            std::uint64_t micros = std::uint64_t(realSeconds() * 1e6) + 0x00dcddb30f2f8000ULL;
            auto be32 = [&](std::uint32_t v) {
                for (int s = 24; s >= 0; s -= 8) capture.push_back(std::uint8_t(v >> s));
            };
            be32(len);
            be32(len);
            be32(index << 16 | opcode);
            be32(0);
            for (int s = 56; s >= 0; s -= 8) capture.push_back(std::uint8_t(micros >> s));
            capture.insert(capture.end(), buf + 6, buf + n);
        }
    }

    void saveCapture() {
        if (monitor >= 0) readMonitor();
        if (capture.size() <= 16) return;
        auto slash = bondFile.rfind('/');
        std::string path = (slash == std::string::npos ? std::string(".") : bondFile.substr(0, slash)) +
                           "/Logs/bluetooth.btsnoop";
        if (!publish(path, std::vector<std::uint8_t>(capture.begin(), capture.end()), true))
            log("bluetooth: cannot save %s", path.c_str());
    }

    void stopCapture() {
        saveCapture();
        if (monitor >= 0) close(monitor);
        monitor = -1;
        captureUntil = 0;
    }

    static double realSeconds() {
        timespec ts{};
        clock_gettime(CLOCK_REALTIME, &ts);
        return double(ts.tv_sec) + ts.tv_nsec / 1e9;
    }

    // LE Secure Connections pairing needs ECDH and a default random number
    // generator; without either the kernel fails every pairing silently.
    void checkCrypto() {
        std::string text; // /proc files report no size: read to the end
        int f = ::open("/proc/crypto", O_RDONLY | O_CLOEXEC);
        if (f >= 0) {
            char buf[4096];
            ssize_t n;
            while ((n = ::read(f, buf, sizeof buf)) > 0 && text.size() < (1u << 20)) text.append(buf, size_t(n));
            close(f);
        }
        bool rng = text.find("stdrng") != std::string::npos;
        bool ecdh = text.find("ecdh-nist-p256") != std::string::npos;
        log("bluetooth: pairing crypto: random generator %s, ecdh %s", rng ? "yes" : "MISSING",
            ecdh ? "yes" : "MISSING");
    }

    void pairingFailed(const std::string &why) {
        auto name = names.count(target) ? names[target] : std::string("device");
        endPairing("pairing " + name + " failed: " + why);
        logKernel();
        captureUntil = std::min(captureUntil, now() + 3); // the disconnection too
    }

    void endPairing(std::string why) {
        if (pairing == Pairing::Searching) {
            log("bluetooth: the search heard %zu device(s)", heard.size());
            logKernel();
        }
        if (pairing == Pairing::Searching) send(opStopDiscovery, {scanAll});
        pairing = Pairing::Idle;
        fresh.clear();
        if (!candidates.empty() && why.rfind("nothing found", 0) == 0) why = "search ended: choose a device or search again";
        log("bluetooth: %s", why.c_str());
        publishStatus(why);
        if (captureUntil) captureUntil = std::min(captureUntil, now() + 3);
    }

    void cancelPairing() {
        if (pairing == Pairing::Pairing) {
            Bytes p;
            target.write(p);
            send(opCancelPair, p);
        }
        if (pairing != Pairing::Idle) endPairing("pairing cancelled");
    }

    void found(const Address &a, int rssi, std::uint32_t flags, const std::uint8_t *eir, size_t n) {
        auto ad = parseAdvert(eir, n);
        if (!ad.name.empty()) names[a] = ad.name;
        if (ad.deviceClass) classes[a] = ad.deviceClass;
        if (flags & 1) { // the kernel asks whether to look up the name after the inquiry
            Bytes p;
            a.write(p);
            p.push_back(names.count(a) ? 1 : 0);
            send(opConfirmName, p);
        }
        if (pairing == Pairing::Searching) noteHeard(a, rssi, ad, eir, n);
        if (pairing != Pairing::Searching || !(a.classic() ? classicPairable(ad) : pairable(ad))) return;
        for (auto &b : bonds)
            if (b.addr == a) return; // already paired: it reconnects by itself
        std::string kind = a.classic() ? className(ad.deviceClass) : kindName(ad.appearance);
        if (!a.classic() && kind == "device" && ad.name.rfind("Xbox", 0) == 0) kind = "controller";
        std::string name = names.count(a) ? names[a] : kind;
        auto it = std::find_if(candidates.begin(), candidates.end(), [&](auto &c) { return c.addr == a; });
        if (it == candidates.end()) {
            candidates.push_back({a, name, kind});
            log("bluetooth: found %s (%s %s)", name.c_str(), a.classic() ? "classic" : "le", a.text().c_str());
            publishStatus("searching: choose a device to pair");
        } else if (it->name != name && name != kind) { // its name arrived later
            it->name = name;
            refresh();
        }
    }

    void paired(const Address &a, unsigned status) {
        if (pairing != Pairing::Pairing) return;
        if (status) {
            pairingFailed(mgmtStatus(status));
            return;
        }
        Address id = identities.count(a) ? identities[a] : a;
        Bond b = fresh.count(id) ? fresh[id] : Bond{id, {}, {}, std::nullopt};
        b.addr = id;
        b.name = names.count(a) ? names[a] : names.count(id) ? names[id] : "device";
        if (id.classic() ? !b.linkKey : b.ltks.empty())
            log("bluetooth: warning: %s paired without a key to keep", id.text().c_str());
        bonds.erase(std::remove_if(bonds.begin(), bonds.end(), [&](auto &x) { return x.addr == id; }), bonds.end());
        bonds.push_back(b);
        saveBondFile();
        allow(id);
        if (id.classic()) startClassic(id); // read its HID record and open its channels
        for (auto &[fd, c] : connections)
            if (c.addr == a || c.addr == id) c.name = b.name;
        pairing = Pairing::Idle;
        fresh.clear();
        log("bluetooth: paired %s (%s)", b.name.c_str(), id.text().c_str());
        candidates.erase(std::remove_if(candidates.begin(), candidates.end(),
                                        [&](auto &c) { return c.addr == a || c.addr == id; }),
                         candidates.end());
        publishStatus("paired " + b.name);
        captureUntil = std::min(captureUntil, now() + 15); // and the connection that follows
    }

    void forget(const std::string &text) {
        auto it = std::find_if(bonds.begin(), bonds.end(), [&](auto &b) { return b.addr.text() == text; });
        if (it == bonds.end()) return;
        Bond b = *it;
        bonds.erase(it);
        saveBondFile();
        Bytes p;
        b.addr.write(p);
        send(opRemoveDevice, p);
        p.push_back(1); // disconnect
        send(opUnpair, p);
        if (classics.count(b.addr)) dropClassic(b.addr, "forgotten");
        for (auto c = connections.begin(); c != connections.end();) {
            if (c->second.addr == b.addr) {
                close(c->second.fd);
                if (c->second.uhid >= 0) close(c->second.uhid);
                c = connections.erase(c);
            } else {
                ++c;
            }
        }
        log("bluetooth: forgot %s (%s)", b.name.c_str(), text.c_str());
        publishStatus("forgot " + (b.name.empty() ? std::string("device") : b.name));
    }

    void managementEvent(const std::uint8_t *p, size_t n) {
        if (n < 6) return;
        unsigned ev = get16(p), dev = get16(p + 2), len = get16(p + 4);
        const std::uint8_t *d = p + 6;
        if (len > n - 6) return;
        switch (ev) {
        case evComplete:
        case evStatus: {
            if (len < 3) return;
            unsigned op = get16(d), status = d[2];
            if (ev == evComplete && op == opReadIndexList && !status && len >= 5) {
                unsigned count = get16(d + 3);
                if (count && index < 0 && len >= 5 + 2 * count) setup(int(get16(d + 5)));
                if (!count) {
                    log("bluetooth: no adapter yet");
                    publishStatus("no bluetooth adapter found");
                }
            } else if (op == opReadUnconfigured && !status && len >= 5 && get16(d + 3)) {
                log("bluetooth: an adapter has no address (unconfigured); check the firmware");
            } else if (op == opSetPowered && dev == unsigned(index)) {
                powered = !status;
                if (status) log("bluetooth: cannot power on hci%d: %s", index, mgmtStatus(status).c_str());
                else {
                    log("bluetooth: ready");
                    logKernel(); // firmware and pairing crypto set-up
                    checkCrypto();
                }
                publishStatus(powered ? "ready" : "bluetooth failed to start");
            } else if (op == opPair && (ev == evComplete || status)) {
                paired(len >= 10 ? Address::read(d + 3) : target, status);
            } else if (op == opStartDiscovery && status && pairing == Pairing::Searching) {
                endPairing("cannot search: " + mgmtStatus(status));
            } else if (status && op != opStopDiscovery && op != opCancelPair && op != opConfirmName) {
                log("bluetooth: command 0x%04x failed: %s", op, mgmtStatus(status).c_str());
            }
            break;
        }
        case evIndexAdded:
            if (index < 0) setup(int(dev));
            break;
        case evIndexRemoved:
            if (int(dev) == index) {
                log("bluetooth: adapter hci%d removed", index);
                index = -1;
                powered = false;
                publishStatus("no bluetooth adapter found");
            }
            break;
        case evUnconfiguredAdded:
            log("bluetooth: adapter hci%u has no address (unconfigured)", dev);
            break;
        case evDeviceFound:
            if (len >= 14 && unsigned(get16(d + 12)) + 14 <= len)
                found(Address::read(d), std::int8_t(d[7]), get16(d + 8) | std::uint32_t(get16(d + 10)) << 16, d + 14,
                      get16(d + 12));
            break;
        case evDiscovering:
            // LE discovery stops after about ten seconds; keep searching until the deadline.
            if (len >= 2 && !d[1] && pairing == Pairing::Searching) send(opStartDiscovery, {scanAll});
            break;
        case evNewLtk:
            if (len >= 1 + ltkInfoSize && d[0]) {
                auto [a, k] = readLtk(d + 1);
                auto &b = fresh[a];
                b.addr = a;
                b.ltks.erase(std::remove_if(b.ltks.begin(), b.ltks.end(),
                                            [&](auto &x) { return x.central == k.central; }),
                             b.ltks.end());
                b.ltks.push_back(k);
                // A bonded device's keys may be refreshed on a later connection.
                for (auto &old : bonds)
                    if (old.addr == a && pairing == Pairing::Idle) {
                        old.ltks = b.ltks;
                        saveBondFile();
                    }
            }
            break;
        case evNewIrk:
            if (len >= 1 + 6 + irkInfoSize && d[0]) {
                Address rpa;
                std::copy_n(d + 1, 6, rpa.b.begin());
                rpa.type = leRandom;
                Address id = Address::read(d + 7);
                identities[rpa] = id;
                auto &b = fresh[id];
                b.addr = id;
                std::array<std::uint8_t, 16> v{};
                std::copy_n(d + 14, 16, v.begin());
                b.irk = v;
                if (fresh.count(rpa) && !(rpa == id)) {
                    for (auto &k : fresh[rpa].ltks) b.ltks.push_back(k);
                    fresh.erase(rpa);
                }
            }
            break;
        case evConnected:
            if (len >= 13) {
                Address a = Address::read(d);
                unsigned eirLen = get16(d + 11);
                if (13 + eirLen <= len) {
                    auto ad = parseAdvert(d + 13, eirLen);
                    if (!ad.name.empty()) names[a] = ad.name;
                }
                log("bluetooth: %s connected", a.text().c_str());
            }
            break;
        case evDisconnected:
            if (len >= 8) log("bluetooth: %s disconnected (reason %u)", Address::read(d).text().c_str(), d[7]);
            break;
        case evUserConfirm:
            // Just Works, or numeric comparison with a device that shows a
            // number: a device only reaches this host after the user chose to
            // pair, and the Bluetooth screen has no yes/no prompt.
            if (len >= 7) {
                Bytes r(d, d + 7);
                send(opUserConfirmReply, r);
            }
            break;
        case evNewLinkKey:
            if (len >= 1 + linkKeyInfoSize) {
                auto [a, k] = readLinkKey(d + 1);
                fresh[a].addr = a;
                fresh[a].linkKey = k;
                if (pairing == Pairing::Idle)
                    if (Bond *b = bondFor(a)) { // a bonded device's key may change
                        b->linkKey = k;
                        saveBondFile();
                    }
            }
            break;
        case evPinCodeRequest:
            // Legacy pairing (before Bluetooth 2.1). A keyboard types the PIN
            // shown on screen; anything else gets the customary 0000.
            if (len >= 7) {
                Address a = Address::read(d);
                bool keyboard = classes.count(a) && keyboardClass(classes[a]);
                char pin[8] = "0000";
                if (keyboard) {
                    std::uint32_t r = 0;
                    int f = ::open("/dev/urandom", O_RDONLY | O_CLOEXEC);
                    if (f >= 0) {
                        if (::read(f, &r, sizeof r) != sizeof r) r = std::uint32_t(now() * 1000);
                        close(f);
                    }
                    std::snprintf(pin, sizeof pin, "%06u", unsigned(r % 1000000));
                }
                Bytes p(d, d + 7);
                p.push_back(std::uint8_t(std::strlen(pin)));
                Bytes code(16, 0);
                std::memcpy(code.data(), pin, std::strlen(pin));
                p.insert(p.end(), code.begin(), code.end());
                send(opPinCodeReply, p);
                log("bluetooth: legacy pairing with %s", a.text().c_str());
                if (keyboard && pairing == Pairing::Pairing) {
                    pairDeadline = now() + passkeySeconds;
                    publishStatus(std::string("type ") + pin + " on the keyboard then press return");
                }
            }
            break;
        case evPasskeyNotify:
            // Passkey entry: the kernel picked a code for the keyboard to type.
            // The same event repeats as the keyboard reports each key typed.
            if (len >= 12 && pairing == Pairing::Pairing) {
                unsigned long code = get16(d + 7) | (unsigned long)get16(d + 9) << 16;
                unsigned entered = d[11];
                char text[96];
                if (entered)
                    std::snprintf(text, sizeof text, "type %06lu on the keyboard then press return (%u typed)", code, entered);
                else
                    std::snprintf(text, sizeof text, "type %06lu on the keyboard then press return", code);
                if (!entered) log("bluetooth: showing a passkey for %s", Address::read(d).text().c_str());
                pairDeadline = now() + passkeySeconds;
                publishStatus(text);
            }
            break;
        case evUserPasskey:
            // The device shows a code for this host to type: not supported.
            if (len >= 7) {
                Bytes r(d, d + 7);
                send(opUserPasskeyNegReply, r);
                log("bluetooth: %s asked for a passkey to be typed on the pi", Address::read(d).text().c_str());
            }
            break;
        case evAuthFailed:
            if (len >= 8) {
                log("bluetooth: %s authentication failed (%u)", Address::read(d).text().c_str(), d[7]);
                if (pairing == Pairing::Pairing && Address::read(d) == target) pairingFailed(mgmtStatus(d[7]));
            }
            break;
        }
    }

    void accept() {
        L2Address peer{};
        socklen_t len = sizeof peer;
        int fd = accept4(listener, reinterpret_cast<sockaddr *>(&peer), &len, SOCK_NONBLOCK | SOCK_CLOEXEC);
        if (fd < 0) return;
        Connection c;
        c.fd = fd;
        std::copy_n(peer.addr, 6, c.addr.b.begin());
        c.addr.type = peer.type;
        c.name = "device";
        for (auto &b : bonds)
            if (b.addr == c.addr && !b.name.empty()) c.name = b.name;
        if (names.count(c.addr) && c.name == "device") c.name = names[c.addr];
        c.deadline = now() + connectSeconds;
        secure(c, securityMedium);
        log("bluetooth: %s opened att", c.addr.text().c_str());
        connections[fd] = std::move(c);
    }

    // HID over GATT needs an encrypted link. Asking for it starts encryption
    // with a stored key, or pairing; the socket is writable again once done.
    void secure(Connection &c, std::uint8_t level) {
        Security s{level, 0};
        // Some kernels answer EINVAL when the link is already secure enough;
        // either way the socket turns writable and reads that still need
        // encryption come back as NeedSecurity.
        if (setsockopt(c.fd, solBluetooth, optSecurity, &s, sizeof s) && errno != EINVAL)
            log("bluetooth: security on %s: %s", c.addr.text().c_str(), strerror(errno));
        c.waiting = true;
    }

    void drop(int fd, const char *why) {
        auto &c = connections[fd];
        log("bluetooth: %s closed: %s", c.addr.text().c_str(), why);
        close(c.fd);
        bool wasReady = c.gatt.ready();
        if (c.uhid >= 0) close(c.uhid); // destroys the HID device
        connections.erase(fd);
        if (wasReady) refresh();
    }

    bool write(Connection &c, const Bytes &b) {
        if (::send(c.fd, b.data(), b.size(), MSG_NOSIGNAL) < 0 && errno != EAGAIN) return false;
        return true;
    }

    void createHid(Connection &c) {
        auto &h = c.gatt.hid();
        c.uhid = ::open("/dev/uhid", O_RDWR | O_CLOEXEC | O_NONBLOCK);
        if (c.uhid < 0) {
            log("bluetooth: /dev/uhid: %s", strerror(errno));
            return;
        }
        uhid_event ev{};
        ev.type = UHID_CREATE2;
        auto &cr = ev.u.create2;
        snprintf(reinterpret_cast<char *>(cr.name), sizeof cr.name, "%s", c.name.c_str());
        snprintf(reinterpret_cast<char *>(cr.phys), sizeof cr.phys, "fm16-bluetooth");
        snprintf(reinterpret_cast<char *>(cr.uniq), sizeof cr.uniq, "%s", c.addr.text().c_str());
        cr.rd_size = std::uint16_t(std::min<size_t>(h.reportMap.size(), sizeof cr.rd_data));
        std::copy_n(h.reportMap.begin(), cr.rd_size, cr.rd_data);
        cr.bus = 0x05; // BUS_BLUETOOTH
        cr.vendor = h.vendor;
        cr.product = h.product;
        cr.version = h.version;
        if (::write(c.uhid, &ev, sizeof ev) < 0) {
            log("bluetooth: uhid create: %s", strerror(errno));
            close(c.uhid);
            c.uhid = -1;
            return;
        }
        log("bluetooth: %s ready as %04x:%04x, %zu reports", c.name.c_str(), h.vendor, h.product, h.reports.size());
    }

    void input(Connection &c, const Bytes &report) {
        if (c.uhid < 0) return;
        uhid_event ev{};
        ev.type = UHID_INPUT2;
        ev.u.input2.size = std::uint16_t(std::min<size_t>(report.size(), sizeof ev.u.input2.data));
        std::copy_n(report.begin(), ev.u.input2.size, ev.u.input2.data);
        if (::write(c.uhid, &ev, sizeof ev) < 0 && errno != EAGAIN) log("bluetooth: uhid input: %s", strerror(errno));
    }

    void readAtt(int fd) {
        auto &c = connections[fd];
        std::uint8_t buf[1024];
        for (;;) {
            auto n = recv(fd, buf, sizeof buf, 0);
            if (n == 0 || (n < 0 && errno != EAGAIN)) {
                drop(fd, n == 0 ? "disconnected" : strerror(errno));
                return;
            }
            if (n < 0) return;
            auto r = c.gatt.receive(buf, size_t(n));
            for (auto &b : r.send)
                if (!write(c, b)) {
                    drop(fd, strerror(errno));
                    return;
                }
            switch (r.event) {
            case Gatt::Event::Input:
                input(c, r.input);
                break;
            case Gatt::Event::Ready:
                createHid(c);
                publishStatus(c.name + " connected");
                break;
            case Gatt::Event::NeedSecurity:
                if (++c.securityTries > 2) {
                    drop(fd, "the device refused this link's security");
                    return;
                }
                secure(c, c.securityTries > 1 ? securityHigh : securityMedium);
                c.resend = true;
                break;
            case Gatt::Event::Failed:
                drop(fd, r.error.c_str());
                return;
            case Gatt::Event::None:
                break;
            }
        }
    }

    void writable(int fd) {
        auto &c = connections[fd];
        c.waiting = false;
        if (!c.started) {
            c.started = true;
            if (!write(c, c.gatt.start())) drop(fd, strerror(errno));
        } else if (c.resend) {
            c.resend = false;
            if (!write(c, c.gatt.resend())) drop(fd, strerror(errno));
        }
    }

    // Output reports (rumble, keyboard lights) go to the device; report requests are refused.
    void readHid(Connection &c) {
        uhid_event ev{};
        while (::read(c.uhid, &ev, sizeof ev) > 0) {
            if (ev.type == UHID_OUTPUT) {
                std::uint8_t type = ev.u.output.rtype == UHID_OUTPUT_REPORT ? 2 : 3;
                if (auto b = c.gatt.output(ev.u.output.data, ev.u.output.size, type)) write(c, *b);
            } else if (ev.type == UHID_GET_REPORT) {
                uhid_event r{};
                r.type = UHID_GET_REPORT_REPLY;
                r.u.get_report_reply.id = ev.u.get_report.id;
                r.u.get_report_reply.err = EIO;
                ::write(c.uhid, &r, sizeof r);
            } else if (ev.type == UHID_SET_REPORT) {
                uhid_event r{};
                r.type = UHID_SET_REPORT_REPLY;
                r.u.set_report_reply.id = ev.u.set_report.id;
                r.u.set_report_reply.err = EIO;
                ::write(c.uhid, &r, sizeof r);
            }
        }
    }

    // ---- Classic Bluetooth HID ----

    static int socketError(int fd) {
        int err = 0;
        socklen_t len = sizeof err;
        getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len);
        return err;
    }

    // After pairing: read the HID record if it is not known, then open the
    // control and interrupt channels and hand them to HIDP.
    void startClassic(const Address &a) {
        if (classics.count(a)) dropClassic(a, "restarting");
        Classic c;
        c.addr = a;
        Bond *b = bondFor(a);
        c.name = b && !b->name.empty() ? b->name : "device";
        c.deadline = now() + connectSeconds;
        classics[a] = std::move(c);
        advance(classics[a]);
    }

    void advance(Classic &c) {
        Bond *b = bondFor(c.addr);
        if (!b) return dropClassic(c.addr, "not paired");
        if (!b->hid) {
            if (c.sdp < 0) {
                c.sdp = connectPsm(c.addr, psmSdp, securityLow);
                c.sdpConnecting = true;
                if (c.sdp < 0) return dropClassic(c.addr, "cannot reach the device");
                log("bluetooth: reading %s's hid record", c.name.c_str());
            }
            return;
        }
        if (c.ctrl < 0) {
            if (c.incoming) return; // waiting for the device
            c.ctrl = connectPsm(c.addr, psmHidControl, securityMedium);
            c.ctrlConnecting = true;
            if (c.ctrl < 0) return dropClassic(c.addr, "cannot open the control channel");
            return;
        }
        if (!c.ctrlUp) return;
        if (c.intr < 0) {
            if (c.incoming) return; // the device opens interrupt next
            c.intr = connectPsm(c.addr, psmHidInterrupt, securityMedium);
            c.intrConnecting = true;
            if (c.intr < 0) return dropClassic(c.addr, "cannot open the interrupt channel");
            return;
        }
        if (c.intrUp && !c.running) addHidp(c, *b);
    }

    void addHidp(Classic &c, const Bond &b) {
        if (hidp < 0) return dropClassic(c.addr, "no classic hid support in the kernel");
        HidRecord h = *b.hid;
        HidpConnAdd req{};
        req.ctrlSock = c.ctrl;
        req.intrSock = c.intr;
        req.parser = h.parser;
        req.rdSize = std::uint16_t(h.descriptor.size());
        req.rdData = h.descriptor.data();
        req.country = h.country;
        req.subclass = h.subclass;
        req.vendor = h.vendor;
        req.product = h.product;
        req.version = h.version;
        std::snprintf(req.name, sizeof req.name, "%s", c.name.c_str());
        if (ioctl(hidp, hidpConnAdd, &req) < 0) {
            log("bluetooth: hidp: %s", strerror(errno));
            return dropClassic(c.addr, "the kernel refused the device");
        }
        c.running = true;
        log("bluetooth: %s ready as %04x:%04x (classic)", c.name.c_str(), h.vendor, h.product);
        publishStatus(c.name + " connected");
    }

    void dropClassic(const Address &a, const char *why) {
        auto it = classics.find(a);
        if (it == classics.end()) return;
        auto &c = it->second;
        log("bluetooth: %s closed: %s", c.addr.text().c_str(), why);
        for (int fd : {c.sdp, c.ctrl, c.intr})
            if (fd >= 0) close(fd);
        bool wasRunning = c.running;
        classics.erase(it);
        if (wasRunning) refresh();
        else if (std::strcmp(why, "restarting") && std::strcmp(why, "forgotten"))
            publishStatus(std::string("could not connect: ") + why);
    }

    void readSdp(Classic &c) {
        std::uint8_t buf[1024];
        for (;;) {
            auto n = recv(c.sdp, buf, sizeof buf, 0);
            if (n < 0 && errno == EAGAIN) return;
            if (n <= 0) return dropClassic(c.addr, "the sdp channel closed");
            auto r = c.client.receive(buf, size_t(n));
            if (!r.error.empty()) return dropClassic(c.addr, r.error.c_str());
            if (!r.send.empty() && ::send(c.sdp, r.send.data(), r.send.size(), MSG_NOSIGNAL) < 0)
                return dropClassic(c.addr, strerror(errno));
            if (r.done) {
                Bond *b = bondFor(c.addr);
                if (!b) return dropClassic(c.addr, "not paired");
                b->hid = c.client.record();
                if ((b->name.empty() || b->name == "device" || b->name == className(classes[c.addr])) &&
                    !b->hid->name.empty())
                    c.name = b->name = b->hid->name;
                saveBondFile();
                log("bluetooth: %s: hid record %04x:%04x, %zu byte descriptor", c.name.c_str(), b->hid->vendor,
                    b->hid->product, b->hid->descriptor.size());
                close(c.sdp);
                c.sdp = -1;
                return advance(c);
            }
        }
    }

    // A channel finished connecting (or failed).
    void classicConnected(Classic &c, int fd) {
        if (int err = socketError(fd)) return dropClassic(c.addr, strerror(err));
        if (fd == c.sdp) {
            c.sdpConnecting = false;
            Bytes req = c.client.start();
            if (::send(c.sdp, req.data(), req.size(), MSG_NOSIGNAL) < 0) return dropClassic(c.addr, strerror(errno));
            return;
        }
        if (fd == c.ctrl) c.ctrlConnecting = false, c.ctrlUp = true;
        if (fd == c.intr) c.intrConnecting = false, c.intrUp = true;
        advance(c);
    }

    // A bonded classic device reconnecting opens control, then interrupt.
    void acceptClassic(int listenFd, bool control) {
        L2Address peer{};
        socklen_t len = sizeof peer;
        int fd = accept4(listenFd, reinterpret_cast<sockaddr *>(&peer), &len, SOCK_NONBLOCK | SOCK_CLOEXEC);
        if (fd < 0) return;
        Address a;
        std::copy_n(peer.addr, 6, a.b.begin());
        a.type = bredr;
        Bond *b = bondFor(a);
        if (!b) {
            log("bluetooth: refused hid channel from unpaired %s", a.text().c_str());
            close(fd);
            return;
        }
        if (control) {
            if (classics.count(a) && classics[a].running) dropClassic(a, "reconnecting");
            if (classics.count(a)) { // the device won the race against this host's own connection
                auto &old = classics[a];
                for (int *p : {&old.ctrl, &old.intr})
                    if (*p >= 0) close(*p), *p = -1;
                old.ctrlUp = old.intrUp = old.ctrlConnecting = old.intrConnecting = false;
            } else {
                Classic c;
                c.addr = a;
                c.name = b->name.empty() ? "device" : b->name;
                classics[a] = std::move(c);
            }
            auto &c = classics[a];
            c.incoming = true;
            c.ctrl = fd;
            c.ctrlUp = true;
            c.deadline = now() + connectSeconds;
            log("bluetooth: %s opened hid control", a.text().c_str());
            advance(c);
        } else {
            auto it = classics.find(a);
            if (it == classics.end() || !it->second.ctrlUp || it->second.intr >= 0) {
                log("bluetooth: unexpected hid interrupt channel from %s", a.text().c_str());
                close(fd);
                return;
            }
            it->second.intr = fd;
            it->second.intrUp = true;
            advance(it->second);
        }
    }

    void commands() {
        std::uint64_t v;
        while (::read(wake, &v, sizeof v) > 0) {
        }
        if (wantCancel.exchange(false)) cancelPairing();
        if (wantPair.exchange(false)) startPairing();
        std::vector<std::string> forgets, picks;
        {
            std::lock_guard g(lock);
            forgets.swap(wantForget);
            picks.swap(wantPairWith);
        }
        for (auto &a : forgets) forget(a);
        for (auto &id : picks) pairWith(id);
    }

    void run() {
        loadBondFile();
        publishStatus("starting");
        if (!open()) {
            publishStatus("bluetooth is not available");
            return;
        }
        send(opReadIndexList, {}, devNone);
        send(opReadUnconfigured, {}, devNone);
        while (!stop) {
            std::vector<pollfd> fds{{wake, POLLIN, 0}, {mgmt, POLLIN, 0}, {listener, POLLIN, 0},
                                    {controlListener, POLLIN, 0}, {interruptListener, POLLIN, 0},
                                    {monitor, POLLIN, 0}};
            std::vector<int> owners{-1, -1, -1, -1, -1, -1};
            for (auto &[fd, c] : connections) {
                fds.push_back({fd, short(POLLIN | (c.waiting ? POLLOUT : 0)), 0});
                owners.push_back(fd);
                if (c.uhid >= 0) {
                    fds.push_back({c.uhid, POLLIN, 0});
                    owners.push_back(-fd - 2); // the uhid of connection fd
                }
            }
            // Classic channels after the LE ones: (index in fds, device).
            size_t firstClassic = fds.size();
            std::vector<std::pair<Address, int>> classicFds;
            for (auto &[a, c] : classics) {
                auto add = [&](int fd, bool connecting, short readable) {
                    if (fd < 0) return;
                    fds.push_back({fd, short(connecting ? POLLOUT : readable), 0});
                    classicFds.push_back({a, fd});
                };
                add(c.sdp, c.sdpConnecting, POLLIN);
                add(c.ctrl, c.ctrlConnecting, 0); // HIDP reads these; watch for hang-ups only
                add(c.intr, c.intrConnecting, 0);
            }
            double t = now(), next = t + 1;
            if (pairing != Pairing::Idle) next = std::min(next, pairDeadline);
            if (captureUntil) next = std::min(next, captureUntil);
            for (auto &[fd, c] : connections)
                if (!c.gatt.ready()) next = std::min(next, c.deadline);
            for (auto &[a, c] : classics)
                if (!c.running) next = std::min(next, c.deadline);
            int timeout = std::max(0, int((next - t) * 1000));
            if (::poll(fds.data(), fds.size(), timeout) < 0 && errno != EINTR) {
                log("bluetooth: poll: %s", strerror(errno));
                return;
            }
            if (fds[0].revents) commands();
            if (fds[1].revents & POLLIN) {
                std::uint8_t buf[1024];
                ssize_t n;
                while ((n = recv(mgmt, buf, sizeof buf, 0)) > 0) managementEvent(buf, size_t(n));
            }
            if (fds[2].revents & POLLIN) accept();
            if (fds[3].revents & POLLIN) acceptClassic(controlListener, true);
            if (fds[4].revents & POLLIN) acceptClassic(interruptListener, false);
            for (size_t i = 0; i < classicFds.size(); ++i) {
                auto &[a, fd] = classicFds[i];
                short ev = fds[firstClassic + i].revents;
                auto it = classics.find(a);
                if (!ev || it == classics.end()) continue;
                auto &c = it->second;
                if (fd != c.sdp && fd != c.ctrl && fd != c.intr) continue; // closed meanwhile
                bool connecting = (fd == c.sdp && c.sdpConnecting) || (fd == c.ctrl && c.ctrlConnecting) ||
                                  (fd == c.intr && c.intrConnecting);
                if (connecting) classicConnected(c, fd);
                else if (fd == c.sdp && (ev & POLLIN)) readSdp(c);
                else if (ev & (POLLHUP | POLLERR)) {
                    int err = socketError(fd);
                    dropClassic(a, err ? strerror(err) : "disconnected");
                }
            }
            if (monitor >= 0 && (fds[5].revents & POLLIN)) readMonitor();
            for (size_t i = 6; i < firstClassic; ++i) {
                int owner = owners[i];
                int fd = owner >= 0 ? owner : -owner - 2;
                if (!connections.count(fd) || !fds[i].revents) continue;
                auto &c = connections[fd];
                if (owner < 0) {
                    readHid(c);
                } else if (fds[i].revents & (POLLHUP | POLLERR) && !(fds[i].revents & POLLIN)) {
                    int err = 0;
                    socklen_t len = sizeof err;
                    getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len);
                    drop(fd, err ? strerror(err) : "disconnected");
                } else {
                    if ((fds[i].revents & POLLOUT) && c.waiting) writable(fd);
                    if ((fds[i].revents & POLLIN) && connections.count(fd)) readAtt(fd);
                }
            }
            t = now();
            if (pairing == Pairing::Searching && t >= pairDeadline)
                endPairing("nothing found: put the device in pairing mode and try again");
            else if (pairing == Pairing::Pairing && t >= pairDeadline)
                cancelPairing();
            for (auto it = connections.begin(); it != connections.end();) {
                int fd = it++->first;
                auto &c = connections[fd];
                if (!c.gatt.ready() && t >= c.deadline) drop(fd, "the device did not answer");
            }
            for (auto it = classics.begin(); it != classics.end();) {
                auto a = it++->first;
                if (!classics[a].running && t >= classics[a].deadline) dropClassic(a, "the device did not answer");
            }
            if (captureUntil && t >= captureUntil && pairing == Pairing::Idle) stopCapture();
        }
    }

    void poke() {
        std::uint64_t one = 1;
        if (wake >= 0) ::write(wake, &one, sizeof one);
    }

    ~Impl() {
        stop = true;
        poke();
        if (thread.joinable()) thread.join();
        for (auto &[fd, c] : connections) {
            close(fd);
            if (c.uhid >= 0) close(c.uhid);
        }
        for (auto &[a, c] : classics)
            for (int fd : {c.sdp, c.ctrl, c.intr})
                if (fd >= 0) close(fd);
        for (int fd : {mgmt, listener, wake, controlListener, interruptListener, hidp, monitor})
            if (fd >= 0) close(fd);
    }
};

Bluetooth::Bluetooth() : impl(std::make_unique<Impl>()) {}
Bluetooth::~Bluetooth() = default;

void Bluetooth::start(const std::string &bondFile) {
    impl->bondFile = bondFile;
    impl->wake = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK); // before any pair() can poke it
    impl->thread = std::thread([this] { impl->run(); });
}

void Bluetooth::pair() {
    impl->wantPair = true;
    impl->poke();
}

void Bluetooth::pairWith(const std::string &id) {
    {
        std::lock_guard g(impl->lock);
        impl->wantPairWith.push_back(id);
    }
    impl->poke();
}

void Bluetooth::cancel() {
    impl->wantCancel = true;
    impl->poke();
}

void Bluetooth::forget(const std::string &address) {
    {
        std::lock_guard g(impl->lock);
        impl->wantForget.push_back(address);
    }
    impl->poke();
}

Bluetooth::Status Bluetooth::status() const {
    std::lock_guard g(impl->lock);
    return impl->shown;
}

} // namespace pi
