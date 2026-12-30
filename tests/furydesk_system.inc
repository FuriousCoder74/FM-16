// Exercise the shipped kit, including the system shortcut, with both drives
// populated. Cold starts use new machines so no desktop RAM can carry across.
static int systemChecks(const char *hd) {
    const auto rom = file("furyos.bin");
    const auto calc = file("DeskCalc.f32");
    constexpr int active = 2, front = 48, slot2 = 256 + 128, folder = 0x4400;
    constexpr int host = 0x4f1e, phase = 0x3fe40, modal = 0x5340, theme = modal + 2;
    auto start = [&](Machine &m, const char *order, bool writable = false) {
        m.load(rom);
        m.installCard(1, Machine::FuryDrive);
        m.drives[1].model = 2;
        BootOrder::parse(order).apply(m);
        return m.mount(calc, false) && m.mountDrive(1, hd, writable);
    };
    auto key = [](Machine &m, Word code) {
        press(m, code);
        return waitFor(m, true);
    };
    auto send = [](Machine &m, const std::string &text) {
        for (auto c : text)
            press(m, c);
    };
    {
        Machine m;
        CHECK(start(m, "link2,internal", true) && waitFor(m, true));
        CHECK(state(m, active) == slot2 && state(m, host) == 3);
        auto first = page(m);
        click(m, 610, 8);
        CHECK(waitFor(m, true) && state(m, modal) == 4 && matchesRepaint(m));
        CHECK(key(m, 27) && page(m) == first && matchesRepaint(m));
        CHECK(key(m, 9) && state(m, active) == 256);
        CHECK(key(m, 319) && key(m, 13));
        CHECK(!state(m, modal) && state(m, front) == folder && state(m, active) == slot2);
        CHECK(state(m, folder + 16) >= 5 && matchesRepaint(m));
        CHECK(key(m, 317) && key(m, '2') && key(m, 'S') && key(m, 13));
        CHECK(key(m, 315));
        send(m, "RUN LINK2:/APPS/DESKCALC.EXE\r");
        CHECK(waitFor(m, true) && state(m, 0x4f00) == 4);
        CHECK(key(m, 13) && !state(m, 0x4f00) && !state(m, phase));
        send(m, "RUN LINK2:/APPS/DESKCALC.EXE\r");
        CHECK(waitFor(m, true) && state(m, 0x4f00) == 4);
        send(m, "\t\r");
        CHECK(waitFor(m, true) && state(m, phase) == 2);
        send(m, "255*16=");
        CHECK(waitFor(m, true) && state(m, 0x5380) == 4080);
        CHECK(key(m, 27) && !state(m, phase) && state(m, theme) == 1 && state(m, active) == slot2);
        CHECK(m.disk.image == calc && !m.disk.dirty && m.ejectDrive(1));
    }
    {
        Machine m;
        CHECK(start(m, "link2,internal") && waitFor(m, true));
        CHECK(state(m, theme) == 1 && key(m, 319));
        CHECK(m.ejectDrive(1) && m.mountDrive(1, hd, false));
        m.run(1500000);
        CHECK(waitFor(m, true) && state(m, modal) == 4 && !state(m, modal + 8));
        CHECK(key(m, 13) && state(m, modal) == 4 && state(m, front) == 64);
        CHECK(key(m, 27) && matchesRepaint(m));
    }
    {
        Machine m;
        CHECK(start(m, "internal,link2") && waitFor(m, true));
        CHECK(!state(m, host) && state(m, 0x5386) == 10);
        press(m, 27);
        CHECK(waitFor(m, false));
    }
    for (bool shift : {false, true}) {
        Machine m;
        CHECK(start(m, shift ? "link2,internal" : "ready"));
        if (shift) {
            m.schedule({Input::Key, 0, 481, 1, 0});
            m.schedule({Input::Key, 100000, 481, 0});
        }
        CHECK(waitFor(m, false) && !m.fetchedProgram);
        send(m, "RUN LINK2:/BOOT.EXE\r");
        CHECK(waitFor(m, true) && state(m, host) == 3 && state(m, theme) == 1);
        press(m, 'Q');
        CHECK(waitFor(m, false));
    }
    std::cout << "System kit startup, help, launch, preferences and recovery passed\n";
    return 0;
}
