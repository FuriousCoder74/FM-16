#include "machine.hpp"
#include <iostream>
using namespace fm;

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << " failed " #x "\n"; return 1; } } while (0)

int main() {
    const auto rom = file("furyos.bin"), disk = file("CloverTracker.f32");
    constexpr Addr state = 0x100000, song = state + 512, sector = 200 * 512;
    Machine m;
    m.load(rom);
    CHECK(m.mount(disk, true));
    m.run(64000000);
    auto value = [&](Addr offset) { return read(&m.mem[state+offset]); };
    auto press = [&](Word k) {
        m.key(k, true);
        m.run(600000);
        m.key(k, false);
        m.run(600000);
    };
    auto unchanged = [&] {
        return std::equal(disk.begin()+sector, disk.begin()+sector+1536, m.mem.begin()+song);
    };
    CHECK(!m.unlocked && !m.cpu[0].fault && m.reg(LBA)==204 && unchanged());
    CHECK(m.video.mode==4 && m.video.palette[32]==m.video.palette[2]);
    CHECK(value(0)==0 && value(8)==0 && value(6)==4);
    m.audio.clear();
    m.key('N',true);
    m.run(13000000); // includes hardware key repeat
    CHECK(m.voices[0].stage==3 && m.reg(V0_FREQ_A)==7040 && m.reg(V0_FREQ_B)==7040);
    CHECK(m.reg(V0_WAVES)==0x31 && m.reg(V0_MIX)==55);
    CHECK(*std::max_element(m.audio.begin(),m.audio.end())>8 && unchanged());
    CHECK(m.video.palette[16+9]==m.video.palette[2]);
    press('T');
    CHECK(m.reg(V0_WAVES)==0x32 && m.voices[0].stage==3);
    m.key('N',false);
    m.run(200000);
    CHECK(m.voices[0].stage==4);
    m.run(1500000);
    CHECK(!m.voices[0].stage && !value(0) && !m.disk.dirty);
    press('R');
    CHECK(unchanged());
    m.mouse(222,316,1); // C sharp, above the two white keys
    m.run(600000);
    CHECK(m.reg(V0_FREQ_A)==4435 && value(12)==512 && unchanged());
    m.mouse(0,0,0);
    m.run(600000);
    CHECK(!value(12));
    press(9);
    m.key('Z',true);
    m.run(14500000);
    CHECK(value(0)==1 && m.mem[song+8]==60 && m.reg(V0_FREQ_A)==4186);
    m.key('X',true);
    m.run(700000);
    m.key('Z',false);
    m.run(500000);
    CHECK(value(0)==2 && m.mem[song+12]==62 && value(12)=='X');
    m.key('X',false);
    m.run(700000);
    press('L');
    press('L');
    CHECK(value(0)==4 && m.mem[song+16]==1 && m.mem[song+20]==1);
    press(8);
    m.mouse(90-m.reg(MX),270-m.reg(MY),1); // last row, channel one
    m.run(600000);
    m.mouse(0,0,0);
    m.run(600000);
    CHECK(value(0)==15);
    press('N');
    press('2');
    CHECK(value(4)==1 && value(0)==0 && m.mem[song+68]==69);
    press('L');
    CHECK(m.mem[song+68]==69 && m.mem[song+72]==1);
    press('1');
    press(335);
    press('T');
    CHECK(value(2)==1 && m.reg(V1_WAVES)==0x22);
    press('P');
    CHECK(value(516)==117);
    press('K');
    CHECK(m.disk.dirty && m.reg(DISK_STATUS)==2 && !m.cpu[0].fault);
    CHECK(std::equal(m.mem.begin()+song, m.mem.begin()+song+1536, m.disk.image.begin()+sector));
    CHECK(std::equal(disk.begin(),disk.begin()+sector,m.disk.image.begin()));
    CHECK(std::equal(disk.begin()+sector+1536,disk.end(),m.disk.image.begin()+sector+1536));
    CHECK(!m.reg(VIDEO_ERR) && !m.reg(SOUND_ERR) && !m.reg(D0_ERR) && !m.reg(D1_ERR));

    Machine boot;
    boot.load(rom);
    CHECK(boot.mount(m.disk.image, false));
    boot.run(64000000);
    CHECK(std::equal(m.mem.begin()+song,m.mem.begin()+song+1536,boot.mem.begin()+song));
    boot.key(13,true);
    boot.run(1400000);
    CHECK(boot.reg(V0_FREQ_A)==4186 && boot.reg(V1_WAVES)==0x22 && boot.voices[1].stage);
    boot.key(13,false);
    boot.run(3000000);
    CHECK(boot.reg(V0_FREQ_A)==4699);
    boot.run(3000000); // 7.4M ticks, first tie. A retrigger would still be decaying.
    CHECK(boot.reg(V0_FREQ_A)==4699 && boot.voices[0].stage==3);
    boot.run(3700000); // 11.1M, final tie before its 69% gate
    CHECK(boot.voices[0].stage==3);
    boot.run(800000);
    CHECK(boot.voices[0].stage==4);
    boot.run(38600000); // 50.5M, first row of the next pattern
    CHECK(boot.reg(V0_FREQ_A)==7040 && boot.voices[0].stage==3);
    boot.run(1600000);
    CHECK(boot.voices[0].stage==4);
    CHECK(read(&boot.mem[state+4])==1 && !boot.cpu[0].fault);
    boot.key('K',true);
    boot.run(2000000);
    CHECK(!boot.disk.dirty && boot.reg(LBA)==204 && !read(&boot.mem[state+16]));
    boot.key('K',false);
    CHECK(boot.mount(disk,true));
    boot.run(500000);
    boot.key('K',true);
    boot.run(2000000);
    CHECK(!boot.disk.dirty && boot.disk.image==disk);

    Machine invalid;
    invalid.load(rom);
    CHECK(invalid.mount(disk,true));
    invalid.disk.image[sector+8]=96;
    invalid.run(64000000);
    CHECK(invalid.cpu[0].r[7]==0xdead && !invalid.disk.dirty);
}
