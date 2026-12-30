#include "setup.hpp"
#include <fstream>
#include <iostream>

using namespace fm;

#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            std::cerr << __LINE__ << " failed " << #x << "\n";                                     \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static bool waitFor(Machine &m, bool desktop) {
    auto &c = m.cpu[0];
    for (int i = 0; i < 14000; ++i) {
        m.run(10000);
        if (c.fault || m.cpu[1].fault || m.reg(VIDEO_ERR))
            return false;
        if (c.blocked && c.ext == (desktop ? 1152 : 1024) && m.keys.empty() &&
            (desktop ? c.pc < 0x40000 : c.pc >= ROM)) {
            return !m.unlocked && !m.disk.busy && !m.dma[1].busy() && !m.dma[2].busy() &&
                   !m.reg(FLIP) && !m.reg(TOKEN) && (!desktop || m.reg(GPU) == 2);
        }
    }
    return false;
}

static void press(Machine &m, Word key) {
    m.key(key, true);
    m.key(key, false);
}

static void click(Machine &m, int x, int y) {
    m.mouse(x - m.reg(MX), y - m.reg(MY), 1);
    m.run(1200000);
    m.mouse(0, 0, 0);
}

static std::vector<Byte> page(Machine &m) {
    auto start = m.mem.begin() + 0x200000 + m.video.front;
    return {start, start + 640 * 400};
}

static Word state(Machine &m, int offset) {
    return read(&m.mem[RAM + offset]);
}

// Compare the incremental frame with an independent full backdrop rebuild on
// the opposite page. Force just the first-paint branch, preserving all windows.
static bool matchesRepaint(Machine &m) {
    auto expected = page(m);
    auto before = m.video.front;
    write(&m.mem[RAM + 10], 1);
    write(&m.mem[RAM + 14], 1);
    m.run(500000);
    return waitFor(m, true) && m.video.front != before && page(m) == expected;
}

static bool point(Machine &m, int x, int y, bool held) {
    m.mouse(x - m.reg(MX), y - m.reg(MY), held);
    return waitFor(m, true);
}

static int windowChecks(Machine &m) {
    constexpr int count = 0, capture = 20, front = 48, drives = 64, about = 72;
    auto first = page(m);
    click(m, 195, 8);
    CHECK(waitFor(m, true) && m.video.front == 0 && page(m) != first);
    auto both = page(m);
    CHECK(state(m, count) == 2 && state(m, front) == about);
    CHECK(matchesRepaint(m));
    // Clicking the overlap must not trigger a footer control underneath.
    click(m, 283, 171);
    CHECK(waitFor(m, true) && page(m) == both && state(m, capture) == 0);
    click(m, 50, 100);
    CHECK(waitFor(m, true) && state(m, front) == drives && page(m) != both);
    auto raised = page(m);
    click(m, 387, 51); // depth button on front window
    CHECK(waitFor(m, true) && page(m) == both);
    click(m, 387, 51); // depth button on rear window
    CHECK(waitFor(m, true) && page(m) == raised);
    press(m, 'W');
    CHECK(waitFor(m, true) && page(m) == both);

    // Escape and outside clicks dismiss the menu without closing the window.
    click(m, 264, 10);
    CHECK(waitFor(m, true) && page(m) != both);
    press(m, 27);
    CHECK(waitFor(m, true) && page(m) == both);
    click(m, 264, 10);
    CHECK(waitFor(m, true));
    click(m, 427, 7);
    CHECK(waitFor(m, true) && page(m) == both);
    click(m, 264, 10);
    CHECK(waitFor(m, true));
    click(m, 330, 73);
    CHECK(waitFor(m, true) && page(m) == raised);
    press(m, 'A');
    CHECK(waitFor(m, true) && page(m) == both);

    // The first 3 pixels are not a drag. Check all four outline edges,
    // including their intersections and the old outline on alternating pages.
    CHECK(point(m, 220, 165, true));
    CHECK(point(m, 223, 168, true) && page(m) == both);
    CHECK(point(m, 224, 165, true));
    for (int dx : {12, 28, 42, 64}) {
        auto start = m.ticks;
        CHECK(point(m, 220 + dx, 205, true));
        CHECK(m.ticks - start < 800000);
        auto outline = both;
        for (int y = 0; y < 148; ++y)
            for (int x = 0; x < 354; ++x)
                if (x < 2 || x >= 352 || y < 2 || y >= 146)
                    outline[640 * (196 + y) + 169 + dx + x] ^= 128;
        CHECK(page(m) == outline);
    }
    press(m, 27);
    CHECK(waitFor(m, true) && page(m) == both);
    CHECK(point(m, 639, 399, false) && page(m) == both);
    CHECK(matchesRepaint(m));

    // The screen bounds include the shadow. A release can also supply the
    // final coordinates without an intervening motion event.
    CHECK(point(m, 220, 165, true) && point(m, 639, 399, false));
    CHECK(state(m, about) == 282 && state(m, about + 2) == 248);
    CHECK(matchesRepaint(m));
    CHECK(point(m, 364, 257, true) && point(m, 0, 0, true) && point(m, 0, 0, false));
    CHECK(state(m, about) == 0 && state(m, about + 2) == 21);
    CHECK(matchesRepaint(m));

    auto moved = page(m);
    CHECK(point(m, 343, 158, true) && point(m, 520, 259, true));
    press(m, 27);
    CHECK(waitFor(m, true) && point(m, 520, 259, false) && page(m) == moved);
    CHECK(point(m, 343, 158, true) && point(m, 639, 399, false));
    CHECK(state(m, about + 4) == 636 && state(m, about + 6) == 375);
    CHECK(matchesRepaint(m));
    CHECK(point(m, 626, 386, true) && point(m, 5, 35, false));
    CHECK(state(m, about + 4) == 288 && state(m, about + 6) == 124);
    CHECK(matchesRepaint(m));

    // Drag an exposed title on the back window, then resize that window.
    CHECK(point(m, 331, 52, true) && point(m, 411, 122, true) && point(m, 411, 122, false));
    CHECK(state(m, front) == drives && state(m, drives) == 104 && state(m, drives + 2) == 113);
    CHECK(point(m, 467, 238, true) && point(m, 509, 298, false));
    CHECK(state(m, drives + 4) == 416 && state(m, drives + 6) == 196);
    CHECK(matchesRepaint(m));
    // A key FIFO overflow must drop the capture and any queued actions.
    auto resized = page(m);
    CHECK(point(m, 231, 122, true) && point(m, 331, 174, true));
    for (int i = 0; i < 40; ++i)
        press(m, 'Q');
    CHECK(waitFor(m, true) && point(m, 331, 174, false) && page(m) == resized);
    press(m, 'L');
    CHECK(waitFor(m, true) && page(m) == both);

    // Closing the rear window leaves the front one intact. Closing both
    // restores the wallpaper everywhere outside the shelf.
    click(m, 32, 52);
    CHECK(waitFor(m, true) && state(m, count) == 1 && state(m, front) == about);
    CHECK(matchesRepaint(m));
    click(m, 179, 165);
    CHECK(waitFor(m, true) && state(m, count) == 0);
    auto bare = page(m);
    for (int y = 0; y < 400; ++y)
        CHECK(std::equal(bare.begin() + 640 * y, bare.begin() + 640 * y + 556,
                         m.mem.begin() + 0x280000 + 640 * y));
    click(m, 593, 45);
    CHECK(waitFor(m, true) && page(m) == first);
    CHECK(matchesRepaint(m));
    return 0;
}

