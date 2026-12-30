// Exercise both adapters and compare the calculator's actual indexed pixels.
static int widgetChecks() {
    constexpr int modal = 0x5340, focus = 0x5360, value = 0x5380, base = 0x5386, error = 0x538a;
    const auto rom = file("furyos.bin");
    std::vector<Byte> embedded;
    for (bool desktop : {true, false}) {
        Machine m;
        m.load(rom);
        CHECK(m.mount(file(desktop ? "FuryDesk.f32" : "DeskCalc.f32"), false));
        CHECK(waitFor(m, true));
        auto key = [&](Word k) {
            press(m, k);
            return waitFor(m, true);
        };
        auto send = [&](const std::string &s) {
            for (unsigned char c : s)
                press(m, c);
            return waitFor(m, true);
        };
        auto tap = [&](int x, int y) {
            click(m, x, y);
            return waitFor(m, true);
        };
        std::vector<Byte> prior;
        if (desktop) {
            CHECK(key(315) && send("WORK"));
            prior = page(m);
            CHECK(tap(574, 10) && state(m, modal) == 3);
        }
        CHECK(state(m, value) == 0 && state(m, base) == 10);
        CHECK(send("255*16\r") && state(m, value) == 4080);
        auto pixels = page(m);
        for (int y = 42; y < 356; ++y) {
            auto start = pixels.begin() + 640 * y + 154;
            if (desktop)
                embedded.insert(embedded.end(), start, start + 332);
            else
                CHECK(std::equal(start, start + 332, embedded.begin() + 332 * (y - 42)));
        }
        // The right and bottom bounds are exclusive. Ignore gaps.
        CHECK(tap(318, 225) && tap(270, 242) && state(m, value) == 4080);
        CHECK(tap(270, 214) && state(m, value) == 7);
        CHECK(tap(317, 241) && state(m, value) == 77);
        CHECK(key(8) && state(m, value) == 7);
        CHECK(send("k9/0=") && state(m, error));
        CHECK(send("17/3=") && state(m, value) == 5 && !state(m, error));
        CHECK(send("k65535+1=") && state(m, value) == 0);
        CHECK(send("k1-2=") && state(m, value) == 65535);
        CHECK(send("k2+3*4=") && state(m, value) == 20);
        CHECK(send("khA5&0F=") && state(m, value) == 5);
        CHECK(send("|F0=") && state(m, value) == 245);
        CHECK(send("^FF=") && state(m, value) == 10);
        CHECK(key('~') && state(m, value) == 65525);
        CHECK(send("kn") && key(9) && state(m, focus));
        CHECK(key(9) && key(13) && state(m, base) == 16 && !state(m, focus));
        CHECK(send("ff") && state(m, value) == 255);
        CHECK(m.cpu[0].pointer(14) == 0x13f000 && !m.disk.dirty);
        if (desktop) {
            CHECK(matchesRepaint(m));
            CHECK(tap(420, 55) && !state(m, modal) && page(m) == prior);
            CHECK(state(m, 48) == 0x1200 && state(m, 0x1200 + 26) == 4);
            CHECK(key(318) && state(m, modal) == 3 && !state(m, value));
            CHECK(key(27) && page(m) == prior);
            // The same button group logic skips the unavailable Save button.
            CHECK(key(317) && key(9));
            auto first = state(m, focus);
            CHECK(first && key(9) && state(m, focus) != first);
            CHECK(key(9) && state(m, focus) == first);
            CHECK(key(13) && !state(m, modal) && page(m) == prior && matchesRepaint(m));
        } else {
            press(m, 27);
            CHECK(waitFor(m, false));
        }
    }
    std::cout << "DeskCalc standalone and embedded controls passed\n";
    return 0;
}
