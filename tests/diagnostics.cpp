#include "machine.hpp"
#include <iostream>
using namespace fm;

static bool prompt(Machine &m) {
    auto &c = m.cpu[0];
    return c.pc >= ROM && c.blocked && c.ext == 1024 && c.pointer(14) == TOP &&
           !m.unlocked && !m.active && !m.reg(TOKEN) && !c.fault && !m.reg(CORE_STATUS);
}
static void type(Machine &m, std::string command) {
    for (char key : command + "\r") {
        m.key(key, true);
        m.key(key, false);
    }
}
int main() {
    Machine m;
    m.load(file("furyos.bin"));
    if (!m.mount(file("Diagnostics.f32"), false))
        return 1;
    // Allow the firmware to load the program, then intercept the guest's own read.
    m.run(43000000);
    while (m.ticks < 48000000 && !(m.cpu[0].pc < 0x40000 && m.disk.busy &&
                                   m.reg(LBA) == 0 && m.reg(TARGET_H) == 46))
        m.run(1000);
    if (m.ticks == 48000000 || m.unlocked || m.cpu[0].fault) {
        std::cerr << "diagnostic did not reach the VRAM read\n";
        return 1;
    }
    Machine ejected = m;
    ejected.eject();
    ejected.run(16000000);
    auto &c = ejected.cpu[0];
    if (!prompt(ejected) || c.r[7] != 0xdead || c.fault || ejected.disk.busy ||
        ejected.reg(DISK_STATUS) != 4) {
        std::cerr << "ejection did not produce a clean native failure\n";
        return 1;
    }
    m.attach(1, true);
    m.attach(3, true);
    m.run(3000000);
    if (!prompt(m) || m.cpu[0].r[7] != 0x600d || m.cpu[0].r[6] != 10 ||
        m.cpu[0].fault || m.cpu[1].fault || m.timers[1].left || m.disk.dirty ||
        !m.links[1].empty() || !m.links[3].empty()) {
        std::cerr << "partial loopback population or timer cleanup failed\n";
        return 1;
    }

    if (!ejected.mount(file("Diagnostics.f32"),false)) return 1;
    type(ejected,"RUN");
    ejected.run(500000);
    if (!prompt(ejected) || ejected.disk.busy || ejected.reg(DISK_STATUS) != 4) return 1;
    for (int i=0; i<3; ++i) {
        m.attach(0,i%2==0);
        type(m,"RUN");
        m.run(8000000);
        if (!prompt(m) || m.cpu[0].r[7]!=0x600d || m.cpu[0].r[6]!=(i%2 ? 10 : 11)) {
            std::cerr << "rerun failed " << i << " pc=" << std::hex << m.cpu[0].pc
                      << " result=" << m.cpu[0].r[7] << "\n";
            return 1;
        }
    }
}