static int browserChecks(Machine &m, char **argv) {
    constexpr int front = 48, drives = 64, floppy = 0x4000, link1 = 0x4200, hd = 0x4400;
    constexpr int details = 10, notice = 12, number = 14, count = 16, more = 18, chosen = 20,
                  path = 32;
    auto key = [&](Word k) {
        press(m, k);
        return waitFor(m, true);
    };
    auto tap = [&](int x, int y) {
        click(m, x, y);
        return waitFor(m, true);
    };
    auto name = [&](int view, int index) {
        auto start = &m.mem[RAM + view + 160 + 32 * index];
        return std::string(start, std::find(start, start + 12, 0));
    };
    auto location = [&](int view) {
        return std::string(reinterpret_cast<const char *>(&m.mem[RAM + view + path]));
    };
    m.installCard(0, Machine::FuryDrive);
    m.drives[0].model = 2;
    CHECK(m.mountDrive(0, argv[2], false)); // Empty HD with the same label as LINK2.
    CHECK(m.mount(file(argv[3]), true));
    m.run(800000);
    CHECK(waitFor(m, true));
    CHECK((state(m, 0x142) & 8) && (state(m, 0x182) & 8));
    auto start = m.ticks;
    CHECK(key(13) && state(m, front) == hd);
    std::cout << "Fragmented HD first page in " << m.ticks - start << " ticks\n";
    CHECK(!state(m, hd + notice) && location(hd) == "LINK2:/");
    CHECK(state(m, hd + count) == 8 && state(m, hd + more) == 1);
    CHECK(name(hd, 0) == "BOOT.EXE" && name(hd, 1) == "ILLUSTRATION" &&
          name(hd, 7) == "FILE06.TXT");
    CHECK(state(m, hd + 160 + 18) > 0); // 32-bit length.
    CHECK(matchesRepaint(m));
    auto first = page(m);
    CHECK(key(335) && state(m, hd + chosen) == 1);
    CHECK(key(13) && location(hd) == "LINK2:/ILLUSTRATION");
    CHECK(state(m, hd + count) == 3 && name(hd, 0) == "PALETTE.PAL" && state(m, hd + 172) == 2);
    CHECK(key(13) && state(m, hd + details) == 1);
    CHECK(key(337) && key(13) && location(hd) == "LINK2:/ILLUSTRATION/EMPTY");
    CHECK(!state(m, hd + count) && !state(m, hd + notice));
    CHECK(tap(94, 136) && location(hd) == "LINK2:/ILLUSTRATION");
    CHECK(state(m, hd + chosen) == 1 && key(335) && state(m, hd + chosen) == 2);
    CHECK(key('R') && state(m, hd + chosen) == 2 && matchesRepaint(m));
    for (int i = 0; i < 8; ++i)
        CHECK(key(13) && !state(m, hd + notice));
    auto deep = location(hd);
    CHECK(deep.size() == 123 && name(hd, 0) == "LONG");
    CHECK(key(13) && location(hd) == deep && state(m, hd + 26));
    CHECK(key(8) && location(hd).size() == 110);
    CHECK(key('F') && key('V') && page(m) == first);

    CHECK(tap(182, 313) && state(m, hd + number) == 2 && state(m, hd + count) == 8);
    CHECK(name(hd, 0) == "FILE07.TXT" && name(hd, 7) == "FILE14.TXT");
    CHECK(key(9) && state(m, front) == drives && key(13) && state(m, front) == floppy);
    CHECK(state(m, floppy + count) == 8 && location(floppy) == "DISK:/");
    CHECK(key('N') && name(floppy, 0) == "FILE07.TXT");
    CHECK(key('N') && name(floppy, 2) == "FILE17.TXT" && !state(m, floppy + more));
    CHECK(key('P') && key('P') && !state(m, floppy + notice));
    // Two presses on the same entry open a directory, a slow pair only selects.
    CHECK(tap(193, 140));
    m.run(7600000);
    CHECK(tap(193, 140) && location(floppy) == "DISK:/");
    CHECK(tap(193, 140) && location(floppy) == "DISK:/ILLUSTRATION");
    CHECK(state(m, floppy + count) == 2 && name(floppy, 1) == "EMPTY");
    CHECK(key(8) && location(floppy) == "DISK:/" && state(m, floppy + chosen) == 1);
    CHECK(tap(263, 10) && tap(301, 134) && state(m, front) == hd);
    CHECK(matchesRepaint(m));
    CHECK(tap(263, 10) && tap(301, 134) && state(m, front) == floppy);
    CHECK(key('D'));
    CHECK(tap(593, 115) && tap(593, 115) && state(m, front) == link1);
    CHECK(location(link1) == "LINK1:/" && !state(m, link1 + count) && !state(m, link1 + notice));
    // Reveal LINK2 again. Its cursor was taken by two other views.
    CHECK(key(27) && key(27) && key(27) && state(m, front) == hd);
    CHECK(state(m, hd + number) == 2 && key('N') && state(m, hd + number) == 3);
    CHECK(state(m, hd + count) == 3 && !state(m, hd + more) && name(hd, 0) == "FILE15.TXT");
    CHECK(key('N') && state(m, hd + number) == 3);
    CHECK(key('P') && key('P') && state(m, hd + number) == 1);

    CHECK(m.ejectDrive(0));
    m.run(800000);
    CHECK(waitFor(m, true));
    // Replace the HD between batches, while the ROM has a continuation.
    press(m, 'R');
    bool interrupted = false;
    for (int i = 0; i < 30000; ++i) {
        m.run(1000);
        if (state(m, 138) == hd && state(m, hd + count) == 8 && !m.cards[1].active) {
            CHECK(m.ejectDrive(1) && m.mountDrive(1, argv[2], false));
            interrupted = true;
            break;
        }
    }
    CHECK(interrupted && waitFor(m, true));
    CHECK(state(m, hd + notice) && !state(m, hd + count) && !state(m, hd + more) && !state(m, 138));
    CHECK(key(13) && state(m, hd + notice));
    CHECK(tap(592, 115) && key(13) && state(m, front) == hd);
    CHECK(!state(m, hd + notice) && !state(m, hd + count));
    CHECK(!m.disk.dirty && m.cpu[0].pointer(14) == 0x13f000);
    return 0;
}

