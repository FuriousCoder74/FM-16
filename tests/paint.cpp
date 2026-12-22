#include "machine.hpp"
#include <iostream>
using namespace fm;
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << " failed " #x " pc " << std::hex << m.cpu[0].pc << " fault " << m.cpu[0].fault << " mode " << m.video.mode << " reg " << m.reg(DISK_STATUS) << "\n"; return 1; } } while (0)
int main(){
    Machine m;
    m.load(file("furyos.bin"));
    CHECK(m.mount(file("PrismPaint.f32"),true));
    m.run(85000000);
    auto key=[&](Word k, Tick delay=2000000){
        m.key(k,true); m.run(delay);
        m.key(k,false); m.run(600000);
    };
    auto mouse=[&](int x,int y,Word buttons){
        m.mouse(2*x-m.reg(MX),2*y-m.reg(MY),buttons);
        m.run(1300000);
    };
    CHECK(m.video.mode==1 && !m.cpu[0].fault);
    constexpr int paper=0x100400,screen=0x200000;
    auto orig=m.mem[paper];
    CHECK(m.mem[screen]==orig);
    mouse(0,0,1);
    mouse(100,50,1);
    mouse(100,50,0);
    CHECK(m.mem[paper+320*25+50]==7 && m.mem[screen+320*25+50]==7);
    key('U');
    CHECK(m.mem[screen]==orig);
    key('C',5000000);
    CHECK(m.mem[paper+63999]==7);
    key(' ');
    mouse(25,15,1); mouse(25,15,0);
    CHECK(m.mem[0x100000]==17);
    key('F');
    mouse(10,10,1); mouse(10,10,0);
    m.run(35000000);
    CHECK(m.mem[paper]==17 && m.mem[screen+63999]==17);
    key('B');
    key('S'); m.run(125000000);
    CHECK(m.disk.dirty && m.disk.image[200*512+63999]==17 && m.video.mode==4);
    key(13);
    CHECK(m.video.mode==1);
    key('H');
    CHECK(m.video.mode==4);
    key(13);
    CHECK(m.video.mode==1 && !m.cpu[0].fault);
    m.installCard(0,Machine::Printer);
    m.installCard(1,Machine::Scanner);
    key('I');m.run(46000000);
    CHECK(m.video.mode==1 && m.mem[paper]==0 && m.mem[paper+320]==255);
    key('P');m.run(110000000);
    CHECK(m.cards[0].raster && m.cards[0].printed.size()==64000);
    CHECK(m.cards[0].printed[16000]==255 && m.cards[0].printed[16160]==0);
    key(13);key('U');CHECK(m.mem[paper]==17);
    // Even another writable PrismPaint disk must not receive this session's edits.
    m.eject();
    CHECK(m.mount(file("PrismPaint.f32"),true));
    key('S'); m.run(5000000);
    CHECK(!m.disk.dirty && !m.disk.busy && m.video.mode==4);
    key(27,6000000);
    CHECK(m.video.mode==4 && !m.cpu[0].fault);
    auto launch=[&](std::string name){
        for (auto k:"RUN "+name+".EXE\r") {m.key(k,true);m.key(k,false);}
        m.run(30000000);
    };
    launch("STUDIO");
    CHECK(m.cpu[0].pc<ROM && m.video.mode==4);
    CHECK(!m.dma[3].error && std::all_of(m.mem.begin()+screen,m.mem.begin()+screen+640*24,[](Byte x){return !x;}));
    key(13,6000000);
    CHECK(m.video.mode==1 && !m.cpu[0].fault);
    mouse(201,1,1); mouse(201,1,0);
    CHECK(m.mem[0x100000]==1);
    key('2');
    mouse(80,80,1); mouse(80,80,0);
    CHECK(m.mem[paper+256+6*16+6]==1 && m.mem[screen+80*320+80]==1);
    key('A'); m.run(5500000);
    CHECK(m.mem[0x10000a]==1);
    key('M');m.run(18000000);
    key('4');m.run(18000000);
    mouse(0,0,1); mouse(0,0,0); m.run(10000000);
    CHECK(m.mem[0x100800]==3);
    key('L');m.run(30000000);
    CHECK(m.video.mode==4 && m.mem[0x10000e]==1);
    key(13);m.run(18000000);
    CHECK(m.video.mode==1 && m.mem[screen+7*320+12]==(7^12));
    mouse(12,7,1); mouse(12,7,0);
    CHECK(m.mem[0x11070c]==1);
    key('S');m.run(130000000);
    CHECK(m.video.mode==4 && !m.cpu[0].fault);
    key(27,5000000);
    auto fileOffset=[&](std::string name){
        for(unsigned i=68*512;i<72*512;i+=32)
            if(std::equal(name.begin(),name.end(),m.disk.image.begin()+i))
                return 68*512+(read(&m.disk.image[i+14])-2)*2048;
        return 0;
    };
    CHECK(fileOffset("MIX.LUT") && m.disk.image[fileOffset("MIX.LUT")+0x70c]==1);
    CHECK(m.disk.image[fileOffset("SCENE.MAP")]==3);
    launch("SYSTEM");
    CHECK(!m.cpu[0].fault && m.cpu[0].pc<ROM && m.mem[paper]=='B');
    key('N',4000000);
    key('N',4000000);
    CHECK(m.mem[0x100000]==2);
    key('C');m.run(15000000);
    CHECK(fileOffset("SNAP.BIN"));
    CHECK(std::equal(m.disk.image.begin()+fileOffset("ART.PAL"),m.disk.image.begin()+fileOffset("ART.PAL")+512,
                     m.disk.image.begin()+fileOffset("SNAP.BIN")));
    key('M');m.run(8500000);
    key('B');m.run(8500000);
    CHECK(m.mem[0x100008]==17 && m.mem[0x100004]==1);
    key('P');m.run(8500000);
    CHECK(m.mem[0x100004]==2 && read(&m.mem[0x10000a])>0);
    key(27,5000000);
    CHECK(!m.cpu[0].fault && m.cpu[0].pc>=ROM);
}
