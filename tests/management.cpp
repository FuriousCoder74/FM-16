// Eject the source between two reads of the same open copy operation.
// Reinsert the same image. The changed generation must reach INT 3's
// error return without publishing the partial file or entering READY.
#include "machine.hpp"
#include <iostream>

using namespace fm;
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << " failed " #x "\n"; return 1; } } while (0)

int main(int argc, char **argv) {
    CHECK(argc == 3);
    Machine m;
    m.load(file("furyos.bin"));
    auto original = file(argv[1]);
    CHECK(m.mount(original, true));
    m.installCard(1, Machine::FuryDrive);
    m.drives[1].model = 2;
    CHECK(m.mountDrive(1, std::filesystem::path(argv[2]), false));
    while (!m.disk.dirty && m.ticks < 80000000) m.run(1000);
    CHECK(m.disk.dirty && m.disk.busy && m.disk.writing);
    CHECK(m.ejectDrive(1));
    CHECK(m.mountDrive(1, std::filesystem::path(argv[2]), false));
    m.run(10000000);
    auto &cpu = m.cpu[0];
    CHECK(!cpu.fault && cpu.r[7] == 0x600d && cpu.pointer(14) == TOP);
    CHECK(!m.unlocked && !m.disk.busy && !m.dma[1].busy() && !m.cards[1].active);
    // F32 header, FAT and root directory remain unchanged.
    CHECK(std::equal(original.begin(), original.begin()+72*512, m.disk.image.begin()));
}