static int terminalChecks(Machine &m, char **argv) {
    constexpr int front = 48, one = 0x1200, two = one + 896, three = two + 896, four = three + 896;
    constexpr int count = 16, scroll = 18, pan = 20, caret = 28, path = 32, edit = 160;
    constexpr int paused = 13654, history = 13640, handle = 0x3fd00 + 196;
    auto key = [&](Word k) {
        press(m, k);
        return waitFor(m, true);
    };
    auto send = [&](const std::string &s) {
        for (char c : s)
            press(m, c);
        return waitFor(m, true);
    };
    auto tap = [&](int x, int y) {
        click(m, x, y);
        return waitFor(m, true);
    };
    auto str = [&](int offset, int limit = 260) {
        const auto *s = &m.mem[RAM + offset];
        return std::string(s, std::find(s, s + limit, 0));
    };
    auto arena = [&](int w) { return 65536 + state(m, w + 10); };
    auto output = [&](int w, int back = 0) {
        int i = (state(m, w + 14) + 127 - back) % 128;
        return str(arena(w) + 80 * i, 80);
    };
    // Terminal here inherits the selected 12-character directory.
    CHECK(key(13) && key(335) && tap(390, 135));
    CHECK(state(m, front) == one && str(one + path) == "LINK2:/ILLUSTRATION");
    CHECK(send("DIR\r") && output(one) == "3 entries" &&
          output(one, 1).find("<DIR>") != std::string::npos);
    CHECK(send("TYPE PALETTE.PAL\r") && output(one) == "Welcome" && !state(m, handle));
    CHECK(send("P"));
    auto start = m.ticks;
    CHECK(key('W') && m.ticks - start <= 800000 && key(336) && state(m, one + caret) == 1);
    CHECK(matchesRepaint(m));
    CHECK(m.mount(file(argv[3]), true));
    m.run(800000);
    CHECK(waitFor(m, true));
    CHECK(tap(590, 45) && tap(378, 10) && state(m, front) == two && str(two + path) == "DISK:/");
    CHECK(send("CD ILLUSTRATION\r") && str(two + path) == "DISK:/ILLUSTRATION");
    CHECK(send("QWRT") && state(m, front) == two);
    CHECK(tap(150, 38) && state(m, front) == one && str(one + edit) == "PW" &&
          state(m, one + caret) == 1);
    CHECK(key(338) && str(one + edit) == "TYPE PALETTE.PAL" && key(337) &&
          str(one + edit) == "PW" && state(m, one + caret) == 1);
    CHECK(key(335) && send("D\r") && output(one) == "LINK2:/ILLUSTRATION");
    CHECK(tap(147, 221) && str(two + edit) == "QWRT");
    CHECK(key(27) && send("PD") && key(336) && send("W\r") && output(two) == "DISK:/ILLUSTRATION");
    CHECK(send("CD ..\r") && str(two + path) == "DISK:/");
    CHECK(send("CD /../..\r") && str(two + path) == "DISK:/");
    CHECK(send("CD MISSING\r") && str(two + path) == "DISK:/" &&
          output(two).find("Cannot read") == 0);
    CHECK(send("CD 1234567890123\r") && output(two).find("Invalid path") == 0);
    CHECK(send("TYPE FILE15.TXT\r") && output(two) == "Q.RUN.." && output(two, 1) == "EXIT" &&
          state(m, front) == two);
    CHECK(send("RUN TEST\r") && output(two).find("Use RUN path.EXE") == 0);
    CHECK(send("DEL TEST\r") && output(two).find("Cannot read") == 0);
    CHECK(send("volumes\r") && output(two, 2).find("LINK2:/") == 0 &&
          output(two, 2).find("FURYDESK-012") != std::string::npos);
    CHECK(send("CLS\r") && !state(m, two + count) && matchesRepaint(m));
    // Cross the 16-bit transcript wrap as well as the 128-row ring boundary.
    write(&m.mem[RAM + two + 14], 65532);
    CHECK(send("HELP\r") && output(two).find("Up/Down") == 0);
    CHECK(send("CD LINK2:/./ILLUSTRATION/..\r") && str(two + path) == "LINK2:/");
    CHECK(send("DIR\r") && output(two) == "19 entries" && matchesRepaint(m));
    CHECK(send("TYPE FILE17.TXT\r") && state(m, arena(two) + paused) && !state(m, handle));
    CHECK(output(two).find("Line 008") == 0);
    CHECK(key(32) && output(two).find("Line 017") == 0 && !state(m, handle));
    CHECK(key(314) && state(m, two + scroll) == 9 && matchesRepaint(m));
    CHECK(tap(170, 38) && state(m, front) == one && send("DIR /\r") && output(one) == "19 entries");
    CHECK(state(m, two + scroll) == 9 && state(m, arena(two) + paused));
    CHECK(tap(170, 221) && key(27) && !state(m, arena(two) + paused) && !state(m, handle));
    CHECK(send("TYPE FILE17.TXT\r"));
    for (int i = 0; i < 20 && state(m, arena(two) + paused); ++i)
        CHECK(key(32) && !state(m, handle));
    CHECK(!state(m, arena(two) + paused) && state(m, two + count) == 128 &&
          output(two).find("Line 149") == 0);
    CHECK(output(two, 127).find("Line 022") == 0);
    CHECK(key(314) && state(m, two + scroll) > 0 && key(316) && !state(m, two + scroll));
    CHECK(matchesRepaint(m));
    CHECK(tap(250, 376) && state(m, two + pan) > 0 && tap(293, 376) && !state(m, two + pan));
    CHECK(matchesRepaint(m));
    // Exercise wraparound in the history ring and restore an edited draft.
    for (int i = 0; i < 14; ++i)
        CHECK(send("TEST" + std::to_string(i) + "\r"));
    CHECK(send("DRAFZ") && key(8) && send("T"));
    for (int i = 0; i < 13; ++i)
        CHECK(key(338));
    CHECK(str(two + edit) == "TEST2" && state(m, arena(two) + history) == 12);
    for (int i = 0; i < 12; ++i)
        CHECK(key(337));
    CHECK(str(two + edit) == "DRAFT");
    CHECK(key(27));
    for (int i = 0; i < 10; ++i)
        CHECK(send(std::string(26, 'A')));
    CHECK(key('B') && state(m, two + 26) == 260 && state(m, 190) && matchesRepaint(m));
    CHECK(key(13) && state(m, two + 26) == 260 && key(8) && state(m, two + 26) == 259);
    CHECK(key(27) && !state(m, two + 26));
    // Holding a printable key edits just its own window. Repeats after
    // a mouse focus change must not enter the other command line.
    m.key('Q', true);
    m.run(14500000);
    CHECK(waitFor(m, true) && state(m, two + 26) > 1);
    CHECK(tap(100, 38));
    m.run(2500000);
    m.key('Q', false);
    CHECK(waitFor(m, true) && state(m, front) == one && str(one + edit).empty());
    // Exercise multiple Prism batches with dense overlapping transcripts.
    CHECK(point(m, 440, 198, true) && point(m, 580, 350, false));
    CHECK(state(m, one + 4) >= 500 && state(m, one + 6) > 310);
    CHECK(send("TYPE /FILE16.TXT\r") && output(one) == std::string(80, 'X'));
    CHECK(key(315) && state(m, front) == three && str(three + path) == str(one + path));
    CHECK(send("TYPE /FILE16.TXT\r") && output(three) == std::string(80, 'X'));
    CHECK(key(315) && state(m, front) == four);
    CHECK(send("TYPE /FILE16.TXT\r") && output(four) == std::string(80, 'X') && matchesRepaint(m));
    // A full 80-byte TYPE row must not overwrite the history cursor.
    CHECK(key(27) && key(338) && str(four + edit) == "TYPE /FILE16.TXT" && key(27));
    // Both display pages must scroll independently with dense windows behind.
    // Allow two refresh periods for command output and the first subsequent edit.
    CHECK(send("PWD\r") && send("HELP\r") && send("PWD\r"));
    start = m.ticks;
    CHECK(send("HELP\r") && m.ticks - start <= 800000);
    start = m.ticks;
    CHECK(key('P') && m.ticks - start <= 800000 && matchesRepaint(m));
    CHECK(key(27) && send("CLS\r") && send("PWD\r") && matchesRepaint(m));
    CHECK(key(315) && state(m, front) == four && state(m, 190));
    CHECK(send("EXIT\r") && state(m, front) == three);
    CHECK(key(27));
    CHECK(send("TYPE /FILE17.TXT\r") && state(m, arena(three) + paused));
    CHECK(m.ejectDrive(1));
    m.run(800000);
    CHECK(waitFor(m, true) && str(three + path) == "LINK2:/" && !state(m, arena(three) + paused));
    CHECK(output(three).find("Media changed") == 0 && str(two + edit).empty() && !state(m, handle));
    CHECK(!m.disk.dirty && m.cpu[0].pointer(14) == 0x13f000 && matchesRepaint(m));
    std::cout << "Terminal sessions, editor, history and paging passed\n";
    return 0;
}

