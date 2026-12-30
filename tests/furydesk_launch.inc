// The instrumented tests stop at public trap boundaries or the loader's
// last commit. The child reports its BOOT:/ marker in unused high DRAM.
static int launchChecks(std::filesystem::path root, const char *hd, Addr commit) {
    constexpr int host = 0x4f1e, panel = 0x4f00, phase = 0x3fe40, marker = 0x3c000;
    auto rom = file("furyos.bin");
    auto floppy = file((root / "child.f32").string());
    auto keys = [](Machine &m, const std::string &s) {
        for (unsigned char ch : s)
            press(m, ch);
    };
    auto send = [&](Machine &m, const std::string &s) {
        keys(m, s);
        return waitFor(m, true);
    };
    auto child = [&](Machine &m, Word expected) {
        for (int i = 0; i < 7000; i++) {
            m.run(10000);
            auto &cpu = m.cpu[0];
            if (cpu.fault || cpu.stage == Stopped)
                return false;
            if (cpu.blocked && cpu.ext == 1024 && cpu.pc < ROM)
                return state(m, phase) == 2 && state(m, marker) == expected && !m.unlocked;
        }
        return false;
    };
    auto desktop = [&](Machine &m) {
        return waitFor(m, true) && !state(m, phase) && !state(m, panel) && state(m, 48) == 64 &&
               !state(m, 0x3fd00 + 196) && m.cpu[0].pointer(14) == 0x13f000;
    };
    auto advance = [](Machine &m, auto predicate) {
        for (auto end = m.ticks + 60000000; m.ticks < end; m.run(1)) {
            auto &c = m.cpu[0];
            if (c.fault || c.stage == Stopped)
                return false;
            if (c.stage == Execute && predicate(c))
                return true;
        }
        return false;
    };
    // Exercise the unsupported-service fallback, including deliberate Quit and manual RUN.
    {
        Machine m;
        m.load(file((root / "legacy.bin").string()));
        CHECK(m.mount(floppy, false) && desktop(m) && !state(m, host));
        press(m, 319);
        CHECK(waitFor(m, true) && send(m, "\r") && state(m, 0x5340) == 4);
        CHECK(send(m, "\x1b") && !state(m, 0x5340));
        press(m, 317);
        CHECK(waitFor(m, true) && send(m, "2S") && !m.disk.dirty);
        CHECK(send(m, "\r") && state(m, 0x5342) == 1);
        CHECK(send(m, "T") && send(m, "RUN CHILD.EXE\r") && state(m, panel) == 4);
        CHECK(send(m, "\r") && !state(m, panel));
        CHECK(send(m, "RUN CHILD.EXE\r"));
        keys(m, "\t\r");
        CHECK(waitFor(m, false) && !state(m, marker));
        keys(m, "RUN DISK:/CHILD.EXE\r");
        m.run(20000000);
        CHECK(state(m, marker) == 6 && m.cpu[0].pc < ROM);
        press(m, 13);
        CHECK(waitFor(m, false));
    }
    Machine base;
    base.load(rom);
    CHECK(base.mount(floppy, false) && desktop(base) && state(base, host) == 1);
    CHECK(send(base, "\r"));
    click(base, 193, 140);
    CHECK(waitFor(base, true));
    click(base, 193, 140);
    CHECK(waitFor(base, true) && state(base, panel) == 4 && matchesRepaint(base));
    CHECK(send(base, "\x1b") && !state(base, panel));
    CHECK(send(base, "\r") && state(base, panel) == 4);
    keys(base, "\t\r");
    CHECK(
        advance(base, [](const CPU &c) { return c.ir >> 10 == INT && c.ext == 5 && c.r[1] == 1; }));
    auto req = base.cpu[0].pointer(2);
    CHECK(req == RAM + 0x400);
    enum Guard {
        Odd,
        Wrap,
        HighBank,
        Version,
        Unterminated,
        Alias,
        Handle,
        Pending,
        Generation,
        UnknownSelector,
        BadSignature,
        WrongDevice,
        EmptyName,
        EndGuards
    };
    for (int scenario = Odd; scenario < EndGuards; scenario++) {
        Machine m = base;
        auto &c = m.cpu[0];
        switch (scenario) {
        case Odd:
            c.r[2]++;
            break;
        case Wrap:
            c.r[2] = 0xff62;
            break;
        case HighBank:
            c.r[3] = 17;
            break;
        case Version:
            m.mem[req]++;
            break;
        case Unterminated:
            std::fill_n(&m.mem[req + 32], 128, 'X');
            break;
        case Alias:
            m.mem[req + 32] = 'X';
            break;
        case Handle:
            m.mem[RAM + 0x3fd00 + 196] = 1;
            break;
        case Pending:
            m.mem[RAM + 0x3fd00 + 210] = 1;
            break;
        case Generation:
            m.mem[req + 4]++;
            break;
        case UnknownSelector:
            c.r[1] = 2;
            break;
        case BadSignature:
            c.r[0] = 0;
            break;
        case WrongDevice:
            m.mem[req + 2] = 2;
            break;
        case EmptyName:
            m.mem[req + 38] = 0;
            break;
        }
        CHECK(waitFor(m, true) && state(m, panel) == 6 && !state(m, phase) && !state(m, marker));
    }
    // A directory replacement after the last UI stat, or an invalid
    // executable, must end at READY without arming any return.
    for (int scenario = 0; scenario < 3; scenario++) {
        Machine m = base;
        auto dir = 68 * 512 + 32;
        auto head = read(&m.disk.image[dir + 14]);
        if (scenario == 0)
            m.disk.image[dir + 20]++;
        if (scenario == 1)
            m.disk.image[(68 + (head - 2) * 4) * 512] ^= 1;
        if (scenario == 2) {
            CHECK(advance(m, [](const CPU &c) { return c.pc >= ROM; }));
            m.run(40000);
            CHECK(m.mount(floppy, false));
        }
        CHECK(waitFor(m, false) && !state(m, phase) && !state(m, marker));
    }
    {
        Machine m = base;
        std::fill_n(&m.mem[RAM + 0x3fe98], 104, 0xad);
        CHECK(child(m, 6));
        for (auto offset : {68 * 512 + 20, 72 * 512}) {
            // Replace the home record or damage the reload header on the same insertion.
            Machine replaced = m;
            replaced.disk.image[offset] ^= 1;
            press(replaced, 13);
            CHECK(waitFor(replaced, false) && !state(replaced, phase));
            CHECK(std::all_of(&replaced.mem[RAM + 0x3fe98], &replaced.mem[RAM + 0x3ff00],
                              [](Byte b) { return b == 0xad; }));
        }
        press(m, 13);
        CHECK(desktop(m) && state(m, host) == 1 && state(m, marker) == 6);
        CHECK(std::all_of(&m.mem[RAM + 0x3fe98], &m.mem[RAM + 0x3ff00],
                          [](Byte b) { return b == 0xad; }));
        press(m, 'Q');
        CHECK(waitFor(m, false));
        keys(m, "RUN\r");
        CHECK(desktop(m) && state(m, host) == 1);
    }
    std::cout << "Stock fallback, folder launch, v1 child, trap guards and repeat passed\n";
    Machine system;
    system.load(rom);
    system.installCard(1, Machine::FuryDrive);
    system.drives[1].model = 2;
    CHECK(system.mountDrive(1, hd, false));
    BootOrder::parse("link2").apply(system);
    CHECK(desktop(system) && state(system, host) == 3);
    {
        Machine m = system;
        CHECK(send(m, "T") && send(m, "RUN BOOT.EXE\r") && !state(m, panel));
        CHECK(send(m, "RUN APPS/CHILD.EXE\r") && state(m, panel) == 4);
        keys(m, "\t\r");
        CHECK(advance(m,
                      [](const CPU &c) { return c.ir >> 10 == INT && c.ext == 5 && c.r[1] == 1; }));
        {
            Machine stale = m;
            stale.drives[1].generation += 65536;
            CHECK(waitFor(stale, true) && !state(stale, phase) && !state(stale, marker));
        }
        CHECK(child(m, 9));
        press(m, 13);
        CHECK(desktop(m) && state(m, host) == 3);
    }
    {
        Machine m = system;
        CHECK(m.mount(floppy, false));
        m.run(800000);
        CHECK(send(m, "T") && send(m, "RUN DISK:/CHILD.EXE\r") && state(m, panel) == 4);
        keys(m, "\t\r");
        CHECK(advance(m, [&](const CPU &) { return m.disk.busy && state(m, phase) == 1; }));
        CHECK(state(m, phase) == 1);
        // Reset during transfer cannot resume the previous child.
        Machine reset;
        reset.load(rom);
        std::copy_n(&m.mem[RAM + phase], 88, &reset.mem[RAM + phase]);
        CHECK(waitFor(reset, false) && !state(reset, phase));
        CHECK(advance(m, [&](const CPU &c) { return c.pc == commit; }));
        CHECK(state(m, phase) == 1);
        CHECK(child(m, 6));
        for (int scenario = 0; scenario < 3; scenario++) {
            Machine changed = m;
            if (scenario == 0)
                CHECK(changed.ejectDrive(1));
            if (scenario == 1)
                changed.drives[1].generation += 65536;
            if (scenario == 2)
                CHECK(changed.ejectDrive(1) && changed.mountDrive(1, hd, false));
            press(changed, 13);
            CHECK(waitFor(changed, false) && !state(changed, phase));
        }
        press(m, 13);
        CHECK(desktop(m) && state(m, host) == 3);
    }
    std::cout << "Nested HD path, v2 child, reset and changed return drives passed\n";
    for (auto name : {"PrismPaint.f32", "CloverTracker.f32", "Orbit.f32", "DeskCalc.f32"}) {
        Machine m = system;
        CHECK(m.mount(file(name), false));
        m.run(800000);
        CHECK(send(m, "T") && send(m, "RUN DISK:/BOOT.EXE\r") && state(m, panel) == 4);
        keys(m, "\t\r");
        m.run(58000000);
        CHECK(!m.cpu[0].fault && m.cpu[0].pc < ROM && state(m, phase) == 2 && !m.unlocked);
        if (name == std::string("DeskCalc.f32")) {
            CHECK(send(m, "15*17\r") && state(m, 0x5380) == 255);
            press(m, 27);
            CHECK(desktop(m) && state(m, host) == 3);
        } else if (name == std::string("Orbit.f32")) {
            CHECK(m.reg(SPRITE_COUNT) == 2 && m.reg(TILE_COUNT) == 1);
        } else {
            bool paint = name == std::string("PrismPaint.f32");
            if (paint)
                CHECK(m.reg(SPRITE_COUNT) == 4 && m.video.frame[26 * 640 + 514] == 0x230e);
            else {
                CHECK(m.reg(TIMER_CTL0) == 3);
                Machine legacy = m;
                press(legacy, 326);
                CHECK(desktop(legacy) && state(legacy, host) == 3);
            }
            press(m, paint ? 27 : 325);
            CHECK(desktop(m) && state(m, host) == 3);
        }
        std::cout << name << " launch passed\n";
    }
    return 0;
}
