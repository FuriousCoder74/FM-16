// Check SDK-generated fixtures after the real ROM has finished loading them.
#include "boot_order.hpp"
#include <algorithm>
#include <iostream>
using namespace fm;

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << " failed " << #x \
    << " tick " << m.ticks << " pc " << std::hex << m.cpu[0].pc << "\n"; return 1; } } while (0)

int main(int argc, char **argv) {
    if (argc < 3) return 1;
    Machine m;
    m.load(file("furyos.bin"));
    std::string mode = argv[1];
    auto image = file(argv[2]);
    auto command = [&](std::string line) {
        for (char c : line + "\r") {
            m.key(c, true);
            m.key(c, false);
        }
    };
    if (mode == "hd" || mode == "cold") {
        m.installCard(1, Machine::FuryDrive);
        m.drives[1].model = 2;
        CHECK(argc == 4 && m.mountDrive(1, std::filesystem::path(argv[3]), false));
        if (mode == "cold") BootOrder::parse("internal,link2").apply(m);
        else {
            m.run(45000000);
            command("RUN LINK2:/BOOT.EXE");
        }
    } else if (mode == "diskload") {
        CHECK(m.mount(image, false));
        m.schedule({Input::Key, 0, 481, 1, 0});
        m.schedule({Input::Key, 100000, 481, 0, 0});
        m.run(45000000);
        CHECK(m.cpu[0].blocked && m.cpu[0].pc >= ROM);
        command("DISKLOAD");
    } else {
        CHECK(m.mount(image, false));
        m.run(42000000);
    }
    auto &cpu = m.cpu[0];
    auto monitor = [&] { return cpu.blocked && cpu.ext == 1024 && cpu.pc >= ROM && m.keys.empty(); };
    bool interrupted = false;
    std::fill_n(m.mem.begin() + 0x2a0000, 65539, 0x55);
    do {
        m.run(10000);
        CHECK(!cpu.fault && m.cpu[1].stage == Stopped);
        if (mode == "reject") CHECK(!m.unlocked);
        if (mode == "interrupt" && !interrupted && m.unlocked && m.disk.busy && m.mem[0]) {
            CHECK(m.mount(image, false)); // Identical bytes, different media generation.
            interrupted = true;
        }
    } while (m.ticks < 400000000 && !monitor() && cpu.stage != Stopped);
    CHECK(!m.unlocked && !m.disk.busy && !m.reg(TOKEN));
    if (mode == "reject" || mode == "interrupt") {
        CHECK(interrupted == (mode == "interrupt"));
        CHECK(monitor() && cpu.r[7] != 0x600d);
        if (!interrupted) CHECK(!m.mem[0] && !m.mem[1]);
        return 0;
    }
    CHECK(cpu.stage == Stopped && cpu.r[7] == 0x600d);
    // Compare every byte to the flat reference, even for fragmented HD reads.
    const Byte *exe = image.data() + 72 * 512;
    constexpr Addr bases[] = {0, RAM, 0x200000, 0x300000, 0x320000};
    auto u32 = [](const Byte *p) { return pair(read(p), read(p + 2)); };
    for (int i = 0; i < read(exe + 16); ++i) {
        auto seg = exe + 32 + 24 * i;
        auto first = m.mem.begin() + bases[seg[0]] + u32(seg + 4);
        auto last = first + u32(seg + 16);
        if (seg[1]) {
            CHECK(std::all_of(first, last, [](Byte b) { return !b; }));
            CHECK(first[-1] == 0x55 && *last == 0x55);
        } else {
            CHECK(std::equal(first, last, exe + u32(seg + 8)));
        }
    }
    std::cout << mode << " completed by tick " << m.ticks << "\n";
}