// Exercise the real input loop and writes to disposable boot and data disks.
// The Python harness independently checks both filesystems afterwards.
static int fileChecks(Machine &m, const char *hd, const char *saved) {
    constexpr int panel = 0x4f00, confirm = 4, error = 6, front = 48, folder = 0x4000;
    auto send = [&](const std::string &s) {
        for (unsigned char c : s)
            press(m, c);
        return waitFor(m, true);
    };
    auto tap = [&](int x, int y) {
        click(m, x, y);
        return waitFor(m, true);
    };
    auto output = [&]() {
        auto w = state(m, front);
        auto row = (state(m, w + 14) + 127) % 128;
        auto s = &m.mem[RAM + 65536 + state(m, w + 10) + 80 * row];
        return std::string(s, std::find(s, s + 80, 0));
    };
    auto done = [&]() {
        return state(m, panel) == confirm && send("\t\r") && !state(m, panel) &&
               output() == "Done.";
    };
    m.installCard(1, Machine::FuryDrive);
    m.drives[1].model = 2;
    CHECK(m.mountDrive(1, hd, true));
    auto disk = file("FuryDesk.f32");
    CHECK(m.mount(disk, true) && waitFor(m, true) && state(m, 0x4f1a) == 2);
    auto access = [&](int device, bool writable) {
        if (!setWriteAccess(m, device, writable, "FuryDesk.f32")) return false;
        m.run(800000);
        return waitFor(m, true);
    };
    CHECK(access(0, false) && state(m, 0x120) == 1 && !(state(m, 0x102) & 2));
    CHECK(send("T") && send("MD TEST\r") && output().starts_with("Protected") && !m.disk.dirty);
    CHECK(send("MD TE") && access(0, true) && state(m, 0x120) == 3 && (state(m, 0x102) & 2));
    CHECK(state(m, 0x1200 + 26) == 5 && send("ST\r") && state(m, panel) == confirm);
    CHECK(matchesRepaint(m));
    CHECK(send("\r") && output() == "Cancelled." && !m.disk.dirty);
    CHECK(send("MD TEST\r") && done());
    CHECK(send("MD TEST\r") && output().starts_with("Name already"));
    CHECK(send("MD ..\r") && output().starts_with("Use MD"));
    CHECK(send("COPY GUIDE.TXT TEST/\r") && done());
    CHECK(send("REN TEST/GUIDE.TXT FIRST\r") && done());
    CHECK(send("DEL TEST/FIRST\r") && state(m, panel) == confirm && send("\x1b") &&
          output() == "Cancelled.");
    CHECK(send("DEL TEST/FIRST YES\r") && output() == "Done.");
    CHECK(send("DEL TEST YES\r") && output().starts_with("Choose a file"));
    CHECK(send("DEL BOOT.EXE YES\r") && output().starts_with("Protected"));
    CHECK(send("MD LINK2:/TARGET\r") && done());
    CHECK(send("COPY GUIDE.TXT LINK2:/TARGET/\r") && done());
    CHECK(send("COPY GUIDE.TXT LINK2:/TARGET/\r") && output().starts_with("Name already"));
    CHECK(send("REN GUIDE.TXT TEST/NO\r") && output().starts_with("Use 1-12"));
    CHECK(send("EXIT\r") && send("\r") && state(m, front) == folder);
    // Buttons, name entry, keyboard focus and the separate confirmation click.
    CHECK(tap(402, 270) && state(m, panel) == 1);
    CHECK(tap(210, 267) && state(m, panel) == 2);
    CHECK(send("WORK\r") && state(m, panel) == confirm);
    CHECK(tap(410, 267) && !state(m, panel) && state(m, folder + 16) == 4 &&
          state(m, folder + 20) == 3);
    CHECK(send("E") && send("STUDIO\r") && send("\t\r") && !state(m, panel));
    CHECK(state(m, folder + 20) == 3 && matchesRepaint(m));
    press(m, 336);
    press(m, 336);
    CHECK(waitFor(m, true) && state(m, folder + 20) == 1);
    CHECK(send("C") && state(m, 0x4f14));
    press(m, 335);
    press(m, 335);
    CHECK(waitFor(m, true) && send("\r") && !state(m, folder + 16));
    CHECK(send("B") && state(m, panel) == confirm && matchesRepaint(m));
    CHECK(send("\t\r") && !state(m, panel) && state(m, folder + 16) == 1);
    CHECK(send("E") && send("DRAFT.TXT\r") && send("\t\r") && !state(m, panel));
    CHECK(send("X") && state(m, panel) == confirm && send("\t\r") && !state(m, folder + 16));
    CHECK(send("\b") && state(m, folder + 20) == 3);
    // A drop on blank space in the same view is inert. A subfolder opens
    // with an uncommitted preview. Close cancels without publishing it.
    CHECK(point(m, 197, 139, true) && point(m, 197, 220, true) && point(m, 197, 220, false));
    CHECK(!state(m, panel) && state(m, folder + 16) == 4);
    CHECK(point(m, 197, 139, true) && point(m, 300, 140, true) && point(m, 300, 140, false));
    CHECK(state(m, panel) == confirm && !state(m, folder + 16));
    CHECK(tap(47, 71) && !state(m, panel) && state(m, front) == folder);
    CHECK(send("\b") && state(m, folder + 20) == 2);
    // Dropping the guide on the HD opens its root and requests confirmation.
    CHECK(point(m, 197, 139, true) && point(m, 580, 112, true) && point(m, 590, 112, false));
    CHECK(state(m, panel) == confirm && state(m, front) == 0x4400 && matchesRepaint(m));
    CHECK(send("\t\r") && !state(m, panel) && state(m, 0x4410) == 2);
    // Preserve the active folder and selection while refreshing the badge.
    auto screen = page(m);
    auto selected = state(m, 0x4414);
    auto generation = m.drives[1].generation;
    CHECK(access(2, false) && !m.drives[1].dirty && m.drives[1].generation == generation);
    CHECK(state(m, front) == 0x4400 && state(m, 0x4414) == selected && state(m, 0x4410) == 2);
    CHECK(page(m) != screen && matchesRepaint(m));
    CHECK(send("X") && state(m, panel) == error && send("\x1b"));
    CHECK(access(2, true) && page(m) == screen);
    CHECK(send("X") && state(m, panel) == confirm);
    CHECK(access(2, false) && state(m, panel) == error && send("\x1b"));
    CHECK(access(2, true) && send("X") && state(m, panel) == confirm);
    CHECK(m.ejectDrive(1) && m.mountDrive(1, hd, true));
    m.run(800000);
    CHECK(waitFor(m, true) && state(m, panel) == error);
    CHECK(send("\x1b") && !state(m, panel));
    CHECK(m.ejectDrive(1) && m.cpu[0].pointer(14) == 0x13f000);
    std::ofstream out(saved, std::ios::binary);
    out.write(reinterpret_cast<const char *>(m.disk.image.data()), m.disk.image.size());
    CHECK(out);
    return 0;
}

