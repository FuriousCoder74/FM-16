#include "machine.hpp"
#include <iostream>
using namespace fm;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            std::cerr << __LINE__ << " failed: " #x << " pc " << std::hex << m.cpu[0].pc           \
                      << " error " << m.cpu[0].fault << " ticks " << std::dec << m.ticks << '\n';  \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)
int main() {
    Machine m;
    auto boot = [&](std::vector<Byte> disk, Word id) {
        m = Machine{};
        m.load(file("furyos.bin"));
        m.mount(std::move(disk), true);
        m.installCard(2, id);
        m.run(92000000);
    };
    auto press = [&](int x) {
        m.key(x, true);
        m.run(400000);
        m.key(x, false);
        m.run(400000);
    };
    constexpr unsigned slot = (200 + 252) * 512; // PANEL.IMG occupies 63 clusters
    boot(file("FuryCamera.f32"), 6);
    CHECK(m.cards[2].active && m.video.mode == 2);
    m.installSampler(0);
    press('R');
    for (int i = 0; i < 10 && !m.dma[3].busy(); i++)
        m.run(400000);
    CHECK(m.dma[3].busy());
    std::vector<Byte> sound(44100);
    for (unsigned i = 0; i < sound.size(); i++)
        sound[i] = Byte(i * 13);
    for (int i = 0; i < 100; i++) {
        m.feedSampler(0, std::span(sound).subspan(i * 441, 441));
        m.run(480000);
    }
    m.run(3000000);
    CHECK(read(&m.mem[RAM + 6]) == 44100 && !m.cards[2].active);
    auto take = std::vector<Byte>(m.mem.begin() + 0x240000, m.mem.begin() + 0x240000 + 640000);
    CHECK(read(take.data()) == 65535 && take[40] == 224);
    press('S');
    auto waitFile = [&] {
        for (int i = 0; i < 120; i++) {
            m.run(10000000);
            if (m.cpu[0].pc < 0x40000 && m.cpu[0].pc > 0x20 && !m.disk.busy &&
                (read(&m.disk.image[slot]) || read(&m.mem[RAM + 40]) == 0xf940))
                break;
        }
    };
    waitFile();
    CHECK(read(&m.disk.image[slot]) == 0x4346);
    CHECK(std::equal(take.begin(), take.end(), m.disk.image.begin() + slot + 512));
    CHECK(std::equal(sound.begin(), sound.end(), m.disk.image.begin() + slot + 512 + 640000));
    boot(std::move(m.disk.image), 6);
    press('L');
    m.run(175000000);
    CHECK(std::equal(take.begin(), take.end(), m.mem.begin() + 0x240000));
    CHECK(std::equal(sound.begin(), sound.end(), m.mem.begin() + 0x300000));
    press('V');
    m.run(4000000);
    press(32);
    m.run(4000000);
    CHECK(read(&m.mem[RAM + 4]) == 1);
    press('S');
    m.run(35000000);
    CHECK(read(&m.disk.image[slot + 335 * 2048]) == 0x4946);
    press('V');
    m.run(4000000);
    press('R');
    m.run(53000000);
    CHECK(read(&m.mem[RAM + 4]) == 20 && !read(&m.mem[RAM + 6]) && !m.cards[2].active);
    press('S');
    m.run(90000000);
    CHECK(read(&m.disk.image[slot]) == 0x4346 && !read(&m.disk.image[slot + 12]));
    CHECK(std::all_of(m.disk.image.begin() + slot + 640512, m.disk.image.begin() + slot + 684612,
                      [](Byte sample) { return sample == 0; }));
    boot(file("FuryScan.f32"), 5);
    std::vector<Byte> pixels(1024000);
    for (size_t i = 0; i < pixels.size(); i++)
        pixels[i] = Byte(i * 5 + i / 1280);
    m.feedPixels(2, pixels);
    press('P');
    m.run(46000000);
    CHECK(read(&m.mem[RAM + 4]) == 800 && !m.disk.dirty);
    press('S');
    waitFile();
    CHECK(read(&m.disk.image[slot]) == 0x4946);
    CHECK(std::equal(pixels.begin(), pixels.end(), m.disk.image.begin() + slot + 512));
    CHECK(!m.cpu[0].fault);
}
