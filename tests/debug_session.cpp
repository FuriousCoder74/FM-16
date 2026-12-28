#include "debug.hpp"
#include <iostream>
using namespace fm;
using namespace fm::debug;

namespace {
void require(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void ports() {
    Machine m;
    Session session(m);
    m.key(65, true);
    m.mouse(8, -2, 1);
    m.installSampler(1);
    m.samplers[1].peak = 900;
    m.samplers[1].input = {1, 2, 3, 4};
    m.links[0].push_back(0x1234);
    m.reg(PAL) = 9;
    m.reg(LUT_INDEX) = 37;
    m.reg(X_INDEX) = 4;
    m.reg(V0_GATE) = 1;
    m.voices[0].position = 100;
    m.pipe[1].push_back(27);
    m.video.cmd[0] = 100; // invalid list opcode
    m.video.cmd[1] = 0;
    m.video.fetched = 1;
    m.video.length = 1;
    m.render();
    require(m.reg(GPU) == 4, "bad list should fault");
    auto hash = m.stateHash();
    for (auto name :
         {"system", "pipes", "cpu0", "cpu1", "dma", "prism", "clover", "disk", "input", "link"})
        require(!session.devices(name).empty(), "empty device view");
    require(session.devices("prism").find("\"gpu\":4") != string::npos, "missing list fault");
    require(session.devices("link").find("\"peak\":900") != string::npos, "missing peak");
    require(session.devices("input").find("\"dx\":8") != string::npos, "missing mouse delta");
    require(session.devices("clover").find("\"position\":100") != string::npos, "missing voice");
    require(m.stateHash() == hash, "device inspection altered guest state");
    for (Addr p : {KEY, DX, DY, FIFO, L0_IN, L0_PEAK, COLOR, X_DATA, LUT_DATA}) {
        bool rejected = false;
        try {
            memory(p, 2);
        } catch (const std::runtime_error &) {
            rejected = true;
        }
        require(rejected, "MMIO exposed as memory");
    }
}

void clover() {
    Machine m;
    Session session(m);
    m.cpu[0].stage = Stopped;
    m.reg(PLAY) = 1;
    m.due = 0;
    m.phase = 24000000 - 22050;
    session.addWatch("read", 0x300005, 1, "clover");
    auto hit = session.advance(Action::Continue, 2);
    require(hit.transaction && hit.transaction->address == 0x300004 && !hit.transaction->store,
            "missing Clover score read");
    m.aramBusy = 2;
    m.effectWrites.push_back({m.ticks + 1, 0x300010, 0xbeef});
    session.addWatch("write", 0x300011, 1, "clover");
    hit = session.advance(Action::Continue, 1);
    require(hit.reason == "limit", "effect reported before commit");
    hit = session.advance(Action::Continue, 1);
    require(hit.transaction && hit.transaction->value == 0xbeef && read(&m.mem[0x300010]) == 0xbeef,
            "effect missing at commit");
}

void atomicAccess() {
    Machine m;
    Session session(m);
    auto &c = m.cpu[0];
    c.stage = Bus;
    c.ir = CAS << 10;
    c.ext = 2;
    c.r[2] = 0xcafe;
    c.addr = RAM;
    c.next = ROM + 4;
    session.addWatch("write", RAM, 2, "cpu0");
    auto first = session.advance(Action::Continue, 1);
    require(first.reason == "limit" && c.exclusive, "CAS reported during read phase");
    auto second = session.advance(Action::Continue, 1);
    require(second.transaction && second.transaction->old == 0 &&
                second.transaction->value == 0xcafe,
            "CAS write not reported");
    require(!m.observer, "session observer leaked");
}

void diskLifecycle() {
    Machine m;
    Session session(m);
    require(m.mount(std::vector<Byte>(33554432), false), "mount failed");
    auto info = session.devices("disk");
    require(info.find("\"writable\":0") != string::npos &&
                info.find("\"generation\":1") != string::npos,
            "incorrect media metadata");
    m.eject();
    info = session.devices("disk");
    require(info.find("\"mounted\":0") != string::npos &&
                info.find("\"generation\":2") != string::npos,
            "incorrect eject metadata");
}
} // namespace
int main() {
    try {
        ports();
        clover();
        atomicAccess();
        diskLifecycle();
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
