#include "setup.hpp"
#include <iostream>
using namespace fm;

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << " failed " << #x << "\n"; return 1; } } while (0)

int main(int argc, char **argv) {
    CHECK(argc == 2);
    std::filesystem::path root = argv[1];
    auto rom = file("furyos.bin");
    auto disk = file("Diagnostics.f32");
    auto fresh = [&](std::string order, bool internal, std::string first = "one") {
        Machine m;
        m.load(rom);
        if (internal && !m.mount(disk, false)) throw std::runtime_error("internal mount");
        for (int k : {0, 1}) {
            m.installCard(k, Machine::FuryDrive);
            m.drives[k].model = 2;
            if (!m.mountDrive(k, root / (k ? "two" : first), false))
                throw std::runtime_error("HD mount");
        }
        if (!order.empty()) BootOrder::parse(order).apply(m);
        return m;
    };
    auto prompt = [](Machine &m, Word expected) {
        m.run(10000);
        auto &c = m.cpu[0];
        for (int i = 0; i < 7000; ++i) {
            if (c.blocked && c.ext == 1024 && m.keys.empty() && c.pc >= ROM) break;
            m.run(10000);
        }
        if (c.fault || !c.blocked || c.ext != 1024 || m.unlocked || m.disk.busy ||
            m.dma[1].busy() || m.reg(TOKEN) || m.cpu[1].stage != Stopped ||
            !std::all_of(&m.mem[BootOrder::record], &m.mem[BootOrder::record + 16],
                         [](Byte b) { return b == 0; })) return false;
        return expected ? m.fetchedProgram && c.r[7] == expected : !m.fetchedProgram;
    };
    auto command = [&](Machine &m, std::string text, Word expected) {
        m.cpu[0].r[7] = 0;
        for (char ch : text + "\r") {
            m.key(ch, true);
            m.key(ch, false);
        }
        return prompt(m, expected);
    };

    // Insert once, discard the host machine, then boot with only persisted
    // settings and the original image. No explicit Remember action.
    auto preferences = root/"setup.txt";
    {
        Machine m;
        m.installCard(1, Machine::FuryDrive);
        m.drives[1].model = 2;
        CHECK(m.mountDrive(1, root/"two", true));
        Setup setup;
        setup.boot = BootOrder::parse("internal,link2");
        setup.saveAttachment(preferences, m, 1);
    }
    {
        auto setup = Setup::load(preferences, {});
        Machine cold;
        cold.load(rom);
        CHECK(setup.restoreDesktop(cold).empty());
        CHECK(cold.drives[1].type == 2 && !cold.drives[1].writable);
        setup.boot.apply(cold);
        CHECK(prompt(cold, 102));
        CHECK(cold.ejectDrive(1));
        setup.saveAttachment(preferences, cold, 1);
    }
    {
        auto setup = Setup::load(preferences, {});
        Machine empty;
        empty.load(rom);
        CHECK(setup.restoreDesktop(empty).empty());
        CHECK(empty.drives[1].model == 2 && !empty.drives[1].type);
        setup.boot.apply(empty);
        CHECK(prompt(empty, 0));
    }

    BootOrder order;
    order.toggle(2);
    CHECK(order.text() == "internal,link2");
    order.first(2);
    CHECK(order.text() == "link2,internal");
    order.toggle(0);
    CHECK(order.text() == "link2");
    order.toggle(2);
    CHECK(order.text() == "ready");

    {
        auto m = fresh("link2,internal,link1", true);
        CHECK(prompt(m, 102));
        CHECK(command(m, "RUN", 102));
        CHECK(command(m, "RUN BOOT.EXE", 102));
        CHECK(command(m, "DISKLOAD", 0x600d));
    }
    for (auto [policy, expected] : std::initializer_list<std::pair<std::string, Word>>{
             {"internal,link2", 0x600d}, {"link1,link2", 101}, {"link2,link1", 102},
             {"ready", 0}, {"link4", 0}, {"", 0x600d}}) {
        auto m = fresh(policy, true);
        CHECK(prompt(m, expected));
    }
    {
        auto m = fresh("internal,link4,link3,link1,link2", false, "empty");
        m.installCard(2, Machine::Printer);
        m.installCard(3, Machine::FuryDrive);
        CHECK(m.mountDrive(3, disk, false)); // External F32 is ineligible.
        CHECK(prompt(m, 102));
    }
    {
        auto m = fresh("internal,link1,link2", false);
        auto blank = disk;
        std::fill(blank.begin() + 518, blank.end(), 0);
        CHECK(m.mount(std::move(blank), false));
        CHECK(m.ejectDrive(0));
        CHECK(prompt(m, 102));
    }
    {
        auto m = fresh("", false);
        CHECK(prompt(m, 0));
        CHECK(m.mount(disk, false));
        CHECK(prompt(m, 0));
    }
    for (auto bad : {"badfs", "badexe", "badfat"}) {
        auto m = fresh("link1,internal", true, bad);
        CHECK(prompt(m, 0)); // Never fall through to the good disk after a failure.
        CHECK(command(m, "DISKLOAD", 0x600d));
    }
    {
        auto m = fresh("link2", true);
        m.schedule({Input::Key, 0, 481, 1, 0});
        m.schedule({Input::Key, 100000, 481, 0, 0});
        CHECK(prompt(m, 0));
    }
    {
        // Change generation between the header and first payload read.
        auto m = fresh("link1,internal", true);
        m.run(41500000);
        while (m.ticks < 50000000 && (!m.unlocked || m.cards[0].active)) m.run(1);
        CHECK(m.ticks < 50000000 && m.ejectDrive(0));
        CHECK(m.mountDrive(0, root / "one", false));
        CHECK(prompt(m, 0));
        CHECK(command(m, "DISKLOAD", 0x600d));
    }
    for (int offset : {0, 4, 5, 6, 7, 8, 9, 10, 13, 15}) {
        auto m = fresh("link2,link1", true);
        m.mem[BootOrder::record + offset] = offset == 9 ? 2 : 0xff;
        CHECK(prompt(m, 0x600d));
    }
}
