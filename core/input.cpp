#include "machine.hpp"
namespace fm {
void Machine::inputEvent(const char *name, int a, int b) {
    if (record) *record<<ticks<<' '<<name<<' '<<a<<' '<<b<<'\n';
}
void Machine::schedule(Input e) {
    if (e.tick < ticks || (!external.empty() && external.back().tick > e.tick))
        throw std::invalid_argument("out of order input");
    external.push_back(std::move(e));
}
void Machine::deliver() {
    while (!external.empty() && external.front().tick == ticks) {
        auto e = std::move(external.front());
        external.pop_front();
        switch (e.kind) {
        case Input::Key:
            key(e.a, e.b);
            break;
        case Input::Motion:
            mouse(e.a, e.b, e.c);
            break;
        case Input::Stick:
            if (e.a == 0 || e.a == 1) {
                Word &state = reg(e.a ? JOY2 : JOY);
                if (state != e.b) {
                    inputEvent("joy",e.a,e.b);
                    state = e.b;
                    event(1024);
                }
            }
            break;
        case Input::SamplerPlug:
            installSampler(e.a);
            break;
        case Input::PCM: {
            Byte value=Byte(e.b);
            feedSampler(e.a,{&value,1});
            break;
        }
        case Input::CardPlug: installCard(e.a,e.b); break;
        case Input::Line: lineState(e.a,e.b); break;
        case Input::Pixels: feedPixels(e.a,std::move(e.pixels)); break;
        case Input::Clock:
            reg(RTC)=e.a;
            reg(RTC_H)=e.b;
            inputEvent("clock",e.a,e.b);
            break;
        case Input::Link:
            attach(e.a, e.b);
            break;
        }
    }
    if (repeating && ticks == repeatAt) {
        if (keys.size() < 64)
            keys.push_back(repeating);
        else
            reg(KEY_OVERFLOW) = 1;
        event(1024);
        repeatAt += 1200000;
    }
}
void Machine::key(Word code, bool pressed) {
    if (code >= 512 || down[code] == pressed)
        return;
    inputEvent("key",code,pressed);
    down[code] = pressed;
    if (pressed && code < 480) {
        repeating = code;
        repeatAt = ticks + 12000000;
    } else if (!pressed && code == repeating)
        repeating = 0;
    if (keys.size() < 64)
        keys.push_back(code | (pressed ? 0 : 32768));
    else
        reg(KEY_OVERFLOW) = 1;
    event(1024);
}
void Machine::mouse(int dx, int dy, Word buttons) {
    if (record) *record<<ticks<<" mouse "<<dx<<' '<<dy<<' '<<buttons<<'\n';
    reg(DX) += dx;
    reg(DY) += dy;
    reg(BUTTONS) = buttons;
    reg(MX) = std::clamp(reg(MX) + dx, 0, 639);
    reg(MY) = std::clamp(reg(MY) + dy, 0, 399);
    if (reg(CURSOR) == 1) {
        reg(CX) = reg(MX);
        reg(CY) = reg(MY);
    }
    event(1024);
}
void Machine::linkEvent(int port, Word bits) {
    auto &control = linkControl[port];
    control.irq |= bits;
    if (control.mask & bits)
        event(2048);
}
void Machine::attach(int i, bool on) {
    if (i < 0 || i >= 4)
        return;
    inputEvent("link",i,on);
    linkControl[i] = {};
    samplers[i] = {};
    if (cards[i].id == FuryDrive) {
        auto gen = drives[i].generation + 1;
        drives[i] = {};
        drives[i].generation = gen;
    }
    cards[i] = {};
    attached[i] = on;
    links[i].clear();
    linkEvent(i, 8);
    cancelLink(i);
}
void Machine::cancelLink(int i) {
    for (int k = 0; k < 4; k++)
        if (dma[k].busy() && ((dma[k].src >> 8) == 0xf100u + i || (dma[k].dst >> 8) == 0xf100u + i))
            stop(k, 3);
}
void Machine::installSampler(int port) {
    if (port < 0 || port >= 4) return;
    attach(port, true);
    inputEvent("sampler",port,1);
    samplers[port].installed = true;
}

// Only the simulation thread touches these queues. Host callbacks stage
// converted samples separately. A missing input stalls without inventing PCM.
void Machine::feedSampler(int port, std::span<const Byte> pcm) {
    if (port < 0 || port >= 4) return;
    auto &adc = samplers[port];
    if (!adc.mode) return;
    for (Byte b : pcm) {
        if (recordPCM) inputEvent("pcm",port,b);
        if (adc.mode == Sampler::Monitor && adc.input.size() >= 2205)
            adc.input.pop_front();
        if (adc.input.size() >= 22050) {
            adc.overflow = true;
            linkEvent(port,4);
            break;
        }
        adc.input.push_back(b);
    }
}

void Machine::sampleInputs() {
    for (int port = 0; port < 4; ++port) {
        auto &adc = samplers[port];
        if (!adc.mode || adc.input.empty()) continue;
        auto b = adc.input.front();
        adc.input.pop_front();
        adc.peak = std::max<Word>(adc.peak, b < 128 ? b : 256-b);
        if (!adc.pending) {
            adc.low = b;
            adc.pending = true;
            continue;
        }
        adc.pending = false;
        auto &fifo = links[port];
        // Preview is a rolling window. Recording must flag every lost word.
        if (adc.mode == Sampler::Monitor && fifo.size() == Sampler::capacity)
            fifo.pop_front();
        if (fifo.size() == Sampler::capacity) {
            if (!adc.overflow) linkEvent(port,4);
            adc.overflow = true;
        } else {
            if (fifo.empty()) linkEvent(port,1);
            fifo.push_back(adc.low | (Word(b) << 8));
        }
    }
}

bool Machine::ready(Addr p, bool store) {
    int k = (p >> 8) & 3;
    if (!attached[k])
        return true;
    auto &c=cards[k];
    if (c.id==FuryDrive && p%256==(store ? 16 : 14) &&
        (!c.active || drives[k].writing!=store))
        return true; // let an invalid PIO direction fault instead of stalling
    if (c.id==FuryDrive && store && p%256==16)
        return c.tx.size()<256 && drives[k].words+c.tx.size()<Addr(drives[k].count)*256;
    if (c.id && store && p%256==16)
        return c.tx.size()<c.capacity() && !(c.id==Ethernet && c.active);
    return store ? (p % 256 != 16 || links[k].size() < 16) : (p % 256 != 14 || !links[k].empty());
}
bool Machine::endpoint(Addr p, bool store, Word &v, bool commit, bool viaDMA) {
    // Only explicitly listed, auto-incrementing word apertures.
    switch (p) {
    case COLOR: case LUT_DATA: case CUR_DATA: case ICON_DATA:
    case CUR_COLOR: case ICON_COLOR: case X_DATA:
        return !commit || peripheral(p,store,v);
    }
    if (p == FIFO) {
        if (!disk.busy || store != disk.writing)
            return false;
        if (!commit)
            return true;
        if (store) {
            if (disk.fifo.size() >= 256)
                return false;
            disk.fifo.push_back(v);
        } else {
            if (disk.fifo.empty())
                return false;
            v = disk.fifo.front();
            disk.fifo.pop_front();
        }
        return true;
    }
    int k = (p >> 8) & 3;
    if (p >= MODEL || !attached[k] || p % 256 != (store ? 16 : 14))
        return false;
    auto &c=cards[k];
    if (c.id && (store ? (c.id==Camera || c.id==Scanner || (c.id==Printer && !c.active))
                       : c.id==Printer)) return false;
    if (c.id==FuryDrive && (!c.active || drives[k].writing!=store))
        return false;
    if (samplers[k].installed && store)
        return false;
    if (viaDMA && !(linkControl[k].dma & (store ? 2 : 1)))
        return false;
    if (!commit)
        return true;
    if (!ready(p, store))
        return false;
    if (c.id==FuryDrive)
        return drivePort(k,store,v);
    if (c.id && store) {
        c.tx.push_back(v);
        if (!c.next && c.id!=Ethernet)
            scheduleCard(k,c.id==Printer ? 2400 : 24000000ull*(10+!!(c.framing&3)+!!(c.framing&4))/c.baud);
        return true;
    }
    if (store)
        links[k].push_back(v);
    else {
        v = links[k].front();
        links[k].pop_front();
        if (c.id==Scanner && links[k].empty() && c.row==c.height) {
            c.active=false;
            c.next=0;
            c.done=true;
        }
    }
    linkEvent(k,store ? 1 : 2);
    return true;
}
bool Machine::peripheral(Addr p, bool store, Word &v) {
    if (p >= MASTER)
        return sound(p, store, v);
    if (p < MODEL + 768 && p >= MEDIA)
        return storage(p, store, v);
    if (p < MODEL) {
        int k = (p >> 8) & 3;
        if (!attached[k]) {
            v = 65535;
            return true;
        }
        auto &ctl = linkControl[k];
        auto &adc = samplers[k];
        if (cards[k].id && (p%256<20 || p%256>24))
            return cardRegister(k,p%256,store,v);
        switch (p % 256) {
        case 10:
            if (adc.installed) break;
            if (store) ctl.control = v;
            else v = ctl.control;
            return true;
        case 12:
            if (!store) { v = 0; return true; }
            if (v > 1) return false;
            if (v) {
                links[k].clear();
                adc.input.clear();
                adc.pending = adc.overflow = false;
                adc.peak = ctl.irq = 0;
            }
            return true;
        case 20:
            if (store) ctl.irq &= ~v;
            else v = ctl.irq;
            return true;
        case 22:
            if (store) {
                if (ctl.irq & v & ~ctl.mask) event(2048);
                ctl.mask = v & 15;
            } else v = ctl.mask;
            return true;
        case 24:
            if (store) ctl.dma = v & 3;
            else v = ctl.dma;
            return true;
        }
        if (adc.installed) {
            switch (p % 256) {
            case 0: v = 2; break;
            case 2: v = 0x4616; break;
            case 4: v = 2; break;
            case 6: v = 3; break;
            case 8:
                v = Word(links[k].size()) | (adc.mode ? 0x4000 : 0)
                    | (adc.overflow ? 0x8000 : 0);
                break;
            case 10:
                if (!store) v = adc.mode;
                else {
                    adc = {};
                    adc.installed = true;
                    adc.mode = v == 2 ? Sampler::Monitor : (v & 1) ? Sampler::Record : Sampler::Off;
                    links[k].clear();
                }
                return true;
            case 14: return endpoint(p, store, v, true, false);
            case 18: v = Sampler::capacity; break;
            case 32:
                if (store) return false;
                v = adc.peak;
                adc.peak = 0;
                break;
            default: v = 0;
            }
            return !store;
        }
        switch (p % 256) {
        case 0:
            v = 1;
            break;
        case 2:
            v = 0x4616;
            break;
        case 4:
            v = 1;
            break;
        case 6:
            v = 3;
            break;
        case 8:
            v = links[k].size();
            break;
        case 18:
            v = 16;
            break;
        case 14:
        case 16:
            return endpoint(p, store, v, true, false);
        default:
            v = 0;
            break;
        }
        return !store;
    }
    auto &w = reg(p);
    auto &d = video;
    switch (p) {
    case JOY:
    case JOY2:
    case MX:
    case MY:
    case BUTTONS:
    case LINE:
    case GPU:
        v = w;
        return !store;
    case DX:
    case DY:
        if (store)
            return false;
        v = w;
        w = 0;
        return true;
    case KEY:
        if (store)
            return false;
        v = 0;
        if (!keys.empty()) {
            v = keys.front();
            keys.pop_front();
        }
        return true;
    case KEYS:
        v = keys.size();
        return !store;
    case KEY_DOWN:
        v = down[reg(KEY_INDEX) & 511];
        return !store;
    case KEY_INDEX:
    case BACK:
    case BACK_H:
    case FRONT:
    case LIST:
    case LIST_H:
    case WORDS:
    case SPRITES:
    case SPRITES_H:
    case SPRITE_COUNT:
    case TILES:
    case TILES_H:
    case TILE_COUNT:
    case PAL:
    case LUT_INDEX:
    case HOT:
    case TOKEN:
    case CUR_INDEX:
    case STRIDE:
    case RASTER:
    case RASTER_H:
    case RASTER_SLOTS:
    case TILE0_STRIDE:
    case TILE1_STRIDE:
    case TILE0_KEY:
    case TILE1_KEY:
    case ICON_X:
    case ICON_Y:
    case CUR_PAL:
    case ICON_PAL:
    case SCAN:
    case CX:
    case CY:
        break;
    case KEY_OVERFLOW:
    case VIDEO_ERR:
        if (store)
            v = 0;
        break;
    case MODE:
        if (store) {
            if (v > 5)
                return false;
            d.mode = v;
        } else
            v = d.mode;
        return true;
    case FRONT_H:
        if (store)
            d.front = pair(reg(FRONT), v);
        break;
    case FLIP:
        if (store) {
            d.pending = v & 1;
            d.flip = pair(reg(BACK), reg(BACK_H));
        }
        break;
    case COLOR: {
        auto &color = d.palette[reg(PAL)++ & 255];
        if (store)
            color = v;
        else
            v = color;
        return true;
    }
    case LUT_DATA: {
        if (store && reserved[4]) {
            reg(VIDEO_ERR) |= 2;
            event(4096);
            return true;
        }
        auto &b = mem[0x320000 + reg(LUT_INDEX)++];
        if (store)
            b = v;
        else
            v = b;
        return true;
    }
    case CUR_COLOR:
    case ICON_COLOR: {
        auto &index = reg(p == CUR_COLOR ? CUR_PAL : ICON_PAL);
        auto &color = (p == CUR_COLOR ? d.cursorColors : d.iconColors)[index & 15];
        if (store)
            color = v;
        else
            v = color;
        index = (index + 1) & 15;
        return true;
    }
    case CURSOR:
        if (store && v > 2)
            return false;
        if (store && v == 1) {
            reg(CX) = reg(MX);
            reg(CY) = reg(MY);
        }
        break;
    case ICON_INDEX:
        if (store)
            w = v & 255;
        else
            v = w;
        return true;
    case ICON_DATA: {
        // One LE word holds four packed pixels in ROM byte order.
        auto &index = reg(ICON_INDEX);
        auto *pixels = d.customIcon.data() + 2 * index;
        if (store)
            write(pixels, v);
        else
            v = read(pixels);
        index = (index + 1) & 255;
        return true;
    }
    case CUR_DATA: {
        auto &b = d.cursor[reg(CUR_INDEX)++ & 63];
        if (store)
            b = v;
        else
            v = b;
        return true;
    }
    case SUBMIT:
        if (store && v == 1 && reg(GPU) != 1) {
            d.list = pair(reg(LIST), reg(LIST_H));
            d.length = reg(WORDS);
            d.fetched = d.phase = 0;
            reg(GPU) = 1;
        }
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
} // namespace fm
