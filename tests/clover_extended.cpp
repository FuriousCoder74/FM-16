#include "machine.hpp"
#include <iostream>
using namespace fm;
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << " failed " #x "\n"; return 1; } } while (0)

int main() {
    Machine m;
    m.load(file("furyos.bin"));
    CHECK(m.mount(file("CloverScore.f32"),false));
    auto until=[&](Tick frames) { m.run((frames*24000000+22049)/22050-m.ticks); };
    until(60001);
    CHECK(!m.cpu[0].fault && m.cpu[0].pc<0x40000 && m.programs[127].valid && !m.reg(SOUND_ERR));
    CHECK(m.controls[1][X_PW_A]==63 && m.controls[2][X_PW_A]==180);
    CHECK(m.reg(V0_FREQ_A)==2000 && m.reg(V1_FREQ_A)==3000 && m.reg(V2_FREQ_A)==4000);
    CHECK(m.reg(V3_FREQ_A)==1234 && m.reg(SEQ_RESERVE)==8 && m.reg(SEQ_TEMPO)==512);
    until(60500);
    CHECK(m.reg(V0_FREQ_A)==2000);
    until(60501);
    CHECK(m.reg(V0_FREQ_A)==5000 && m.voices[0].stage && m.allocation[0]==4);
    until(61001);
    CHECK(!m.voices[0].stage && !m.voices[1].stage && !m.voices[2].stage);
    until(61051);
    CHECK(m.reg(V0_FREQ_A)==2000 && m.reg(PLAY));
    until(62101);
    CHECK(!m.reg(PLAY) && !m.reg(SOUND_ERR) && m.reg(V3_FREQ_A)==1234);
    until(63000);
    CHECK(std::all_of(m.audio.end()-1024,m.audio.end(),[](auto n){return n==0;}));

    // Bypass must transmit all 4096 DAC codes, including quiet signals.
    m.reg(OUTPUT_MODE)=1;
    for (int dac=-2048;dac<=2047;++dac)
        CHECK(m.lineSample(0,dac)==dac*16);
    for (int mode=0;mode<=4;++mode) {
        m.reg(OUTPUT_MODE)=mode;
        for (int i=0;i<200;++i) {
            int dac=i%2 ? -1760 : 1760;
            int out=m.lineSample(0,dac);
            CHECK(m.lineSample(1,0)==0);
            if (mode==1) CHECK(out==dac*16);
            else if (i>=150) CHECK(std::abs(out)<=1);
        }
        for (int i=0;i<200;++i) m.lineSample(0,0);
        CHECK(m.lineSample(0,0)==0);
    }
    // The sample edge and four subsequent ARAM slots belong to Clover.
    // A concurrent DMA read must wait for both PCM taps and both delay accesses.
    Machine bus;
    bus.reg(V0_GATE)=1|4|16;
    bus.reg(V0_END)=100;
    bus.reg(V0_RATE)=4096;
    bus.reg(V0_FX)=1;
    bus.reg(V0_FX_BASE)=4096;
    bus.reg(D0_SRC+2)=0x30;
    bus.reg(D0_SRC+6)=0x10;
    bus.reg(D0_SRC+8)=2;
    bus.mem[0x300000]=73;
    bus.start(0);
    bus.phase=24000000-22050;
    bus.run(1);
    CHECK(bus.aramBusy==4 && bus.voices[0].position==1);
    CHECK(bus.effectWrites.size()==1);
    bus.run(3);
    CHECK(bus.effectWrites.size()==1);
    bus.run(1);
    CHECK(bus.effectWrites.empty());
    CHECK(!bus.aramBusy && bus.dma[0].unread==2);
    bus.run(2);
    CHECK(bus.mem[0x100000]==73 && !bus.reg(SOUND_ERR));

    Machine t;
    auto &x=t.controls[0];
    auto &v=t.voices[0];
    auto step=[&] { t.sample(); ++t.samples; };
    t.reg(V0_GATE)=1;
    t.reg(V0_FREQ_A)=t.reg(V0_FREQ_B)=3528;
    t.reg(V0_WAVES)=3;
    t.reg(V0_SUSTAIN)=2047;
    x[X_TUNE_B]=2048;
    x[X_PW_A]=64;
    int positive=0;
    for (int i=0;i<100;++i) {
        step();
        positive+=v.hold>0;
        if (!i) CHECK(v.a/2==v.b);
    }
    CHECK(positive==25);
    x[X_GAIN_A]=0;
    step();
    CHECK(v.hold==0);
    x[X_GAIN_A]=255;
    x[X_SYNTH]=4;
    step();
    CHECK(v.hold>900 && v.hold<1100);
    x[X_SYNTH]=0;
    x[X_LFO_TARGET]=1; x[X_LFO_DEPTH]=64; x[X_LFO_RATE]=500; x[X_LFO_WAVE]=3;
    auto before=v.a;
    step();
    CHECK(v.a-before>42949672);
    x[X_F_ATTACK]=8; x[X_F_DECAY]=4; x[X_F_SUSTAIN]=500; x[X_F_RELEASE]=3;
    x[X_F_DEPTH]=90;
    t.reg(V0_GATE)=1;
    for (int i=0;i<12;++i) step();
    CHECK(v.fStage==3 && v.fLevel==500);
    t.reg(V0_GATE)=2;
    t.reg(V0_RELEASE)=8;
    for (int i=0;i<3;++i) step();
    CHECK(!v.fLevel && !v.fStage);
    std::array<int,8> signatures{};
    for (int mode=1;mode<=7;++mode) {
        t.reg(V0_GATE)=1;
        t.reg(V0_FILTER)=0xff60;
        x[X_FILTER_MODE]=mode;
        for (int i=0;i<1000;++i) {
            step();
            CHECK(v.hold>=-2048 && v.hold<=2047);
            signatures[mode]+=std::abs(v.hold);
        }
    }
    CHECK(signatures[1]!=signatures[2] && signatures[2]!=signatures[3]);
    CHECK(signatures[1]!=signatures[5] && signatures[2]!=signatures[6] && signatures[3]!=signatures[7]);
    t.reg(V0_FX)=1; t.reg(V0_FX_PARAMS)=255; t.reg(V0_FX_MIX)=255;
    t.reg(V0_FX_BASE)=65536-64;
    x[X_FX_WORDS]=64;
    t.mem[0x31ff7f]=t.mem[0x320000]=42;
    for (int i=0;i<=64;++i)
        CHECK(t.processEffect(0,i==0 ? 1800 : 0)==(i==64 ? 1800 : 0));
    CHECK(!t.reg(SOUND_ERR) && t.mem[0x31ff7f]==42 && t.mem[0x320000]==42);
    t.reg(V0_FX_BASE)++;
    CHECK(t.processEffect(0,7)==7 && t.reg(SOUND_ERR));
}