// Swap media at the trap boundary and at the final controller store.
// Check bytes on the replacement, including unpublished FAT and data sectors.
static int guardChecks(const char *full) {
    auto original = file("FuryDesk.f32");
    Machine m;
    m.load(file("furyos.bin"));
    CHECK(m.mount(original, true) && waitFor(m, true));
    constexpr int panel = 0x4f00;
    auto send = [&](const std::string &s) {
        for (unsigned char c : s)
            press(m, c);
        return waitFor(m, true);
    };
    auto output = [&]() {
        auto w = state(m, 48);
        auto row = (state(m, w + 14) + 127) % 128;
        auto s = &m.mem[RAM + 65536 + state(m, w + 10) + 80 * row];
        return std::string(s, std::find(s, s + 80, 0));
    };
    CHECK(send("T"));
    m.installCard(1, Machine::FuryDrive);
    CHECK(m.mountDrive(1, original, true));
    m.run(800000);
    CHECK(waitFor(m, true));
    enum Swap { AtDelete, AtInternalWrite, AtCopy, AtLinkWrite, AtSource, UpperGeneration };
    for (auto scenario :
         {AtDelete, AtInternalWrite, AtCopy, AtLinkWrite, AtSource, UpperGeneration}) {
        bool external = scenario != AtDelete && scenario != AtInternalWrite;
        bool source = scenario == AtSource;
        auto command = source     ? "COPY LINK2:/GUIDE.TXT LOCAL\r"
                       : external ? "COPY GUIDE.TXT LINK2:/OUT\r"
                                  : "DEL GUIDE.TXT\r";
        CHECK(send(command) && state(m, panel) == 4);
        press(m, 9);
        press(m, 13);
        auto &cpu = m.cpu[0];
        bool hit = false;
        for (auto end = m.ticks + 50000000; m.ticks < end; m.run(1)) {
            if (cpu.stage != Execute)
                continue;
            auto op = cpu.ir >> 10;
            if (scenario == AtInternalWrite || scenario == AtLinkWrite) {
                if (op != ST || cpu.pc < ROM)
                    continue;
                auto addr = cpu.pointer(cpu.ir >> 2 & 15) + int16_t(cpu.ext);
                auto value = cpu.r[cpu.ir >> 6 & 15];
                if (external ? addr != L1_CMD || value != 4 : addr != DISK || value != 0xd002)
                    continue;
            } else {
                if (op != INT || cpu.ext != 3 || cpu.r[0] != (external ? 17 : 18))
                    continue;
            }
            hit = true;
            if (scenario == UpperGeneration) {
                // Simulate a replacement after a full low-word wrap.
                m.drives[1].generation += 65536;
            } else if (external) {
                CHECK(m.ejectDrive(1) && m.mountDrive(1, original, true));
            } else {
                CHECK(m.mount(original, true));
            }
            break;
        }
        CHECK(hit && waitFor(m, true) && !state(m, panel));
        CHECK(m.disk.image == original && !m.disk.dirty);
        CHECK(m.drives[1].image == original && !m.drives[1].dirty);
        CHECK(cpu.pointer(14) == 0x13f000);
    }
    // A change to the directory entry on the same medium also cancels.
    CHECK(send("DEL GUIDE.TXT\r") && state(m, panel) == 4);
    constexpr auto stamp = 68 * 512 + 32 + 20;
    m.disk.image[stamp] ^= 1;
    CHECK(send("\t\r") && output().starts_with("Source or disk changed") && !m.disk.dirty);
    m.disk.image[stamp] ^= 1;
    CHECK(m.mount(original, false));
    m.run(800000);
    CHECK(waitFor(m, true) && send("MD READONLY\r") && output().starts_with("Protected"));
    auto damaged = original;
    damaged[0] ^= 1;
    CHECK(m.mount(damaged, true));
    m.run(800000);
    CHECK(waitFor(m, true) && send("MD BROKEN\r") && !state(m, panel) && !m.disk.dirty);
    CHECK(m.disk.image == damaged);
    auto filled = file(full);
    CHECK(m.mount(filled, true));
    m.run(800000);
    CHECK(waitFor(m, true) && send("MD NOSPACE\r") && state(m, panel) == 4);
    CHECK(send("\t\r") && output().starts_with("Write failed"));
    CHECK(m.disk.image == filled && !m.disk.dirty);
    std::cout << "Guarded writes, swaps, protection, corrupt and full media passed\n";
    return 0;
}

