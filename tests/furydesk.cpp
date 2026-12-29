#include "setup.hpp"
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

int main(int argc, char **argv) {
    CHECK(argc == 4);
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
        CHECK(m.mount(disk, false));
        m.schedule({Input::Key, 0, 481, 1, 0});
        m.schedule({Input::Key, 100000, 481, 0});
        CHECK(waitFor(m, false) && !m.fetchedProgram);
    }
}
