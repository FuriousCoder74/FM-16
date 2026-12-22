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
    m.load(file("furyos.bin"));
    CHECK(m.mount(file("Tidepool.f32"), false));
    m.run(57200000); // Complete scanout, before the next frame updates the descriptors.
    CHECK(!m.unlocked && !m.cpu[0].fault && m.cpu[0].r[7] == 0x600d);
    CHECK(m.reg(GPU) == 2 && !m.reg(VIDEO_ERR) && !m.reg(SOUND_ERR));
    CHECK(m.video.mode == 1 && m.video.front == 65536 && m.reg(LBA) == 328);
    auto asset = [](const char *name) { return file(std::string("demos/tidepool/") + name); };
    auto lut = asset("glow.lut"), scene = asset("sunset.img"), glow = asset("glow.img");
    CHECK(lut.size() == 65536 && scene.size() == 64000 && glow.size() == 2048);
    CHECK(std::equal(lut.begin(), lut.end(), m.mem.begin() + 0x320000));
    unsigned changed = 0;
    for (unsigned i = 0; i < glow.size(); ++i) {
        auto &pixel = scene[(105 + i / 64) * 320 + 175 + i % 64];
        auto result = lut[256 * glow[i] + pixel];
        changed += pixel != result;
        pixel = result;
    }
    CHECK(changed > 100 && std::equal(scene.begin(), scene.end(), m.mem.begin() + 0x210000));
    // Compare final scanout to the original sheet pixels, independent of the compressed
    // tile map, flip flags and sprite descriptor encoding used by the guest.
    auto colors = asset("sea.pal"), boat = asset("boat.img"), foam = asset("foam.img");
    CHECK(colors.size() == 512 && boat.size() == 1024 && foam.size() == 336 * 8);
    int boatY = read(&m.mem[0x200004]), scroll = read(&m.mem[0x200012]);
    CHECK(boatY >= 114 && boatY <= 117 && scroll <= 15);
    for (int y = 0; y < 200; ++y)
        for (int x = 0; x < 320; ++x) {
            Byte index = scene[y * 320 + x], layer = 0;
            if (y >= 184 && y < 192)
                layer = foam[(y - 184) * 336 + x + scroll];
            if (x >= 88 && x < 120 && y >= boatY && y < boatY + 32)
                layer = boat[(y - boatY) * 32 + x - 88];
            Word expected = read(&colors[2 * (layer ? layer : index)]);
            for (int dy : {0, 1})
                for (int dx : {0, 1})
                    CHECK(m.video.frame[(2 * y + dy) * 640 + 2 * x + dx] == expected);
        }
    auto patch = asset("lead.patch");
    CHECK(patch.size() == 38);
    for (unsigned i = 4; i < patch.size(); i += 2)
        CHECK(m.reg(V1_FREQ_A + i) == read(&patch[i]));
    auto pcm = asset("pluck.pcm"), score = asset("tide.seq");
    CHECK(pcm.size() == 4410 && score.size() == 136);
    CHECK(std::equal(pcm.begin(), pcm.end(), m.mem.begin() + 0x300000));
    CHECK(std::equal(score.begin(), score.end(), m.mem.begin() + 0x300000 + pcm.size()));
    CHECK(m.reg(PLAY) && m.reg(V1_FREQ_A) == read(score.data() + 6));
    CHECK(m.voices[0].position > 1000 && m.voices[0].position < pcm.size());
    CHECK(m.voices[0].stage && m.voices[1].stage);
    CHECK(read(&m.mem[0x200002]) == 88);
    CHECK(m.cpu[1].retired && m.cpu[1].blocked && m.cpu[1].pc < 0x40000);
    auto frame = m.cpu[1].r[6];
    m.schedule({Input::Stick, m.ticks, 0, 8, 0});
    m.run(4000000);
    CHECK(read(&m.mem[0x200002]) == 98);
    CHECK(m.cpu[0].r[6] == frame + 10 && m.cpu[0].r[6] == m.cpu[1].r[6]);
    CHECK(!m.dma[2].busy() && m.pipe[0].empty() && m.pipe[1].empty());
    CHECK(m.voices[0].position == pcm.size() && !m.voices[0].stage);
    m.schedule({Input::Stick, m.ticks, 0, 0, 0});
    m.key('A', true);
    m.run(4000000);
    CHECK(read(&m.mem[0x200002]) == 88 && m.keys.empty());
    m.key('A', false);
    m.key(335, true);
    m.run(4000000);
    CHECK(read(&m.mem[0x200002]) == 98);
    m.key(335, false);
    m.schedule({Input::Stick, m.ticks, 0, 4, 0});
    m.run(80000000);
    CHECK(!m.reg(PLAY) && !m.reg(SOUND_ERR) && !m.reg(VIDEO_ERR) && !m.cpu[0].fault);
    CHECK(m.cpu[0].r[7] == 0x600d && read(&m.mem[0x200002]) == 0);
    CHECK(!m.cpu[1].fault && m.cpu[1].blocked && m.cpu[1].r[6] == m.cpu[0].r[6]);
    CHECK(m.sequence == pcm.size() + score.size() - 8);
}