#include "furydesk_launch.inc"
#include "furydesk_prefs.inc"
#include "furydesk_sdk.inc"
#include "furydesk_system.inc"

int main(int argc, char **argv) {
    if (argc == 3 && std::string(argv[1]) == "--system")
        return systemChecks(argv[2]);
    if (argc == 2 && std::string(argv[1]) == "--widgets")
        return widgetChecks();
    if (argc == 4 && std::string(argv[1]) == "--prefs")
        return preferenceChecks(argv[2], std::stoul(argv[3]));
    if (argc == 5 && std::string(argv[1]) == "--launch")
        return launchChecks(argv[2], argv[3], std::stoul(argv[4]));
    if (argc == 3 && std::string(argv[1]) == "--guard")
        return guardChecks(argv[2]);
    CHECK(argc == 4);
    if (std::string(argv[1]) == "--files") {
        Machine m;
        m.load(file("furyos.bin"));
        return fileChecks(m, argv[2], argv[3]);
    }
    auto rom = file("furyos.bin");
    auto disk = file("FuryDesk.f32");
    {
        Machine m;
        m.load(rom);
        CHECK(m.mount(disk, false));
        CHECK(waitFor(m, true));
        std::cout << "F32 ready by tick " << m.ticks << "\n";
        CHECK(m.video.mode == 4 && m.video.front == 0x40000 && m.reg(STRIDE) == 640);
        CHECK(m.reg(CURSOR) == 1 && m.cpu[0].pointer(14) == 0x13f000);
        auto first = page(m);
        CHECK(first[44 * 640 + 24] != m.mem[0x280000 + 44 * 640 + 24]);
        // Automatic cursor tracking must work without a repaint.
        m.mouse(294, 208, 0);
        CHECK(m.reg(CX) == 294 && m.reg(CY) == 208);
        m.run(800000);
        CHECK(m.video.front == 0x40000 && page(m) == first);
        CHECK(windowChecks(m) == 0);
        click(m, 427, 7);
        CHECK(waitFor(m, false));
        for (char ch : std::string("RUN\r"))
            press(m, ch);
        CHECK(waitFor(m, true) && page(m) == first);
        press(m, 'Q');
        CHECK(waitFor(m, false));
    }
    {
        Machine m;
        m.load(rom);
        m.installCard(1, Machine::FuryDrive);
        m.drives[1].model = 2;
        CHECK(m.mountDrive(1, argv[1], false));
        BootOrder::parse("link2").apply(m);
        CHECK(waitFor(m, true));
        std::cout << "HD ready by tick " << m.ticks << "\n";
        auto hd = page(m);
        CHECK(hd[99 * 640 + 575] != m.mem[0x280000 + 99 * 640 + 575]);
        CHECK(read(&m.mem[RAM + 4]) == 2);     // visible drives
        CHECK(read(&m.mem[RAM + 2]) == 0x180); // LINK2 selected
        press(m, 9);
        CHECK(waitFor(m, true) && read(&m.mem[RAM + 2]) == 0x100);
        auto empty = page(m);
        CHECK(empty != hd);
        CHECK(m.mount(disk, true));
        m.run(800000);
        CHECK(waitFor(m, true) && page(m) != empty);
        auto writable = page(m);
        CHECK(read(&m.mem[RAM + 0x102]) == 7);
        CHECK(m.mount(disk, false));
        m.run(800000);
        CHECK(waitFor(m, true) && page(m) != writable);
        CHECK(read(&m.mem[RAM + 0x102]) == 5);
        auto corrupt = disk;
        corrupt[0] ^= 1;
        CHECK(m.mount(std::move(corrupt), false));
        m.run(800000);
        CHECK(waitFor(m, true) && read(&m.mem[RAM + 0x100 + 40]) == 3);
        m.eject();
        m.run(800000);
        CHECK(waitFor(m, true) && page(m) == empty);
        press(m, 9);
        CHECK(waitFor(m, true) && page(m) == hd);
        CHECK(m.ejectDrive(1));
        m.run(800000);
        CHECK(waitFor(m, true) && read(&m.mem[RAM + 4]) == 1);
        CHECK(read(&m.mem[RAM + 2]) == 0x100 && !m.disk.dirty);
        // All four external slots populated. Exercise the last icon and wrap.
        for (int i = 0; i < 4; ++i) {
            m.installCard(i, Machine::FuryDrive);
            m.drives[i].model = 1;
            CHECK(m.mountDrive(i, file(argv[3]), false));
        }
        m.run(800000);
        CHECK(waitFor(m, true) && read(&m.mem[RAM + 4]) == 5);
        click(m, 592, 315);
        CHECK(waitFor(m, true) && read(&m.mem[RAM + 2]) == 0x200);
        press(m, 9);
        CHECK(waitFor(m, true) && read(&m.mem[RAM + 2]) == 0x100);
        // Five independently paged views plus both utility windows.
        CHECK(m.mount(file(argv[3]), false));
        m.run(800000);
        CHECK(waitFor(m, true));
        for (int i = 0; i < 5; ++i) {
            press(m, 13);
            CHECK(waitFor(m, true) && state(m, 48) == 0x4000 + i * 512);
            press(m, 'V');
            CHECK(waitFor(m, true) && state(m, 0x4000 + i * 512 + 16) == 8);
            if (i != 4) {
                press(m, 9);
                CHECK(waitFor(m, true));
            }
        }
        CHECK(point(m, 520, 358, true) && point(m, 230, 254, false));
        CHECK(state(m, 0x4804) == 360 && state(m, 0x4806) == 202);
        CHECK(matchesRepaint(m));
        press(m, 'A');
        CHECK(waitFor(m, true) && state(m, 0) == 7);
        click(m, 260, 7);
        CHECK(waitFor(m, true));
        click(m, 280, 191);
        CHECK(waitFor(m, true) && state(m, 48) == 0x4000);
        CHECK(matchesRepaint(m));
        press(m, 'T');
        CHECK(waitFor(m, true) && state(m, 0) == 8 && matchesRepaint(m));
        // Cover whole windows (including their shadows), then reveal them again.
        CHECK(point(m, 100, 40, true) && point(m, 76, 28, false));
        CHECK(point(m, 420, 190, true) && point(m, 639, 399, false));
        CHECK(state(m, 0x1204) > 600 && state(m, 0x1206) > 350 && matchesRepaint(m));
        press(m, 315);
        CHECK(waitFor(m, true) && state(m, 0) == 8 && state(m, 190));
        for (char c : std::string("EXIT\r"))
            press(m, c);
        CHECK(waitFor(m, true) && state(m, 0) == 7 && state(m, 48) == 0x4000);
        CHECK(matchesRepaint(m));
        m.eject();
        m.run(800000);
        CHECK(waitFor(m, true) && !state(m, 0x4010) && state(m, 0x400c));
        CHECK(matchesRepaint(m));
        press(m, 'Q');
        CHECK(waitFor(m, false));
    }
    {
        Machine m;
        m.load(rom);
        m.installCard(1, Machine::FuryDrive);
        m.drives[1].model = 2;
        CHECK(m.mountDrive(1, argv[1], false));
        BootOrder::parse("link2").apply(m);
        CHECK(waitFor(m, true));
        CHECK(browserChecks(m, argv) == 0);
    }
    {
        Machine m;
        m.load(rom);
        m.installCard(1, Machine::FuryDrive);
        m.drives[1].model = 2;
        CHECK(m.mountDrive(1, argv[1], false));
        BootOrder::parse("link2").apply(m);
        CHECK(waitFor(m, true));
        CHECK(terminalChecks(m, argv) == 0);
    }
    {
        Machine m;
        m.load(rom);
        CHECK(m.mount(disk, false));
        m.schedule({Input::Key, 0, 481, 1, 0});
        m.schedule({Input::Key, 100000, 481, 0});
        CHECK(waitFor(m, false) && !m.fetchedProgram);
    }
}
