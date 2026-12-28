#include "machine.hpp"
namespace fm {
static int controller(Addr p) {
    if (p < 0x40000)
        return 0;
    if (p >= RAM && p < TOP)
        return 1;
    if (p >= 0x200000 && p < 0x300000)
        return 2;
    if (p >= 0x300000 && p < 0x320000)
        return 3;
    if (p >= 0x320000 && p < 0x330000)
        return 4;
    if (p >= ROM && p < ROM + 32768)
        return 5;
    if (p >= L0_ID && p < L0_ID + 1024)
        return 6;
    if (p == FIFO)
        return 7;
    switch (p) {
    case COLOR: case LUT_DATA: case CUR_DATA: case ICON_DATA:
    case CUR_COLOR: case ICON_COLOR:
        return 8;
    case X_DATA:
        return 9;
    default:
        return -1;
    }
}
void Machine::stop(int k, int err) {
    if (disk.busy && disk.channel == unsigned(k)) {
        if (!err && disk.writing && disk.offset < disk.end) {
            active &= ~(1u << k);
            return;
        }
        diskEnd(err);
    }
    auto &d = dma[k];
    d.status = (d.status & 6) | (err ? 4 : 2);
    d.error = err;
    d.fifo.clear();
    active &= ~(1u << k);
    event(8 << k);
}
void Machine::start(int k) {
    auto &d = dma[k];
    Addr base = D0_SRC + k * 32;
    auto field = [&](Addr off) { return pair(reg(base + off), reg(base + off + 2)); };
    d.src = field(0);
    d.dst = field(4);
    d.left = d.unread = field(8);
    d.control = reg(base + 12);
    auto size = d.width();
    auto valid = [&](Addr p, unsigned mode, bool dest) {
        int bus = controller(p);
        if (bus < 0 || mode == 3 || p % size || d.left % size)
            return false;
        if (bus == 0 && (!dest || !unlocked))
            return false;
        if (bus == 5 && dest)
            return false;
        if (bus >= 6 && bus != 7 && disk.busy && disk.channel == unsigned(k))
            return false;
        if (bus == 7 && (!disk.busy || disk.channel != unsigned(k)))
            return false;
        if (bus >= 6) {
            Word v = 0;
            return mode == 1 && size == 2 && endpoint(p, dest, v, false);
        }
        if (mode == 1)
            return true;
        std::int64_t last = std::int64_t(p) + (mode == 2 ? -1 : 1) * (std::int64_t(d.left) - size);
        return last >= 0 && last < 1 << 24 && controller(Addr(last)) == bus;
    };
    if (!d.left)
        return stop(k, 0);
    if (!valid(d.src, d.control >> 3 & 3, false) || !valid(d.dst, d.control >> 5 & 3, true) ||
        (d.control & 0xf00))
        return stop(k, 1);
    d.eligible = ticks + 1;
    d.status |= 1;
    active |= 1u << k;
}
void Machine::arbitrateBus() {
    // Bits 0 and 1 request CPU access. Each DMA channel has separate
    // source and destination bits so one stalled bus cannot lock another.
    unsigned req[10]{};
    for (int i = 0; i < 2; i++)
        if (cpu[i].stage == Bus) {
            auto p = cpu[i].addr;
            if (p >= MODEL)
                grant(i);
            else
                req[p >= L0_ID ? 6 : 1] |= 1u << i;
        }
    for (unsigned bits = active; bits; bits &= bits - 1) {
        int k = std::countr_zero(bits);
        auto &d = dma[k];
        if (ticks < d.eligible)
            continue;
        if (d.unread && d.fifo.size() * d.width() < 16)
            req[controller(d.src)] |= 1u << (2 + k * 2);
        if (!d.fifo.empty())
            req[controller(d.dst)] |= 1u << (3 + k * 2);
    }
    for (int bus = 0; bus < 10; bus++) {
        if (profile && req[bus]) {
            auto &counter=(*profile)[bus];
            counter.requests+=std::popcount(req[bus]);
            counter.reserved+=reserved[bus] || (bus==6 && ticks%6);
        }
        if (!req[bus] || reserved[bus] || (bus == 6 && ticks % 6))
            continue;
        if (bus == 1 && owner >= 0)
            req[bus] = 1u << owner;
        while (req[bus]) {
            unsigned high = req[bus] & (0xffffffffu << turn[bus]);
            int id = std::countr_zero(high ? high : req[bus]);
            req[bus] &= ~(1u << id);
            if (id < 2) {
                if (cpu[id].stage != Bus ||
                    (bus == 6 && !ready(cpu[id].addr, cpu[id].ir >> 10 == ST)))
                    continue;
                grant(id);
            } else {
                int k = (id - 2) / 2;
                auto &d = dma[k];
                bool dest = id % 2;
                if (!d.busy())
                    continue;
                Addr &p = dest ? d.dst : d.src;
                auto size = d.width();
                Word v = dest ? d.fifo.front() : 0;
                int old = -1;
                if (observer && bus < 6 && dest)
                    old = size == 2 ? read(&mem[p]) : mem[p];
                if (bus >= 6) {
                    if (p == LUT_DATA && reserved[4])
                        continue;
                    if (!endpoint(p, dest, v, true))
                        continue;
                } else if (dest) {
                    if (size == 2)
                        write(&mem[p], v);
                    else
                        mem[p] = v;
                } else
                    v = size == 2 ? read(&mem[p]) : mem[p];
                observe(Actor(k + 2), p, size, dest, dest ? old : v, size == 1 ? Byte(v) : v);
                if (trace)
                    log(dest ? "write" : "read", k, p, v);
                unsigned mode = d.control >> (dest ? 5 : 3) & 3;
                if (mode != 1)
                    p += mode == 2 ? -size : size;
                if (dest) {
                    d.fifo.pop_front();
                    // A disk FIFO accepts data ahead of the platter. Count
                    // these bytes only at the actual sector commit.
                    if (bus != 7)
                        d.left -= size;
                    if (!d.unread && d.fifo.empty())
                        stop(k, 0);
                } else {
                    d.fifo.push_back(v);
                    d.unread -= size;
                }
            }
            if (profile) ++(*profile)[bus].grants;
            turn[bus] = (id + 1) % 10;
            break;
        }
    }
}
} // namespace fm
