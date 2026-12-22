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
    {
        Machine m;
        m.load(file("interrupt.bin"));
        m.run(5000);
        auto &c = m.cpu[0];
        CHECK(!c.fault && c.r[6] == 8192 && c.r[7] == 77 && c.r[8] == 0 && c.r[9] && c.r[10] == 1);
        CHECK(c.stage == Stopped && c.pointer(14) == TOP && (c.flags & IE));
    }
    {
        Machine m;
        m.load(file("loopback.bin"));
        m.attach(0, true);
        m.run(1000);
        CHECK(m.active && m.cpu[0].blocked && m.cpu[0].r[3] == 2);
        m.attach(0, false);
        m.run(1000);
        CHECK(!m.active && m.cpu[0].r[6] == 3 && m.cpu[0].r[7] == 65535);
    }
    {
        Machine m;
        m.load(file("media.bin"));
        m.mount(file("Orbit.f32"), true);
        m.run(719999);
        CHECK(m.disk.busy && !m.disk.dirty);
        m.run(1600000);
        CHECK(m.disk.dirty && m.disk.image[33554432 - 512] == 0x34);
        CHECK(read(&m.mem[0x300000]) == 0x1234 && read(&m.mem[0x200000]) == 0x1234);
        CHECK(m.cpu[0].stage == Stopped && m.cpu[0].r[2] == 4);
    }
    {
        Machine m;
        m.load(file("furyos.bin"));
        auto disk = file("Orbit.f32");
        disk[72 * 512 + 8] = 1;
        m.mount(std::move(disk), false);
        m.run(46000000);
        CHECK(!m.unlocked && !m.cpu[0].fault && m.cpu[0].blocked && m.cpu[0].pc >= ROM &&
              m.mem[0] == 0);
        // A failed automatic load queues the cue behind the startup chord.
        CHECK(m.voices[0].stage == 3 && m.reg(V0_WAVES) == 0x21);
        m.run(10000000);
        CHECK(m.reg(V0_GATE) == 32 && m.voices[0].stage == 3);
    }
    {
        Machine m;
        m.load(file("furyos.bin"));
        // Sample 0 is emitted after the first accumulator rollover. Inspect
        // each transition on either side, including the final release.
        auto until = [&](Tick count) {
            const Tick target = (count * 24000000 + 22049) / 22050;
            m.run(target - m.ticks);
        };
        constexpr Word chords[][4] = {{2794, 4186, 5588, 7040},
                                      {3136, 4699, 6272, 7902},
                                      {2093, 5274, 6272, 8372}};
        constexpr Word waves[] = {0x21, 0x01, 0x30, 0x30};
        constexpr Tick boundaries[] = {8820, 17640, 26460, 44100};
        for (int i = 0; i < 3; ++i) {
            until(boundaries[i]);
            CHECK(m.samples == boundaries[i]);
            if (!i)
                CHECK(m.voices[0].stage == 0 && m.dma[2].left == 0 && m.reg(D2_LEN) == 128);
            until(boundaries[i] + 1);
            for (int k = 0; k < 4; ++k) {
                CHECK(m.reg(V0_FREQ_A + 48 * k) == chords[i][k]);
                CHECK(m.reg(V0_FREQ_B + 48 * k) == chords[i][k]);
                CHECK(m.reg(V0_WAVES + 48 * k) == waves[k]);
                CHECK(m.voices[k].stage == (i == 0 ? 1 : 3));
            }
            until(boundaries[i + 1]);
            for (int k = 0; k < 4; ++k)
                CHECK(m.voices[k].stage == 3 && m.reg(V0_FREQ_A + 48 * k) == chords[i][k]);
        }
        CHECK(m.samples == 44100 && m.audio.size() == 88200);
        // Drain in blocks so the two-second output queue retains every sample.
        auto pcm = m.audio;
        m.audio.clear();
        until(44101);
        CHECK(!m.reg(PLAY) && !m.reg(SOUND_ERR));
        for (auto &voice : m.voices)
            CHECK(voice.stage == 4);
        until(44100 + 6615);
        for (auto &voice : m.voices)
            CHECK(voice.stage == 0 && voice.level == 0);
        m.run(60000000 - m.ticks);
        pcm.insert(pcm.end(), m.audio.begin(), m.audio.end());
        CHECK(m.samples == 55125 && pcm.size() == 110250);
        Addr hash = 2166136261u;
        for (auto n : pcm)
            hash = (hash ^ Word(n)) * 16777619;
        CHECK(hash == 0xd413d5ecu);
        Machine again;
        again.load(file("furyos.bin"));
        for (int i = 0; i < 2; ++i) {
            again.run(24000000);
            CHECK(again.audio.size() == 44100);
            CHECK(std::equal(again.audio.begin(), again.audio.end(), pcm.begin() + i * 44100));
            again.audio.clear();
        }
        again.run(12000000);
        CHECK(m.audio == again.audio && m.video.frame == again.video.frame);
        CHECK(m.video.frame[229 * 640 + 33] == 0xe71a);
        auto type = [&](Machine &os, const std::string &s) {
            for (char key : s) {
                os.key(key, true);
                os.key(key, false);
            }
        };
        // A normal boot without media and a typo leave the cue silent.
        type(m, "BAD\r");
        m.run(720000);
        CHECK(!m.cpu[0].mask && !m.voices[0].stage);
        type(m, "DIR\r");
        m.run(960000);
        CHECK(m.reg(V0_WAVES) == 0x33 && m.reg(V0_GATE) == 32);
        CHECK(m.reg(V0_FREQ_A) == 143 * 16 && m.reg(V0_FREQ_B) == 161 * 16);
        CHECK(m.reg(MASTER) == 208 && m.voices[0].stage == 3);
        Machine retry = m;
        type(m, "H");
        m.run(240000);
        CHECK(m.mem[RAM] == 'H' && m.cpu[0].r[11] == 1 && m.voices[0].stage == 3);
        m.run(2160000); // 140 ms after the command
        CHECK(!m.voices[0].stage);
        m.run(1920000); // 220 ms
        CHECK(m.voices[0].stage == 3 && m.reg(V0_GATE) == 32);
        m.run(2880000); // 340 ms
        CHECK(!m.voices[0].stage && !m.cpu[0].mask && !m.timers[0].left);
        CHECK(m.reg(MASTER) == again.reg(MASTER));
        for (Addr p = V0_GATE; p <= V0_FILTER; p += 2)
            CHECK(m.reg(p) == again.reg(p));
        CHECK(m.cpu[0].blocked && !m.cpu[0].fault && m.cpu[0].pointer(14) == TOP);
        CHECK(retry.mount(file("Orbit.f32"), false));
        type(retry, "DISKLOAD\r");
        retry.run(9600000);
        CHECK(retry.cpu[0].pc < 0x40000 && !retry.cpu[0].fault && !retry.unlocked);
        CHECK(!retry.cpu[0].mask && !retry.timers[0].left && retry.reg(V0_GATE) == 0);
    }
    {
        Machine m;
        m.load(file("lut.bin"));
        m.run(8000000);
        CHECK(m.cpu[0].stage == Stopped && m.reg(GPU) == 2);
        for (unsigned i = 0; i < 65536; i++)
            CHECK(m.mem[0x210000 + i] == Byte(i * (i >> 8)));
    }
    {
        Machine a;
        a.load(file("display.bin"));
        a.schedule({Input::Stick, 410000, 0, 8, 0});
        a.schedule({Input::Motion, 500000, 100, 200, 1});
        a.run(40000);
        CHECK(a.active);
        auto b = a;
        a.run(1160000);
        b.run(1000);
        b.run(1159000);
        CHECK(a.mem == b.mem && a.video.frame == b.video.frame && a.audio == b.audio);
        CHECK(a.cpu[0].r[8] == 96 && a.reg(CX) == 100 && a.reg(CY) == 200);
    }
    {
        Machine m;
        m.load(file("shapes.bin"));
        m.run(100000);
        CHECK(m.reg(GPU) == 2);
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++) {
                CHECK(m.mem[0x200200 + y * 8 + x] == (x == y ? 7 : 0));
                CHECK(m.mem[0x200280 + y * 8 + x] == (x + y < 8 ? 9 : 0));
                CHECK(m.mem[0x200300 + y * 8 + x] == (7 - x == y ? 7 : 0));
            }
    }
    {
        Machine m;
        m.load(file("furyos.bin"));
        m.mount(file("Orbit.f32"), true);
        m.run(46000000);
        m.mouse(244, 200, 1);
        m.run(3500000);
        CHECK(m.disk.dirty && m.disk.image[208 * 512 + 4] == 1);
        CHECK(read(&m.mem[0x200002]) == 96);
        m.mouse(-144, -112, 1);
        m.run(3500000);
        CHECK(m.disk.image[208 * 512 + 4] == 2 && read(&m.mem[0x200002]) == 240);
        Machine remount;
        remount.load(file("furyos.bin"));
        remount.mount(m.disk.image, false);
        remount.run(46000000);
        CHECK(remount.disk.image[208 * 512 + 4] == 2 && remount.cpu[0].pc < 0x40000);
    }
    {
        Machine m;
        m.load(file("overlay.bin"));
        auto disk = file("Orbit.f32");
        std::fill_n(disk.begin() + 256 * 512, 1048576, 0x5a);
        CHECK(m.mount(std::move(disk), false));
        std::array<std::array<Word, 256>, 4> frames{};
        for (unsigned phase = 0; phase < 16; ++phase) {
            m.run(phase ? 3000000 : 1200000);
            CHECK(m.disk.busy && m.cpu[0].blocked && m.cpu[1].stage == Stopped);
            std::array<Word, 256> icon;
            for (int y = 0; y < 16; ++y)
                std::copy_n(m.video.frame.begin() + (380 + y) * 640 + 620, 16,
                            icon.begin() + y * 16);
            CHECK(icon[1] == 0xffff);
            // The gold index moves clockwise, starting at the upper right.
            constexpr int marker[] = {3 * 16 + 9, 9 * 16 + 12, 12 * 16 + 6, 6 * 16 + 3};
            CHECK(icon[marker[phase % 4]] == 0xfe40);
            if (phase < 4)
                frames[phase] = icon;
            else
                CHECK(frames[phase % 4] == icon);
        }
        m.run(4000000);
        CHECK(!m.disk.busy && m.reg(DISK_STATUS) == 2);
        CHECK(m.video.frame[380 * 640 + 621] == 0);
        CHECK(std::all_of(m.mem.begin() + 0x200000, m.mem.begin() + 0x300000,
                          [](Byte b) { return b == 0x5a; }));
    }
    {
        Machine m;
        const auto rom = file("furyos.bin");
        m.load(rom);
        CHECK(m.mount(file("Indicators.f32"), false));
        m.run(46000000);
        CHECK(m.dma[3].busy() && m.reg(ICON_INDEX) == 0);
        CHECK(
            std::equal(m.video.customIcon.begin(), m.video.customIcon.end(), rom.begin() + 0x5c00));
        constexpr Word colors[] = {0x0803, 0xffff, 0x243d, 0x47ff, 0xfe40, 0xf940, 0x57ec, 0x4310};
        // Each frame is 400000 ticks. The marker is sampled on line 380.
        // 16 IDs and a 30-frame animation cycle repeat together after 240 frames.
        unsigned seen[16]{};
        for (unsigned i = 0; i < 16 * 15; ++i) {
            unsigned id = i % 16;
            m.schedule({Input::Stick, m.ticks, 0, int(id), 0});
            unsigned phase = ((m.ticks + 380000) / 3000000) % 4;
            m.run(400000);
            CHECK(m.dma[3].busy() && (m.dma[3].control >> 12) == id);
            for (int y = 0; y < 16; ++y)
                for (int x = 0; x < 16; ++x) {
                    Word expected = m.video.palette[0];
                    if (id && id != 14) {
                        Byte packed = rom[0x4000 + (id - 1) * 512 + phase * 128 + y * 8 + x / 2];
                        expected = colors[(packed >> (x % 2 ? 0 : 4)) & 7];
                    }
                    CHECK(m.video.frame[(380 + y) * 640 + 620 + x] == expected);
                }
            seen[id] |= 1u << phase;
        }
        for (auto mask : seen)
            CHECK(mask == 15);
        m.schedule({Input::Stick, m.ticks, 0, 31, 0});
        m.run(400000);
        CHECK(m.dma[3].busy() && m.cpu[0].r[3] == 0xab89 && m.reg(ICON_INDEX) == 1);
        constexpr Word custom[] = {0, 0xbdf7, 0x801f, 0xf81f};
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x)
                CHECK(m.video.frame[(380 + y) * 640 + 620 + x] == custom[x % 4]);
        CHECK(std::equal(rom.begin(), rom.end(), m.mem.begin() + ROM));
    }
}
