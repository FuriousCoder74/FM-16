// The desktop owns just DESK.CFG. Test through the menu, real ROM and both
// filesystems, including a hot swap after BOOT:/ has resolved during CREATE.
static int preferenceChecks(const char *hd, Addr mountGen) {
    constexpr int panel = 0x5340, theme = panel + 2, status = panel + 6;
    const auto rom = file("furyos.bin");
    const auto original = file("FuryDesk.f32");
    auto key = [](Machine &m, Word k) {
        press(m, k);
        return waitFor(m, true);
    };
    auto message = [](Machine &m) {
        return std::string_view(reinterpret_cast<const char *>(&m.mem[RAM + state(m, status)]), 48);
    };
    {
        Machine m;
        m.load(rom);
        CHECK(m.mount(original, false) && waitFor(m, true));
        auto first = page(m);
        click(m, 522, 8);
        CHECK(waitFor(m, true) && state(m, panel) == 1);
        click(m, 432, 160);
        CHECK(waitFor(m, true) && state(m, theme) == 2 && matchesRepaint(m));
        CHECK(key(m, 27) && state(m, theme) == 0 && first == page(m) && matchesRepaint(m));
        CHECK(key(m, 317) && key(m, '2') && key(m, 's') && message(m).starts_with("Read-only"));
        CHECK(key(m, 13) && !state(m, panel) && state(m, theme) == 1);
        CHECK(m.disk.image == original && !m.disk.dirty);
    }
    std::vector<Byte> saved;
    {
        Machine m;
        m.load(rom);
        CHECK(m.mount(original, true) && waitFor(m, true));
        CHECK(point(m, 100, 52, true) && point(m, 154, 70, true) && point(m, 154, 70, false));
        CHECK(state(m, 64) == 78 && state(m, 66) == 61);
        CHECK(point(m, 440, 185, true) && point(m, 480, 205, true) && point(m, 480, 205, false));
        CHECK(state(m, 68) == 414 && state(m, 70) == 156);
        CHECK(key(m, 13) && state(m, 0x4000 + 16) == 2);
        CHECK(key(m, 315) && key(m, 'X') && key(m, 317) && key(m, '2'));
        click(m, 464, 266);
        CHECK(waitFor(m, true) && message(m).starts_with("Theme and layout saved"));
        CHECK(key(m, '3') && key(m, 'S') && message(m).starts_with("Theme and layout saved"));
        CHECK(key(m, 27) && state(m, theme) == 2 && !state(m, 0x3fd00 + 196));
        CHECK(state(m, 0x4000 + 16) == 3 && matchesRepaint(m));
        saved = m.disk.image;
    }
    constexpr int root = 68 * 512;
    auto cluster = read(&saved[root + 64 + 14]);
    CHECK(cluster > 2 && cluster < 16384);
    auto offset = root + (cluster - 2) * 2048;
    CHECK(offset + 2048 <= static_cast<int>(saved.size()));
    CHECK(read(&saved[offset + 4]) == 1 && read(&saved[offset + 1028]) == 2);
    // A newer, checksummed record with impossible geometry is still invalid.
    // The sequence comparison must also survive the transition 65535 -> 0.
    {
        auto edited = saved;
        auto seal = [](Byte *p) {
            Word checksum = 0;
            for (int i = 0; i < 1022; i += 2)
                checksum = ((checksum << 1) | (checksum >> 15)) + read(p + i);
            write(p + 1022, checksum);
        };
        auto a = &edited[offset], b = a + 1024;
        write(a + 4, 65535);
        seal(a);
        write(b + 4, 0);
        for (int expected : {2, 1}) {
            seal(b);
            Machine m;
            m.load(rom);
            CHECK(m.mount(edited, false) && waitFor(m, true));
            CHECK(state(m, theme) == expected);
            write(b + 12, 65535);
        }
    }
    for (int expected : {2, 1, 0}) {
        Machine m;
        m.load(rom);
        CHECK(m.mount(saved, true) && waitFor(m, true));
        CHECK(state(m, theme) == expected && state(m, 0) == 1 && state(m, 48) == 64);
        CHECK(state(m, 64) == (expected ? 78 : 24) && state(m, 68) == (expected ? 414 : 374));
        CHECK(key(m, 315) && state(m, 0x1200 + 26) == 0);
        if (!expected) {
            CHECK(key(m, 317) && key(m, 'S') && message(m).starts_with("Unrecognized"));
            CHECK(m.disk.image == saved && !m.disk.dirty);
        } else {
            saved[offset + (expected - 1) * 1024 + 12] ^= 1;
        }
    }
    {
        Machine m;
        m.load(rom);
        CHECK(m.mount(original, true) && waitFor(m, true));
        CHECK(key(m, 317) && key(m, '2'));
        press(m, 's');
        auto &cpu = m.cpu[0];
        auto end = m.ticks + 10000000;
        while (m.ticks < end &&
               !(cpu.stage == Execute && cpu.pc == mountGen && state(m, 0x3fd00 + 202) == 10))
            m.run(1);
        CHECK(m.ticks < end);
        m.eject();
        CHECK(m.mount(original, true) && waitFor(m, true));
        CHECK(m.disk.image == original && !m.disk.dirty && !state(m, panel + 8));
        m.eject();
        CHECK(key(m, 's') && message(m).starts_with("System disk unavailable"));
        CHECK(key(m, 13) && state(m, theme) == 1);
    }
    for (bool writable : {true, false}) {
        Machine m;
        m.load(rom);
        m.installCard(1, Machine::FuryDrive);
        m.drives[1].model = 2;
        CHECK(m.mountDrive(1, hd, writable));
        BootOrder::parse("link2").apply(m);
        CHECK(waitFor(m, true) && state(m, theme) == (writable ? 0 : 2));
        if (writable) {
            CHECK(key(m, 317) && key(m, '3'));
            press(m, 's');
            press(m, 13); // Dismiss while the first allocation is still pending.
            press(m, 'Q'); // Never dispatch queued keys to the desktop.
            CHECK(waitFor(m, true) && !state(m, panel) && state(m, theme) == 2);
        }
        CHECK(m.ejectDrive(1));
    }
    std::cout << "Desktop preferences verified on F32 and HD\n";
    return 0;
}
