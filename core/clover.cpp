#include "machine.hpp"
namespace fm {
bool Machine::program(int voice, unsigned slot, bool save) {
    if (voice<0 || voice>=4 || slot >= programs.size()) return false;
    auto &p = programs[slot];
    if (!save && !p.valid) return false;
    auto *first = &reg(V0_FREQ_A + 48*voice);
    if (save) {
        std::copy_n(first, p.fields.size(), p.fields.begin());
        p.controls = controls[voice];
        p.valid = true;
    } else {
        std::copy(p.fields.begin(), p.fields.end(), first);
        controls[voice] = p.controls;
    }
    return true;
}

bool Machine::sound(Addr p, bool store, Word &v) {
    if (p == SAMPLES || p == SAMPLES_H) {
        v = samples >> (p == SAMPLES ? 0 : 16);
        return !store;
    }
    if (store && p>=V0_GATE && p<=V3_GATE && (p-V0_GATE)%48==0)
        allocation[(p-V0_GATE)/48]=-1;
    if (p == X_DATA) {
        auto &index = reg(X_INDEX);
        if ((index>>8) >= 4 || (index&255) >= X_COUNT) {
            reg(SOUND_ERR) = 1;
            if (!store) v=0;
        } else {
            auto &field = controls[index>>8][index&255];
            if (store) field=v;
            else v=field;
            ++index;
        }
        return true;
    }
    if (p == PROGRAM_CMD && store) {
        if (v>7 || !program(v&3,reg(PROGRAM_ID),v&4)) reg(SOUND_ERR)=1;
        return true;
    }
    if (p == SEQ_ACTIVE) {
        if (store) return false;
        v=0;
        for (int i=0;i<4;i++) if (voices[i].stage) v|=1<<i;
        return true;
    }
    if (p == PLAY && store && v) {
        sequence = pair(reg(SEQ), reg(SEQ_H));
        if (sequence > 131064) {
            reg(PLAY) = 0;
            reg(SOUND_ERR) = 1;
            return true;
        }
        loopPC=loopLeft=0;
        allocation.fill(-1);
        due = samples + nextDelay();
    }
    if (p > SEQ_ACTIVE && p < V0_GATE) return false;
    if (store) reg(p) = v;
    else v = reg(p);
    return true;
}

Tick Machine::nextDelay() {
    Addr p = 0x300000 + sequence;
    aramBusy += 2;
    auto low = deviceWord(Actor::Clover, p);
    Tick delta=pair(low,deviceWord(Actor::Clover,p+2));
    unsigned tempo=reg(SEQ_TEMPO);
    return delta ? std::max<Tick>(1,delta*256/(tempo ? tempo : 256)) : 0;
}

// A bounded batch leaves enough slots for PCM and effects even with a corrupt
// all-zero-time program. Normal chords share the same sample boundary.
void Machine::sequenceTick() {
    auto end = [&](bool error) {
        reg(PLAY)=0;
        if (error) reg(SOUND_ERR)=1;
        event(8192);
    };
    unsigned batch=0;
    while (reg(PLAY) && samples >= due) {
        Addr p = 0x300000 + sequence;
        Word command = deviceWord(Actor::Clover,p+4);
        unsigned op=command&255, k=command>>8;
        Word arg=deviceWord(Actor::Clover,p+6);
        aramBusy+=2;
        if (++batch>128 || op>10 || (k>=4 && op!=9 && op!=10))
            return end(true);
        if (!op) return end(loopPC!=0);
        if (sequence>131056)
            return end(true);
        sequence+=8;
        if (op==4) reg(SEQ_TEMPO)=arg;
        else if (op==5) {
            if (!program(k,arg,false)) return end(true);
        } else if (op==6) {
            unsigned field=arg>>8;
            unsigned value=arg&255;
            if (field<X_COUNT) controls[k][field]=value;
            else {
                static constexpr Addr targets[]{V0_MIX,V0_PAN,V0_FILTER,V0_FILTER,V0_DRIVE,V0_FX_MIX};
                if (field<32 || field>=32+std::size(targets)) return end(true);
                auto &target=reg(targets[field-32]+48*k);
                if (field==35) target=(target&255) | (value<<8);
                else target=(target&0xff00) | value;
            }
        } else if (op==7) {
            if (loopPC || !arg) return end(true);
            loopPC=sequence;
            loopLeft=arg;
        } else if (op==8) {
            if (!loopPC) return end(true);
            if (--loopLeft) sequence=loopPC;
            else loopPC=0;
        } else {
            if (op==9 || op==10) {
                // k is a logical note ID. Displaced IDs cannot release newer notes.
                int choice=-1;
                for (int j=0;j<4;++j) {
                    if (reg(SEQ_RESERVE)&(1<<j)) continue;
                    if (allocation[j]==int(k)) { choice=j; break; }
                    if (op==10) continue;
                    auto active = [&](int i) { return voices[i].stage || (reg(V0_GATE+48*i)&1); };
                    if (choice<0 || (active(choice) && (!active(j) || age[j]<age[choice])))
                        choice=j;
                }
                if (choice<0) {
                    due+=nextDelay();
                    continue;
                }
                allocation[choice]=op==9 ? int(k) : -1;
                k=choice;
                op=op==9 ? 1 : 2;
            } else if (op!=3) allocation[k]=-1;
            Addr base=V0_GATE+48*k;
            Word config=reg(V0_FX+48*k);
            if (op!=2) {
                if (config&256) reg(V0_RATE+48*k)=arg;
                else reg(base+2)=reg(base+4)=arg;
            }
            if (op==1) age[k]=++noteSerial;
            if (op!=3) reg(base)=op | (config&256 ? (config&512 ? 28 : 20) : 0);
        }
        due+=nextDelay();
    }
}
namespace {
// Topology-preserving state-variable low pass. Signals retain eight fractional
// bits, coefficients are Q12. The damping floor bounds resonance at full scale.
int filterStage(int &z1, int &z2, int value, int cutoff, int resonance, int mode) {
    constexpr int unit = 4096;
    int g = cutoff * 16, k = 8192 - 30 * resonance;
    int denom = unit + g * (g + k) / unit;
    int band = int((std::int64_t(unit)*z1 + std::int64_t(g)*(value*256-z2))/denom);
    int low = z2 + int(std::int64_t(g)*band/unit);
    z1 = std::clamp(2*band-z1,-8388608,8388607);
    z2 = std::clamp(2*low-z2,-8388608,8388607);
    int out = mode==2 ? band : mode==3 ? value*256-low-int(std::int64_t(k)*band/unit) : low;
    return std::clamp(out/256,-2048,2047);
}

int filter(Machine::Voice &v, int value, int cutoff, int resonance, int mode) {
    if (!cutoff) return value;
    if (!resonance && !mode) {
        v.low += (value-v.low)*cutoff/256;
        return v.low;
    }
    int out=filterStage(v.bandState,v.lowState,value,cutoff,resonance,mode&3);
    if (mode&4) out=filterStage(v.band2,v.low2,out,cutoff,resonance,mode&3);
    return out;
}

void envelope(int &stage, Addr &level, Addr &elapsed, Addr initial,
              Word attack, Word decay, Word sustain, Word release) {
    auto ramp = [&](Addr from, Addr to, Addr duration, int next) {
        duration=std::max(1u,duration);
        elapsed=std::min(duration,elapsed+1);
        level=Addr((Tick(from)*(duration-elapsed)+Tick(to)*elapsed)/duration);
        if (elapsed==duration) {
            elapsed=0;
            stage=next;
        }
    };
    if (stage==1) ramp(0,2047,attack,2);
    else if (stage==2) ramp(2047,sustain&2047,decay,3);
    else if (stage==4) ramp(initial,0,release,0);
}

}

int Machine::processEffect(int voice, int input) {
    auto param = [&](Addr p) { return reg(p + 48 * voice); };
    auto &fx = effects[voice];
    int mode = param(V0_FX) & 255;
    Addr base = 2u * param(V0_FX_BASE);
    auto sizeOf = [&](int j) {
        unsigned words=controls[j][X_FX_WORDS];
        return words ? words : 4096u;
    };
    unsigned words=sizeOf(voice);
    if (mode != fx.mode || base != fx.base || words != fx.words) {

        fx = {};
        fx.mode = mode;
        fx.base = base;
        fx.words = words;
    }
    if (!mode)
        return input;
    if (mode > 4 || (mode < 4 && (base+2*words>131072 ||
        words < (mode==1 ? 16u : mode==2 ? 4096u : 1216u)))) {
        reg(SOUND_ERR) = 1;
        return input;
    }
    if (mode < 4) {
        // Reject aliases of another workspace or a configured sample bank.
        for (int j = 0; j < 4; ++j) {
            auto other = [&](Addr p) { return reg(p + j * 48); };
            int kind = other(V0_FX) & 255;
            Addr b = 2u * other(V0_FX_BASE);
            Addr first = pair(other(V0_START), other(V0_START_H));
            Addr end = pair(other(V0_END), other(V0_END_H));
            if ((voice != j && kind && kind < 4 && base < b+2*sizeOf(j) && b < base+2*words) ||
                (end > first && first < base+2*words && end > base) ||
                (reg(PLAY) && sequence < base+2*words && sequence+8 > base)) {
                reg(SOUND_ERR) = 1;
                return input;
            }
        }
    }
    int a = param(V0_FX_PARAMS) & 255, b = param(V0_FX_PARAMS) >> 8;
    int mix = param(V0_FX_MIX) & 255, extra = param(V0_FX_MIX) >> 8;
    auto clip = [](int x) { return std::clamp(x, -2048, 2047); };
    // Fixed subrings allow tap changes without addressing uninitialized history.
    auto tap = [&](unsigned start, unsigned size, unsigned delay) {
        ++aramBusy;
        unsigned slot = (fx.phase + size - delay) % size;
        return delay > fx.frames ? 0 : int(int16_t(deviceWord(Actor::Clover,0x300000+base+2*(start+slot))));
    };
    auto store = [&](unsigned start, unsigned size, int x) {
        ++aramBusy;
        Addr address=0x300000+base+2*(start+fx.phase%size);
        // DMA cannot change any tapped word until the exclusive burst
        // completes. Reads see the edge snapshot, writes commit in order.
        if (clockedSample) effectWrites.push_back({ticks+aramBusy-1,address,Word(clip(x))});
        else write(&mem[address],Word(clip(x)));
    };
    int wet = 0;
    if (mode == 1) {
        wet = tap(0,words,std::max(1u,words*(a+1)/256u));
        store(0,words,input + wet*b/256);
    } else if (mode == 2) {
        for (int i=0; i<2; ++i) {
            int echo = tap(i*1792,1792, 379+127*i+(4+i)*a);
            fx.damping[i] += (echo-fx.damping[i])*(256-extra)/256;
            store(i*1792,1792,input + fx.damping[i]*b/256);
            wet += echo/2;
        }
        int late = tap(3584,512,211);
        int diffused = late - wet/2;
        store(3584,512,wet + diffused/2);
        wet = diffused;
    } else {
        // Triangle LFO, 1..256 cycles per 2^20 frames.
        int phase = ((fx.phase * (a+1)) >> 9) & 2047;
        int lfo = 1024 - std::abs(phase-1024);
        if (mode == 3) {
            int delay = 192*256 + b*lfo/4;
            int first = tap(0,words,delay/256);
            int next = tap(0,words,delay/256+1);
            wet = first + (next-first)*(delay%256)/256;
            store(0,words,input);
        } else {
            int coef = 32 + b*lfo/1280;
            wet = clip(input + fx.feedback*extra/256);
            for (int &state : fx.stages) {
                int y = clip(state - wet*coef/256);
                state = wet + y*coef/256;
                wet = y;
            }
            fx.feedback = wet;
        }
    }
    ++fx.phase;
    fx.frames = std::min(fx.frames+1,words);
    return clip(input + (wet-input)*mix/255);
}

// Bilinear two-pole Butterworth at 22050 Hz. Q24 coefficients, Q16 signal.
// Signed 12-bit DAC. Keep four fractional bits in the 16-bit line output.
std::int16_t Machine::lineSample(unsigned channel, int dac) {
    struct Coeff { int b, a1, a2; };
    static constexpr Coeff table[] = {
        {9011694,14212637,5056923}, {}, {5616765,2732586,2957258},
        {7198847,8391752,3626420}, {11126816,20293373,7436674}
    };
    auto &s = line[channel];
    unsigned mode = reg(OUTPUT_MODE);
    if (mode >= std::size(table)) mode = 0;
    if (mode != s.mode) {
        s = {};
        s.mode = mode;
    }
    if (mode == 1) return dac * 16;
    auto [b,a1,a2] = table[mode];
    int x = dac * 4096; // Q12 history, same full-scale range as before.
    auto sum = std::int64_t(b)*(x+2*s.x1+s.x2) - std::int64_t(a1)*s.y1 - std::int64_t(a2)*s.y2;
    int y = int(sum / (1<<24));
    s.x2=s.x1; s.x1=x;
    s.y2=s.y1; s.y1=y;
    return std::clamp(y/256,-32768,32767);
}

void Machine::sample() {
    auto random = [&]() {
        noise ^= noise << 13;
        noise ^= noise >> 17;
        noise ^= noise << 5;
        return noise;
    };
    auto clip = [](int n) { return std::clamp(n, -2048, 2047); };
    auto wave = [&](Addr phase, int shape, int duty=128) {
        int x = phase >> 20;
        switch (shape) {
        case 0: {
            int t = x < 2048 ? x : 4096 - x;
            int a = t * (2048 - t);
            int y = int(std::int64_t(8192) * a / (5242880 - a));
            return x < 2048 ? clip(y) : -y;
        }
        case 1:
            return 2047 - 2 * std::abs(x - 2048);
        case 2:
            return x - 2048;
        case 3:
            return x < duty*16 ? 2047 : -2048;
        default:
            return int(random() & 4095) - 2048;
        }
    };
    sequenceTick();
    int l = 0, r = 0;
    for (int k = 0; k < 4; k++) {
        auto &v = voices[k];
        const auto &x=controls[k];
        auto param = [&](Addr p) -> Word & { return reg(p + 48 * k); };
        auto &gate = param(V0_GATE);
        if (gate & 1) {
            v = Voice{};
            v.stage = v.fStage = 1;
            v.position = pair(param(V0_START), param(V0_START_H));
        }
        if ((gate & 2) && (v.stage || !(gate & 4))) {
            v.stage = v.fStage = 4;
            v.fElapsed=0;
            v.fInitial=v.fLevel;
            v.elapsed = 0;
            v.initial = v.level;
        }
        gate &= ~3;
        int signal = 0;
        if (v.stage) {
            bool finished = false;
            envelope(v.fStage,v.fLevel,v.fElapsed,v.fInitial,x[X_F_ATTACK],x[X_F_DECAY],
                     x[X_F_SUSTAIN],x[X_F_RELEASE]);
            int modulation=0;
            if (x[X_LFO_TARGET] && x[X_LFO_RATE] && x[X_LFO_DEPTH]) {
                modulation=wave(v.lfoPhase,x[X_LFO_WAVE]&3)*int(x[X_LFO_DEPTH]&255)/2048;
                v.lfoPhase+=Addr((Tick(x[X_LFO_RATE])<<32)/2205000);
            }
            auto mod=[&](int target) { return x[X_LFO_TARGET]==target ? modulation : 0; };
            auto tuned=[&](Word f, Word ratio) {
                return std::min<Tick>(65535,Tick(f)*ratio*(512+mod(1))/(4096*512));
            };
            int value = 0;
            if (gate & 4) {
                Addr end = pair(param(V0_END), param(V0_END_H)),
                     loop = pair(param(V0_LOOP), param(V0_LOOP_H));
                if (end > 131072 || v.position >= end || ((gate & 8) && loop >= end)) {
                    reg(SOUND_ERR) = 1;
                    v.stage = 0;
                    event(8192);
                    continue;
                }
                auto pcm = [&](Addr p) { ++aramBusy; return int(std::int8_t(deviceByte(Actor::Clover,0x300000 + p))) * 16; };
                value = pcm(v.position);
                if (gate & 16) {
                    int b = pcm(v.position + 1 < end ? v.position + 1 : gate & 8 ? loop : v.position);
                    value += (b - value) * int(v.a) / 4096;
                }
                v.a += tuned(param(V0_RATE),4096);
                v.position += v.a >> 12;
                v.a &= 4095;
                if (v.position >= end) {
                    if (gate & 8)
                        v.position = loop + (v.position - end) % (end - loop);
                    else {
                        finished = true;
                        event(8192);
                    }
                }
            } else {
                auto advance = [](Word freq) { return Addr((Tick(freq) << 32) / (22050 * 16)); };
                Addr old = v.a;
                v.a += advance(tuned(param(V0_FREQ_A),x[X_TUNE_A]));
                v.b += advance(tuned(param(V0_FREQ_B),x[X_TUNE_B]));
                if (((gate & 64) || (x[X_SYNTH]&2)) && v.a < old) v.b=0;
                auto oscillator=[&](Addr phase,int shape,Word width,Word gain) {
                    int duty=std::clamp(int(width)+mod(2),1,255);
                    return wave(phase,shape,duty)*int(gain&255)/255;
                };
                int a=oscillator(v.a,param(V0_WAVES)&15,x[X_PW_A],x[X_GAIN_A]);
                int b=oscillator(v.b,param(V0_WAVES)>>4&15,x[X_PW_B],x[X_GAIN_B]);
                int mix=param(V0_MIX)&255;
                value=clip(((gate&32)||(x[X_SYNTH]&1)) ? a*b/2048 : (a*(255-mix)+b*mix)/255);
            }
            int cutoff=(param(V0_FILTER)&255)+int(v.fLevel)*std::int16_t(x[X_F_DEPTH])/2047+mod(3);
            value=filter(v,value,std::clamp(cutoff,0,255),param(V0_FILTER)>>8,x[X_FILTER_MODE]);
            envelope(v.stage,v.level,v.elapsed,v.initial,param(V0_ATTACK),param(V0_DECAY),
                     param(V0_SUSTAIN),param(V0_RELEASE));
            int drive = param(V0_DRIVE) & 255;
            value = value * int(v.level) / 2048;
            if (x[X_LFO_TARGET]==4 && x[X_LFO_RATE])
                value = value*(512-int(x[X_LFO_DEPTH]&255)+mod(4))/512;
            value = value*(16+drive)/16;
            if (x[X_SYNTH]&4)
                value = value*2048/(2048+std::abs(value));
            value = clip(value);
            int crush = param(V0_CRUSH), bits = std::min(11, crush & 15);
            if (samples % (1 + (crush >> 8)) == 0)
                v.hold = (value >> bits) * (1 << bits);
            signal = v.hold;
            if (finished)
                v.stage = 0;
        }
        signal = processEffect(k, signal);
        int pan = param(V0_PAN) & 255;
        l += signal * (255 - pan) / 255;
        r += signal * pan / 255;
    }
    unsigned channel = 0;
    int gain = reg(MASTER) & 255;
    for (int n : {l, r}) {
        // Preserve the noise oscillator timeline formerly shared with dither.
        random();
        random();
        int dac = clip(n * gain / 510);
        if (audio.size() >= 88200)
            audio.pop_front();
        audio.push_back(lineSample(channel++, dac));
    }
}
} // namespace fm
