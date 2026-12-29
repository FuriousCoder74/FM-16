#include "machine.hpp"
#include <iostream>
using namespace fm;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            std::cerr << __LINE__ << " failed " << #x << "\n";                                     \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)
int main() {
    Machine m;
    m.load(file("basic.bin"));
    auto &c = m.cpu[0];
    CHECK(c.pc == ROM && m.cpu[1].stage == Stopped);
    m.run(5);
    CHECK(c.retired == 1 && c.pc == ROM + 1280);
    m.run(1000);
    CHECK(c.r[8] == 0xbeef && c.stage == Stopped);
    CHECK(c.r[3] == 32768 && c.r[6] == 2 && c.r[7] == 4 && c.pointer(14) == TOP);
    CHECK(m.mem[0] == 0);
    Machine both;
    both.load(file("dual.bin"));
    both.run(2000000);
    CHECK(both.cpu[0].r[8] == 8000 && both.cpu[1].stage == Stopped);
    Machine t;
    t.load(file("transfer.bin"));
    t.run(500);
    CHECK(t.pipe[0].size() == 1 && t.active == 15);
    t.run(50000);
    CHECK(!t.active && t.cpu[0].r[8] == 1);
    for (int k = 0; k < 4; k++) {
        CHECK(t.dma[k].left == 0);
        for (int j = 0; j < 8192; j += 2)
            CHECK(read(&t.mem[0x200000 + k * 65536 + j]) == 0xabba);
    }
    Machine g;
    g.load(file("display.bin"));
    g.reg(JOY) = 24;
    g.run(800000);
    CHECK(g.video.frame[190 * 640 + 312] == 0xfbea);
    CHECK(g.video.frame[190 * 640 + 311] == 0x0846);
    g.reg(JOY) = 0;
    g.run(400000);
    CHECK(g.video.frame[190 * 640 + 312] == 0x3ffb);
    Machine boot;
    boot.load(file("furyos.bin"));
    // Match the four visible cells against the bitmap digits in the ROM.
    auto countIs = [&](const char *digits) {
        for (int d = 0; d < 4; ++d)
            for (int y = 0; y < 8; ++y)
                for (int x = 0; x < 8; ++x) {
                    auto font = ROM + 0x3982;
                    auto row = boot.mem[font + (digits[d] - 32) * 8 + y];
                    auto pixel = boot.video.frame[(144 + y) * 640 + 112 + 8*d + x];
                    if (pixel != boot.video.palette[boot.mem[font + 512 + row + x]])
                        return false;
                }
        return true;
    };
    boot.run(800000);
    CHECK(countIs("0016"));
    // POST expands the packed wordmark and draws the six-color underline.
    for (int y = 0; y < 20; ++y)
        for (int x = 0; x < 112; ++x) {
            auto bits = read(&boot.mem[ROM + 0x3c42 + y*14 + (x/16)*2]);
            CHECK(boot.video.frame[(36+y)*640+32+x] ==
                  ((bits & (0x8000 >> (x%16))) ? 0xffff : 0x0865));
        }
    for (int y = 57; y < 60; ++y)
        for (int x = 0; x < 112; ++x)
            CHECK(boot.video.frame[y*640+32+x] == boot.video.palette[66+x*6/112]);
    boot.run(15 * 400000);
    CHECK(countIs("0256"));
    boot.run(16 * 400000);
    CHECK(countIs("0512"));
    boot.run(64 * 400000);
    CHECK(countIs("1536"));
    boot.run(4200000);
    CHECK(countIs("1664") && !boot.unlocked && !(boot.pending(0) & 64));
    CHECK(!boot.reg(D3_SRC) && !boot.reg(D3_DST) && !boot.dma[3].status);
    {
        Machine fast;
        fast.load(file("furyos.bin"));
        CHECK(fast.mount(file("Orbit.f32"), false));
        fast.schedule({Input::Key, 0, 481, 1, 0}); // Shift held only at reset
        fast.schedule({Input::Key, 100000, 481, 0, 0});
        fast.schedule({Input::Key, 500000, 27, 1, 0});
        fast.schedule({Input::Key, 900000, 27, 0, 0});
        for (Addr base : {0u, RAM, 0x2f0000u, 0x310000u})
            write(&fast.mem[base + 0xf800], 0xabcd);
        fast.run(2000000);
        CHECK(fast.cpu[0].blocked && fast.cpu[0].ext == 1024 && !fast.cpu[0].fault);
        CHECK(!fast.unlocked && !fast.disk.busy && !fast.reg(TOKEN));
        for (Addr base : {0u, RAM, 0x2f0000u, 0x310000u})
            CHECK(read(&fast.mem[base + 0xf800]) == 0xabcd);
        CHECK(std::equal(boot.video.frame.begin()+144*640, boot.video.frame.begin()+152*640,
                         fast.video.frame.begin()+144*640));
    }
    CHECK(!boot.cpu[0].fault && boot.cpu[0].blocked && boot.video.frame[20 * 640] != 0);
    {
        Machine console = boot;
        auto help = [&] {
            for (char key : std::string("HELP\r")) {
                console.key(key, true);
                console.key(key, false);
            }
            console.run(3000000);
        };
        // The prompt starts at y=228. Two four-line HELP responses plus prompts advance 12 rows.
        constexpr Addr front = 0x200000;
        auto prompt = [&] { return console.cpu[0].pointer(8) - front; };
        for (int i = 0; i < 2; ++i)
            help();
        CHECK(prompt() == 372 * 640 + 48);
        auto pixels = console.mem.begin() + front;
        std::vector<Byte> before(pixels, pixels + 640 * 400);
        console.mem[front + 640 * 400] = 0xa5;
        help(); // One remaining row, then five scrolls, including the rainbow.
        CHECK(prompt() == 384 * 640 + 48);
        CHECK(std::equal(before.begin() + 60 * 640, before.begin() + 372 * 640, pixels));
        CHECK(std::equal(before.begin() + 372 * 640, before.begin() + 380 * 640,
                         pixels + 384 * 640));
        CHECK(std::all_of(pixels + 392 * 640, pixels + 400 * 640, [](Byte b) { return !b; }));
        CHECK(pixels[400 * 640] == 0xa5);
        help();
        CHECK(prompt() == 384 * 640 + 48 && console.cpu[0].blocked && !console.cpu[0].fault);
        CHECK(std::equal(before.begin() + 132 * 640, before.begin() + 372 * 640, pixels));
        CHECK(!console.active && !console.dma[0].error);
    }
    CHECK(boot.mount(file("Orbit.f32"), false));
    for (char key : std::string("DISKLOAD\r")) {
        boot.key(key, true);
        boot.key(key, false);
    }
    boot.run(800000);
    CHECK(boot.reg(TOKEN) && boot.disk.busy);
    CHECK(boot.video.frame[380 * 640 + 621] == 0xffff);
    CHECK(boot.video.frame[380 * 640 + 601] != 0xffff); // No second disk icon.
    boot.run(3200000);
    CHECK(!boot.reg(TOKEN) && boot.video.frame[380 * 640 + 621] != 0xffff);
    CHECK(!boot.unlocked && boot.cpu[0].pc < 0x40000 && boot.reg(LBA) == 77);
    CHECK(boot.video.frame[199 * 640 + 243] == 0xfbea &&
          boot.video.frame[199 * 640 + 388] == 0xfbea);
    // The ROM leaves a nonzero DMA destination low word. The entire game
    // framebuffer must be cleared, including the area before the first star.
    for (int i = 0; i < 190 * 640; ++i)
        CHECK(boot.mem[0x210000 + i] == 0);
    boot.mouse(200, 250, 0);
    boot.run(400000);
    for (int x = 0; x < 640; ++x)
        CHECK(boot.video.frame[x] == (x % 32 == 3 ? 0x194c : 0x0846));
    CHECK(boot.mem[0x320001] == 7);
    CHECK(boot.video.frame[190 * 640 + 310] == 0x3ffb);
}
