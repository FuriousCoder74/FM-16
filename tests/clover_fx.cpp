#include "machine.hpp"
#include <iostream>
using namespace fm;
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << " failed " #x "\n"; return 1; } } while (0)

int main() {
    Machine m;
    auto sample = [&] { m.sample(); ++m.samples; };
    m.reg(OUTPUT_MODE)=1;
    m.reg(MASTER) = 255;
    // The four additional words are accessible through the actual MMIO decoder.
    for (Addr p = V0_FX; p <= V3_FX_BASE; p += 48) {
        for (Addr field = p; field <= p+6; field+=2) {
            Word v = 123;
            CHECK(m.access(0,field,true,v));
            v = 0;
            CHECK(m.access(0,field,false,v) && v==123);
            m.reg(field) = 0;
        }
    }
    m.reg(V0_FX_BASE) = 61440;
    m.reg(V0_FX) = 1;
    m.reg(V0_FX_PARAMS) = 128<<8;
    m.reg(V0_FX_MIX) = 255;
    // Single PCM frame, delayed 16 frames with a half-gain echo after note end.
    m.mem[0x300000] = 120;
    m.reg(V0_GATE) = 21;
    m.reg(V0_RATE) = 4096;
    m.reg(V0_END) = 1;
    sample();
    CHECK(!m.voices[0].stage);
    m.reg(V0_GATE) = 22;
    for (int i=1;i<=32;++i) {
        sample();
        int left=m.audio[2*i]/256;
        if (i==16) CHECK(left>=59 && left<=61);
        else if (i==32) CHECK(left>=29 && left<=31);
        else CHECK(std::abs(left)<=1);
    }
    CHECK(!m.reg(SOUND_ERR));
    m.reg(V0_END)=0;
    for (Word mode=1;mode<=4;++mode) {
        m.effects[0]={};
        m.reg(V0_FX)=mode;
        m.reg(V0_FX_PARAMS)=0xffff;
        m.reg(V0_FX_MIX)=0x80ff;
        std::fill_n(m.mem.begin()+0x300000,131074,0x55);
        int peak=0;
        for (int i=0;i<9000;++i) {
            int signal=m.processEffect(0,i==0 ? 2047 : 0);
            CHECK(signal>=-2048 && signal<=2047);
            if (i) peak=std::max(peak,std::abs(signal));
        }
        CHECK(peak>10 && !m.reg(SOUND_ERR));
        auto first=m.mem.begin()+0x300000;
        CHECK(std::all_of(first,first+(mode==4?131072:122880),[](Byte b){return b==0x55;}));
        CHECK(m.mem[0x320000]==0x55);
        Machine copy=m;
        for (int i=0;i<5000;++i)
            CHECK(copy.processEffect(0,i%2048)==m.processEffect(0,i%2048));
    }
    m.reg(V0_FX)=1;
    m.reg(V0_FX_BASE)=61441;
    CHECK(m.processEffect(0,321)==321 && m.reg(SOUND_ERR));
    m.reg(SOUND_ERR)=0;
    m.reg(V0_FX_BASE)=61440;
    m.reg(V1_FX)=3;
    m.reg(V1_FX_BASE)=61439;
    CHECK(m.processEffect(0,321)==321 && m.reg(SOUND_ERR));
    m.reg(V1_FX)=0;
    m.reg(SOUND_ERR)=0;
    m.reg(V1_END_H)=2;
    CHECK(m.processEffect(0,321)==321 && m.reg(SOUND_ERR));
    m.reg(V0_FX)=0;
    m.reg(SOUND_ERR)=0;
    m.reg(V0_GATE)=1;
    m.reg(V0_FREQ_A)=60000;
    m.reg(V0_WAVES)=3;
    m.reg(V0_SUSTAIN)=2047;
    for (int i=0;i<200000;++i) {
        m.reg(V0_FILTER)=0xff00 | (1+(i/200)%255);
        sample();
        CHECK(std::abs(m.voices[0].lowState)<8388608);
        CHECK(std::abs(m.voices[0].bandState)<8388608);
    }
    CHECK(!m.reg(SOUND_ERR));
}
