#include "machine.hpp"
#include <fstream>
#include <iostream>
using namespace fm;
Machine m;
bool solo=false;
std::string prefix="prism3d/";
int state(int offset) { return read(&m.mem[RAM + offset]); }
void require(bool ok, const char *why) {
    if (!ok) {
        std::cerr << why << " tick " << m.ticks << " scene " << state(48) << " age " << state(50)
                  << " serial " << state(52) << " video " << m.reg(VIDEO_ERR) << " audio "
                  << m.reg(SOUND_ERR) << " gpu " << m.reg(GPU) << std::hex;
        for (auto &cpu : m.cpu) {
            std::cerr << "\npc " << cpu.pc << " fault " << cpu.fault;
            for (auto x : cpu.r) std::cerr << " " << x;
        }
        std::cerr << std::endl;
        exit(1);
    }
}
uint32_t capture(int scene) {
    std::ofstream f(prefix+"scene"+std::to_string(scene)+".ppm",std::ios::binary);
    f << "P6\n640 400\n255\n";
    uint32_t hash=2166136261u;
    for(auto p:m.video.frame) {
        hash=(hash^p)*16777619u;
        f.put((p>>11)*255/31);
        f.put((p>>5&63)*255/63);
        f.put((p&31)*255/31);
    }
    return hash;
}
void frames(int count) {
    while(count--) {
        m.run(400000);
        require(!m.cpu[0].fault && !m.cpu[1].fault && !m.reg(VIDEO_ERR) && !m.reg(SOUND_ERR)
                && !m.reg(DISK_ERR) && m.reg(GPU)!=4 && (solo || m.cpu[1].stage!=Stopped),"device failure");
        for(auto &d:m.dma) require(!d.error,"DMA failure");
    }
}
void key(int code) {
    m.schedule({Input::Key,m.ticks,code,1});
    m.schedule({Input::Key,m.ticks+400000,code,0});
    frames(20);
}
int main(int argc,char** argv) {
    bool full=false;
    for(int i=1;i<argc;i++) {
        if(std::string(argv[i])=="--single") solo=true;
        if(std::string(argv[i])=="--full") full=true;
    }
    if(solo) prefix="prism3d-single/";
    m.load(file("furyos.bin"));
    m.mount(file(solo?"Prism3D-single.f32":"Prism3D.f32"),true);
    m.run(100000000);

    for(int i=0;i<8;i++) {
        frames(30);
        require(state(48)==i && m.reg(PLAY),"timeline");
        require(m.video.mode==((!i || i==7)?4:1),"video mode");
        require(m.reg(SPRITE_COUNT)==(i==3 || i==4),"sprite ownership");
        require(m.reg(TILE_COUNT)==(i==4),"tile ownership");
        require(m.reg(RASTER_SLOTS)==((!i || i==4 || i==7)?2:0),"raster ownership");
        if(i==4) {
            auto rows=&m.mem[0x200000+m.reg(RASTER)];
            for(int y=0;y<200;y++)
                require(std::equal(rows+16*y,rows+16*y+8,rows+16*y+8),"line doubling");
        }
        if(i==5 || i==6) {
            auto lut=file(prefix+(i==5?"LIGHT.LUT":"MEAN.LUT"));
            require(std::equal(lut.begin(),lut.end(),m.mem.begin()+0x320000),"LUT DMA");
        }
        auto hash=capture(i);
        std::array<Machine::BusProfile,10> counters{};
        m.profile=&counters;
        auto start=m.ticks,worker=m.cpu[1].retired,host=m.cpu[0].retired;
        int flips=0,front=m.reg(FRONT_H),peak=0,words=0;
        do {
            frames(1);
            if(front!=m.reg(FRONT_H)) {
                front=m.reg(FRONT_H);
                flips++;
                words+=m.reg(WORDS);
            }
            for(auto x:m.audio) peak=std::max(peak,std::abs(int(x)));
            m.audio.clear();
        } while(state(48)==i && m.ticks-start<(full?530000000:24000000));
        m.profile=nullptr;
        std::cout<<i<<" "<<start<<" "<<std::hex<<hash<<std::dec<<" fps "<<flips*24000000./(m.ticks-start)
                 <<" words "<<words/std::max(1,flips)<<" MIPS "<<(m.cpu[0].retired-host)*24./(m.ticks-start)
                 <<" "<<(m.cpu[1].retired-worker)*24./(m.ticks-start)<<" VRAM grants "<<counters[2].grants<<" peak "<<peak<<std::endl;
        require(peak>500 && peak<32752 && flips>=8,"stalled");
        if(!full) key(335);
    }
    frames(20);
    require(state(48)==0,"loop");
    key(336);
    require(state(48)==7,"previous");
    key(32);
    int serial=state(52);
    frames(10);
    require(state(54) && state(52)==serial,"pause");
    key(13);
    require(!state(54) && state(52)>serial,"resume");
    key(72);
    require(state(64)==1,"HUD");
    key(27);
    require(!state(48),"escape");
}
