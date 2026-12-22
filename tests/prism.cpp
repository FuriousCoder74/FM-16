#include "machine.hpp"
#include <iostream>
using namespace fm;
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << " failed " #x "\n"; return 1; } } while (0)

int main() {
    Machine guest;
    guest.load(file("furyos.bin"));
    CHECK(guest.mount(file("Prism.f32"), false));
    guest.run(54000000);
    CHECK(!guest.cpu[0].fault && guest.cpu[0].stage == Stopped);
    CHECK(guest.reg(GPU) == 2 && !guest.reg(VIDEO_ERR));
    CHECK(guest.video.front == 0x50000 && !guest.reg(FLIP));
    Byte expected[] = {1,1,0,3,0};
    CHECK(std::equal(std::begin(expected), std::end(expected), &guest.mem[0x260000]));
    const auto &frame = guest.video.frame;
    CHECK(frame[0] == 0x1008 && frame[16*640] == 0x1829);
    CHECK(frame[86*640 + 136] == 0xffff && frame[150*640 + 490] == 0xffff);
    CHECK(frame[120*640 + 300] == 0x47ff && frame[120*640 + 340] == 0xf9bf);
    CHECK(frame[200*640 + 320] == 0x51bf);
    CHECK(frame[380*640 + 320] == 0x6938 && frame[380*640 + 300] == 0x1008);

    Machine m;
    m.cpu[0].stage = Stopped;
    auto &d = m.video;
    auto v = m.mem.data() + 0x200000;
    auto put = [&](Addr p, Word value) {
        if (!m.access(0, p, true, value))
            throw std::runtime_error("unexpected MMIO fault");
    };
    auto words = [&](Addr offset, std::initializer_list<Word> values) {
        for (Word value : values) {
            write(v + offset, value);
            offset += 2;
        }
    };
    auto submit = [&](std::initializer_list<Word> list) {
        words(0x80000, list);
        put(LIST_H, 8);
        put(WORDS, list.size());
        put(SUBMIT, 1);
        put(WORDS, 0);
    };
    // Padded framebuffer ending exactly at the last VRAM byte.
    for (int mode = 0; mode < 6; ++mode) {
        int scale = mode < 3 ? 2 : 1;
        int width = 640 / scale * (4 << (mode % 3)) / 8;
        int pitch = width + 4;
        Addr start = 1048576 - (400 / scale - 1) * pitch - width;
        put(MODE, mode);
        put(FRONT, start);
        put(FRONT_H, start >> 16);
        put(STRIDE, pitch);
        put(SCAN, 1);
        d.palette[10] = d.palette[0xab] = 0xabcd;
        d.palette[11] = 0x1234;
        v[start] = 0xab;
        v[start+1] = 0xcd;
        v[1048574] = 0xbe;
        v[1048575] = 0xef;
        d.palette[15] = d.palette[0xef] = 0x2222;
        m.cpu[0].edges = 0;
        m.run(1);
        CHECK(d.budget == unsigned(width/4-1));
        CHECK(d.frame[0] == (mode%3 == 2 ? 0xcdab : 0xabcd));
        CHECK(d.frame[scale-1] == d.frame[0]);
        if (!(mode%3))
            CHECK(d.frame[scale] == 0x1234);
        m.run(1000);
        CHECK(m.reg(LINE) == 1 && (m.pending(0) & 4096));
        m.run(398999);
        CHECK(!m.reg(VIDEO_ERR) && (m.pending(0) & 128));
        CHECK(d.frame.back() == (mode%3 == 2 ? 0xefbe : 0x2222));
    }
    Word previous = d.frame[0];
    put(STRIDE, 2);
    m.run(400000);
    CHECK(d.frame[0] == previous && m.reg(VIDEO_ERR) == 1);
    put(STRIDE, 0);
    put(FRONT, 0);
    put(FRONT_H, 0);
    put(MODE, 4);
    put(RASTER, 512);
    put(RASTER_SLOTS, 2);
    words(512,{0x10a,123,0x20f,65532});
    m.run(400000);
    CHECK(m.reg(VIDEO_ERR) == 9 && d.palette[10] == 0xabcd);
    put(RASTER_SLOTS, 0);
    put(VIDEO_ERR, 0);

    // Two equal-priority maps, then overlapping banked sprites. Flips, signed
    // wrap, per-map stride, a nonzero key and transparent fallthrough.
    put(TILES, 512);
    put(TILE_COUNT, 2);
    put(TILE1_STRIDE, 8);
    put(TILE1_KEY, 2);
    words(512,{1,0,0,640,0,800,0,0x101,
               0x1003,65535,65535,644,0,864,0,0x201});
    words(640,{0,0,0,0,0,0,0,0x36});
    v[800] = v[801] = 1;
    v[864] = 0x23;
    v[867] = 0x34;
    for (int i = 0; i < 256; ++i)
        d.palette[i] = i;
    m.run(400000);
    CHECK(!m.reg(VIDEO_ERR) && d.frame[0] == 1 && d.frame[1] == 0x34);
    put(SPRITES, 1024);
    put(SPRITE_COUNT, 2);
    words(1024,{0x1001,0,0,1100,0,0x400,0,0,
                0x1083,0,0,1140,0,0x500,1200,0});
    words(1200,{0x8000,0,0,0,0,0,0,0,0,1,0,0});
    v[1100] = 0x67;
    v[1143] = 0x08;
    m.run(400000);
    CHECK(d.frame[0] == 0x58 && d.frame[1] == 0x47 && !m.reg(VIDEO_ERR));
    words(1024+16+12,{65532,15});
    m.run(400000);
    CHECK(m.reg(VIDEO_ERR) == 4 && d.frame[0] == 0x46);
    put(TILE_COUNT, 0);
    put(SPRITE_COUNT, 64);
    put(VIDEO_ERR, 0);
    for (int i = 0; i < 64; ++i)
        words(1024+16*i,{0x2019,0,0,2048,0,0,0,0});
    m.run(1);
    CHECK(m.reg(VIDEO_ERR) == 4 && d.budget == 999);
    m.run(399999);
    put(SPRITE_COUNT, 0);
    put(VIDEO_ERR, 0);

    // Automatic, manual and hidden cursor with both cores halted.
    put(CUR_PAL, 15);
    put(CUR_COLOR, 0x1234);
    put(CUR_INDEX, 4);
    put(CUR_DATA, 0x0f00);
    put(HOT, 0x11);
    put(CURSOR, 1);
    m.mouse(700,500,0);
    m.run(400000);
    CHECK(d.frame.back() == 0x1234);
    put(CURSOR, 2);
    put(CX, 0);
    put(CY, 0);
    put(ICON_X, 65535);
    put(ICON_Y, 65535);
    put(ICON_COLOR, 0xabcd);
    put(TOKEN, 1);
    m.mouse(-10,-10,0);
    m.run(400000);
    CHECK(d.frame[0] == 0x1234 && d.frame[1] == 0xabcd);
    put(CURSOR, 0);
    m.run(400000);
    CHECK(d.frame[0] == 0xabcd);
    put(TOKEN, 0);

    for (int op = 4; op <= 7; ++op) {
        words(0,{0xf0f0,0x000f});
        submit({Word(op),10,0,0,2,1,2,2,0,2,0,2});
        m.run(500);
        Word result[] = {0,0xf0ff,0xf0ff,0xf00f};
        CHECK(m.reg(GPU) == 2 && read(v) == result[op-4]);
    }
    words(64,{0x0201,0x0403});
    submit({9,25,0,0,4,1,4,64,0,4,4,1,0,1,0,0,0,65535,0,0,0,1,0,0,1,0,2});
    m.run(500);
    CHECK(m.reg(GPU) == 2 && read(v) == 0x0104 && read(v+2) == 0x0302);
    submit({8,13,0,0,4,1,4,64,0,4,65535,15,4,0,2});
    m.run(500);
    CHECK(m.reg(GPU) == 4 && read(v) == 0x0104);
    submit({1,65535});
    m.run(500);
    CHECK(m.reg(GPU) == 4);
    for (int kind = 0; kind < 4; ++kind) {
        auto lut = [=](int s, int t) -> Byte {
            if (kind == 0) return t;
            if (kind == 1) return s;
            if (kind == 2) return std::min(255,s+t);
            return s*t + (s^t);
        };
        for (int i = 0; i < 65536; ++i) {
            v[i] = i >> 8;
            v[65536+i] = i;
            m.mem[0x320000+i] = lut(i>>8,i&255);
        }
        submit({3,10,0,1,256,256,256,0,0,256,0,2});
        m.run(500);
        CHECK(m.reserved[4] && d.pos > 0 && d.pos < 167);
        put(LUT_DATA, 77);
        CHECK(m.reg(VIDEO_ERR) == 2 && !m.reg(LUT_INDEX));
        put(VIDEO_ERR, 0);
        put(D0_SRC_H, 16);
        put(D0_DST_H, 50);
        put(D0_LEN, 1);
        m.mem[RAM] = 77;
        put(D0_CTRL, 1);
        m.run(10000);
        CHECK(m.dma[0].busy() && m.mem[0x320000] == 0);
        m.run(390000);
        CHECK(!m.dma[0].busy() && m.mem[0x320000] == 77 && m.reg(GPU) == 2);
        for (int i = 0; i < 65536; ++i)
            CHECK(v[65536+i] == lut(i>>8,i&255));
    }

    // Queue DMA before the source latch. Even the normally free fourth
    // slot must stay reserved through the destination read and writeback.
    v[0] = 7;
    v[64] = 5;
    m.mem[0x320507] = 42;
    submit({3,10,0,0,1,1,1,64,0,1,0,2});
    for (int i = 0; i < 1000 && d.fetched != 10; ++i)
        m.run(1);
    CHECK(d.fetched == 10 && m.ticks % 4 == 1);
    put(D0_DST_H,32);
    put(D0_CTRL,1);
    m.run(1);
    CHECK(d.phase == 1);
    m.run(1);
    CHECK(d.phase == 2 && v[0] == 7 && !m.dma[0].fifo.empty());
    m.run(1);
    CHECK(v[0] == 42 && m.dma[0].busy());
    m.run(10);
    CHECK(v[0] == 77 && !m.dma[0].busy() && m.reg(GPU) == 2);

    // An abort must release the icon even if a scanout fault persists.
    put(STRIDE,1);
    put(ICON_X,0);
    put(ICON_Y,0);
    m.run(400000 - m.ticks%400000 - 10);
    put(D0_LEN,0xffff);
    put(D0_CTRL,0x1001);
    m.run(400000 - m.ticks%400000 + 1);
    CHECK(d.frame[0] == 0xabcd);
    put(D0_CTRL,2);
    m.run(400000);
    CHECK(d.frame[0] != 0xabcd && m.dma[0].error == 2);
}
