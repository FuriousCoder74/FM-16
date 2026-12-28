#include "machine.hpp"
#include <fstream>
namespace fm {
std::vector<Byte> file(const std::string &path) {
    std::ifstream f(path, std::ios::binary);
    if (!f)
        throw std::runtime_error(path);
    return {std::istreambuf_iterator<char>(f), {}};
}
void Machine::run(Tick n) {
    // Countdowns replace per-tick 64-bit modulos. Only ++ticks below changes ticks.
    unsigned toLine = unsigned((1000 - ticks % 1000) % 1000);
    unsigned toFrame = unsigned(400000 - ticks % 400000) - 1;
    while (n--) {
        // Bus retirement can expose a new PC on the very same tick.
        // On resume don't deliver inputs, arbitrate or clock devices twice.
        if (!pendingStep) {
            if (!external.empty() || repeating)
                deliver();
            if (ticks >= nextCard) cardTick();
            reserved[3] = aramBusy || phase + 22050 >= 24000000;
            if (aramBusy) {
                --aramBusy;
                if (!effectWrites.empty() && effectWrites.front().tick==ticks) {
                    auto op=effectWrites.front();
                    observe(Actor::Clover, op.address, 2, true, read(&mem[op.address]), op.value);
                    write(&mem[op.address],op.value);
                    if (trace) log("clover",0,op.address,op.value);
                    effectWrites.pop_front();
                }
            }
            scan(!toLine);
            arbitrate();
            for (int k = 0; k < 2; k++) {
                auto &t = timers[k];
                if (t.left && !--t.left) {
                    event(256);
                    reg(TIMER_STATUS0 + 8 * k) = 1;
                    t.left = t.reload;
                }
            }
            devices();
        }
        pendingStep = false;
        toLine = toLine ? toLine - 1 : 999;
        step(ticks & 1);
        if (pendingStep) return;
        ++ticks;
        if (toFrame)
            --toFrame;
        else {
            toFrame = 399999;
            event(128);
        }
        if ((phase += 22050) >= 24000000) {
            phase -= 24000000;
            sampleInputs();
            clockedSample=true;
            sample();
            clockedSample=false;
            samples++;
        }
    }
}
bool Machine::access(int i, Addr p, bool store, Word &v) {
    if (p < MODEL || p >= MEDIA)
        return peripheral(p, store, v);
    auto &w = reg(p);
    if (p >= D0_SRC && p < D0_SRC + 128) {
        int k = (p - D0_SRC) / 32;
        auto &d = dma[k];
        switch (p % 32) {
        case 0:
        case 2:
        case 4:
        case 6:
        case 8:
        case 10:
            break;
        case 12:
            if (store) {
                w = v;
                if (v & 2) {
                    if (d.busy())
                        stop(k, 2);
                } else if ((v & 1) && !d.busy())
                    start(k);
                return true;
            }
            break;
        case 14:
            if (store)
                d.status &= ~(v & 6);
            else
                v = d.status;
            return true;
        case 16:
            v = d.left;
            return !store;
        case 18:
            v = d.left >> 16;
            return !store;
        case 20:
            v = d.error;
            return !store;
        default:
            return false;
        }
        if (store)
            w = v;
        else
            v = w;
        return true;
    }
    switch (p) {
    case RTC:
    case RTC_H: {
        Addr seconds=pair(reg(RTC),reg(RTC_H))+Addr(ticks/24000000);
        v=Word(seconds >> (p==RTC ? 0 : 16));
        return !store;
    }
    case MODEL:
        v = 0x4616;
        return !store;
    case REV:
        v = 1;
        return !store;
    case FAULT0:
    case FAULT1:
        v = cpu[p == FAULT1].fault;
        return !store;
    case LOCK:
        v = !unlocked;
        return !store;
    case PROTECT:
        if (!store || i || cpu[0].pc < ROM || cpu[1].stage != Stopped || v > 1)
            return false;
        for (auto &d : dma)
            if (d.busy() && d.dst < 0x40000)
                return false;
        unlocked = !v;
        return true;
    case BOOT_PC:
    case PC_H:
    case BOOT_SP:
    case SP_H:
        if (i && store)
            return false;
        break;
    case CORE_STATUS:
        v = cpu[1].stage != Stopped;
        return !store;
    case CORE_CTL: {
        if (i || !store || v < 1 || v > 3)
            return false;
        auto &c = cpu[1];
        if (v == 1) {
            Addr pc = pair(reg(BOOT_PC), reg(PC_H)), sp = pair(reg(BOOT_SP), reg(SP_H));
            if (c.stage != Stopped || unlocked || !executable(pc) || sp < RAM || sp > TOP || sp % 2)
                return false;
            c = CPU{};
            c.pc = pc;
            c.stack(sp);
            c.stage = Fetch;
        } else {
            if (owner == 1)
                owner = -1;
            c.stage = Stopped;
            if (v == 3) {
                c = CPU{};
                for (auto &q : pipe)
                    q.clear();
                cpu[0].edges |= 32768;
            }
        }
        return true;
    }
    case PENDING0:
    case PENDING1:
        v = pending(p == PENDING1);
        return !store;
    case MASK0:
    case MASK1: {
        auto &m = cpu[p == MASK1].mask;
        if (store)
            m = v;
        else
            v = m;
        return true;
    }
    case ACK0:
    case ACK1:
        if (store)
            cpu[p == ACK1].edges &= ~v;
        return store;
    case TIMER0:
    case TIMER1:
    case PERIOD_H0:
    case PERIOD_H1:
        break;
    case TIMER_CTL0:
    case TIMER_CTL1:
        if (store) {
            auto &t = timers[p == TIMER_CTL1];
            t.left = v & 1 ? pair(reg(p - 4), reg(p - 2)) : 0;
            t.reload = v & 2 ? t.left : 0;
        }
        break;
    case TIMER_STATUS0:
    case TIMER_STATUS1:
        if (store)
            v = 0;
        break;
    default:
        return false;
    }
    if (store)
        w = v;
    else
        v = w;
    return true;
}
void Machine::devices() {
    if (disk.busy)
        diskTick();
}
} // namespace fm
