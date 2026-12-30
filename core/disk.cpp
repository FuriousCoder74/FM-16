#include "machine.hpp"
namespace fm {
bool Machine::mount(std::vector<Byte> bytes, bool writable) {
    if (bytes.size() != 33554432 || disk.dirty)
        return false;
    eject();
    disk.image = std::move(bytes);
    disk.writable = writable;
    event(512);
    return true;
}
void Machine::eject() {
    ++reg(MEDIA_GEN);
    // Invalidate a staged transfer, as FuryDrive does when media changes.
    reg(SECTORS) = reg(SECTORS_H) = 0;
    if (disk.busy)
        stop(disk.channel, 3);
    disk.image.clear();
    disk.dirty = disk.writable = false;
    disk.next = 0xffffffff;
    event(512);
}
void Machine::diskEnd(int error) {
    disk.busy = false;
    reg(DISK_STATUS) = error ? 4 : 2;
    reg(DISK_ERR) = error;
    disk.next = error ? 0xffffffff : disk.end;
    disk.fifo.clear();
    event(512);
}
bool Machine::storage(Addr p, bool store, Word &v) {
    switch (p) {
    case MEDIA:
        v = disk.image.empty() ? 0 : disk.writable ? 3 : 1;
        return !store;
    case FIFO_STATUS:
        v = Word(disk.fifo.size()) | (disk.busy ? (disk.writing ?
            (disk.fifo.size() < 256 ? 0x8000 : 0) : (!disk.fifo.empty() ? 0x4000 : 0)) : 0);
        return !store;
    case MEDIA_GEN:
    case DISK_STATUS:
    case DISK_ERR:
        v = reg(p);
        return !store;
    case LBA:
    case SECTORS:
    case SECTORS_H:
    case TARGET:
    case TARGET_H:
    case CHANNEL:
        if (store)
            reg(p) = v;
        else
            v = reg(p);
        return true;
    case DISK:
        break;
    default:
        return false;
    }
    if (!store)
        return false;
    unsigned cmd = v & 4095, k = reg(CHANNEL);
    if (disk.busy) {
        if (cmd == 3)
            stop(disk.channel, 2);
        else
            reg(DISK_ERR) = 4;
        return true;
    }
    auto count = pair(reg(SECTORS), reg(SECTORS_H));
    // Commands 4 and 5 use a guest-prepared descriptor on CHANNEL.
    bool explicitDMA = cmd == 4 || cmd == 5;
    if (explicitDMA)
        cmd -= 3;
    if (k >= 4 || dma[k].busy() || disk.image.empty() || !count || count > 65536u - reg(LBA) ||
        !cmd || cmd > 2 || (cmd == 2 && !disk.writable)) {
        diskEnd(1);
        return true;
    }
    disk.busy = true;
    disk.writing = cmd == 2;
    disk.channel = k;
    disk.offset = reg(LBA) * 512;
    disk.end = disk.offset + count * 512;
    disk.seek = disk.offset == disk.next ? 0 : 720000;
    disk.phase = 0;
    reg(DISK_STATUS) = 1;
    reg(DISK_ERR) = 0;
    Addr base = D0_SRC + k * 32;
    auto set = [&](Addr p, Addr value) {
        reg(p) = value;
        reg(p + 2) = value >> 16;
    };
    if (explicitDMA) {
        const auto port = base + (disk.writing ? 4 : 0);
        if (pair(reg(port), reg(port+2)) != FIFO ||
            pair(reg(base+8), reg(base+10)) != count*512 ||
            (reg(base+12) & 3)) {
            diskEnd(1);
            return true;
        }
        start(k);
        return true;
    }
    Addr target = pair(reg(TARGET), reg(TARGET_H));
    set(base, disk.writing ? target : Addr(FIFO));
    set(base + 4, disk.writing ? Addr(FIFO) : target);
    set(base + 8, count * 512);
    reg(base + 12) = (v & 0xf000) | 5 | (disk.writing ? 32 : 8);
    start(k);
    return true;
}
void Machine::diskTick() {
    if (disk.seek) {
        --disk.seek;
        return;
    }
    if (disk.offset == disk.end)
        return;
    if ((disk.phase += 524288) < 48000000)
        return;
    disk.phase -= 48000000;
    if (disk.writing) {
        if (disk.fifo.empty())
            return;
        write(&disk.sector[disk.offset % 512], disk.fifo.front());
        disk.fifo.pop_front();
        disk.offset += 2;
        if (!(disk.offset % 512)) {
            std::copy_n(disk.sector.data(), 512, &disk.image[disk.offset - 512]);
            disk.dirty = true;
            dma[disk.channel].left -= 512;
        }
        if (disk.offset == disk.end)
            stop(disk.channel, 0);
    } else if (disk.fifo.size() < 256) {
        disk.fifo.push_back(read(&disk.image[disk.offset]));
        disk.offset += 2;
    }
}
} // namespace fm
