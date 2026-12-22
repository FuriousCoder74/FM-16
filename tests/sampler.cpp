#include "machine.hpp"
#include <fstream>
#include "empty_disk.hpp"
#include <iostream>
using namespace fm;
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << " failed " #x "\n"; return 1; } } while (0)

int main() {
    Machine m;
    m.load(file("furyos.bin"));
    auto disk = file("CloverSampler.f32");
    CHECK(m.mount(disk,false));
    m.attach(0,true);
    m.run(75000000);
    auto press = [&](Word key) {
        m.key(key,true); m.run(400000);
        m.key(key,false); m.run(400000);
    };
    press('R');
    CHECK(!m.dma[3].busy() && !m.cpu[0].fault);
    m.installSampler(3);
    m.run(900000);
    CHECK(m.samplers[3].mode==Machine::Sampler::Monitor);
    m.feedSampler(3,std::vector<Byte>(1200,128));
    m.run(1600000);
    CHECK(m.video.palette[47]==0xfc11 && m.video.palette[8]==0xfc11);
    CHECK(!m.dma[3].busy() && !m.samplers[3].overflow && m.links[3].size()==256);
    CHECK(m.mem[0x110000]==0 && m.mem[0x300000]==0);
    press('M');
    CHECK(m.samplers[3].mode==Machine::Sampler::Off);
    press('M');
    CHECK(m.samplers[3].mode==Machine::Sampler::Monitor);
    press('R');
    CHECK(m.samplers[3].mode==Machine::Sampler::Record && m.dma[3].busy() && m.dma[3].left==44100);
    // Supply a deterministic asymmetric signal in short host-sized buffers.
    std::vector<Byte> pcm(44100);
    for (unsigned i=0;i<pcm.size();++i) {
        int level = (i/1470%5+1)*20;
        pcm[i] = Byte((int(i%100)-50)*level/50);
    }
    for (size_t i=0; i<pcm.size(); i+=441) {
        m.feedSampler(3,std::span(pcm).subspan(i,441));
        m.run(480000);
    }
    m.run(9000000);
    auto matches = [&] { return std::equal(pcm.begin(),pcm.end(),m.mem.begin()+0x300000); };
    CHECK(!m.cpu[0].fault && !m.dma[3].busy() && m.samplers[3].mode==Machine::Sampler::Monitor);
    CHECK(matches() && !m.dma[3].error && !m.dma[2].error);
    std::ofstream out("sampler.ppm",std::ios::binary);
    out << "P6\n640 400\n255\n";
    for (auto pixel:m.video.frame) {
        out.put(char((pixel>>11)*255/31));
        out.put(char(((pixel>>5)&63)*255/63));
        out.put(char((pixel&31)*255/31));
    }
    m.audio.clear();
    press('P');
    CHECK(m.voices[0].stage && m.voices[0].position>100 && !m.reg(SOUND_ERR));
    CHECK(std::any_of(m.audio.end()-500,m.audio.end(),[](auto x){return std::abs(x)>500;}));
    auto head=[&]{return read(m.mem.data()+0x240002);};
    auto first=head();
    CHECK(m.reg(SPRITE_COUNT)==2 && first>=58 && first<70);
    m.run(12000000);
    CHECK(head()>first+120 && head()<first+140 && !m.reg(VIDEO_ERR));
    CHECK(read(m.mem.data()+0x240012)==head());
    // The sprite can be one refresh ahead of the displayed frame.
    bool visible=false;
    for(int x=head()-6;x<=head()+1;++x)
        visible |= m.video.frame[104*640+x]==0x9517 && m.video.frame[199*640+x]==0x9517;
    CHECK(visible && m.samplers[3].mode==Machine::Sampler::Monitor);
    press('P');
    CHECK(head()<70 && m.voices[0].position<800);
    press(32);
    CHECK(!m.reg(SPRITE_COUNT) && !m.voices[0].stage && matches());
    press('R');
    m.feedSampler(3,std::array<Byte,4>{1,2,3,4});
    m.run(10000);
    CHECK(m.dma[3].left==44096);
    press(27);
    CHECK(m.samplers[3].mode==Machine::Sampler::Monitor && !m.dma[3].busy() && matches());
    press('R');
    CHECK(m.dma[3].busy());
    m.attach(3,false);
    m.run(500000);
    CHECK(m.dma[3].error==3 && !m.cpu[0].fault && matches());
    // Read-only boot media stays untouched. Swap without rebooting.
    press('S');
    CHECK(!m.disk.dirty && m.disk.image==disk && !read(&m.mem[0x100014]));
    std::vector<Byte> blank(diskBytes);
    std::copy_n(emptyDiskPrefix,sizeof(emptyDiskPrefix),blank.begin());
    CHECK(m.mount(blank,true));
    auto type=[&](std::string keys){ for (char c:keys) press(c); };
    type("SNO");
    press(27);
    CHECK(!m.disk.dirty);
    type("SSWAP");
    CHECK(m.mount(blank,true));
    press(13);
    m.run(1000000);
    CHECK(!m.disk.dirty && matches());
    type("STAKE123X");
    press(8);
    type("4\r");
    m.run(30000000);
    CHECK(!m.cpu[0].fault && m.disk.dirty && m.reg(DISK_STATUS)==2);
    auto entry=m.disk.image.data()+68*512;
    CHECK(std::string(entry,entry+12)=="TAKE1234.PCM");
    CHECK(read(entry+16)==44100 && read(entry+14)==35);
    CHECK(std::equal(pcm.begin(),pcm.end(),m.disk.image.begin()+200*512));
    auto firstSave=m.disk.image;
    // Trim the two ends without changing the take. Preview and reset.
    press('W'); press('A'); press('P');
    CHECK(m.reg(V0_START)==252 && m.reg(V0_END)==43848);
    CHECK(m.video.palette[64]==0x21aa && m.video.palette[65]==0xfe86);
    press('V'); m.run(15000000);
    CHECK(m.mem[0x300000+252]==pcm[43847] && m.mem[0x300000+43847]==pcm[252]);
    CHECK(m.mem[0x300000+251]==pcm[251] && m.mem[0x300000+43848]==pcm[43848]);
    press('V'); m.run(15000000);
    press('U'); press('P');
    CHECK(m.reg(V0_START)==0 && m.reg(V0_END)==44100 && matches());

    // A partial DMA is committed on Space. Preview FIFO data must stay out.
    m.installSampler(2);
    m.run(800000);
    m.feedSampler(2,std::vector<Byte>(500,119));
    m.run(800000);
    press('R');
    CHECK(m.samplers[2].mode==Machine::Sampler::Record);
    m.feedSampler(2,std::span(pcm).first(11026));
    m.run(12500000);
    CHECK(m.dma[3].left==33074);
    press(32);
    m.run(9000000);
    CHECK(!m.dma[3].busy() && m.samplers[2].mode==Machine::Sampler::Monitor);
    press('W'); press('A'); press('P');
    CHECK(m.reg(V0_START)==252 && m.reg(V0_END)==10774);
    type("STAKE1234\r");
    m.run(8000000);
    CHECK(m.disk.image==firstSave);
    type("SKICK\r");
    m.run(15000000);
    CHECK(!m.cpu[0].fault && m.reg(DISK_STATUS)==2);
    entry=m.disk.image.data()+68*512+32;
    CHECK(std::string(entry,entry+8)=="KICK.PCM" && read(entry+16)==10522);
    CHECK(read(entry+14)==57);
    CHECK(std::equal(pcm.begin()+252,pcm.begin()+10774,m.disk.image.begin()+288*512));
    CHECK(std::equal(pcm.begin(),pcm.end(),m.disk.image.begin()+200*512));
    // Legacy boot images still restore a padded selection and TAKE.LEN.
    auto slot=disk.begin()+200*512;
    std::copy(pcm.begin()+252,pcm.begin()+10774,slot);
    write(&disk[788*512],10522);
    Machine boot;
    boot.load(file("furyos.bin"));
    CHECK(boot.mount(disk,false));
    boot.run(75000000);
    CHECK(std::equal(slot,slot+44100,boot.mem.begin()+0x300000));
    boot.key('P',true);
    boot.run(600000);
    CHECK(boot.reg(V0_START)==0 && boot.reg(V0_END)==10522);
    CHECK(!boot.cpu[0].fault && !boot.disk.dirty);
    boot.key('P',false);
    boot.run(13000000);
    CHECK(!boot.reg(SPRITE_COUNT) && !boot.voices[0].stage && !boot.reg(SOUND_ERR));

    // Exercise PIO, half-word timing, RX-only endpoint and FIFO overrun.
    boot.installSampler(1);
    Word value=1;
    CHECK(boot.access(0,L1_CTRL,true,value));
    CHECK(!boot.endpoint(L1_OUT,true,value,false));
    boot.feedSampler(1,std::array<Byte,2>{0x80,0x7f});
    boot.sampleInputs();
    CHECK(!boot.ready(L1_IN,false));
    boot.sampleInputs();
    CHECK(boot.access(0,L1_IN,false,value) && value==0x7f80);
    boot.feedSampler(1,std::vector<Byte>(514,0));
    for (int i=0;i<514;++i) boot.sampleInputs();
    CHECK(boot.access(0,L1_STATUS,false,value) && value==0xc100);
}
