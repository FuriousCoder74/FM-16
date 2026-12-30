#include "machine.hpp"
#include <iostream>
using namespace fm;
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << " failed " #x " pc " << std::hex << m.cpu[0].pc << " fault " << m.cpu[0].fault << " mode " << m.video.mode << " reg " << m.reg(DISK_STATUS) << "\n"; return 1; } } while (0)
static int editor(){
    Machine m;
    m.load(file("furyos.bin"));
    CHECK(m.mount(file("PrismPaint.f32"),true));
    m.run(85000000);
    auto key=[&](Word k, Tick delay=2000000){
        m.key(k,true); m.run(delay);
        m.key(k,false); m.run(600000);
    };
    constexpr int paper=0x100400,screen=0x200000;
    // Use physical coordinates to exercise the actual panel and both screen modes.
    auto point=[&](int x,int y,int buttons) {
        m.mouse(x-m.reg(MX),y-m.reg(MY),buttons);
        m.run(2300000);
    };
    auto click=[&](int x,int y){point(x,y,1);point(x,y,0);};
    CHECK(m.reg(SPRITE_COUNT)==4 && m.video.frame[26*640+514]==0x230e);
    click(540,304); click(90,74); // New, high resolution
    CHECK(m.video.mode==4 && m.reg(SPRITE_COUNT)==16);
    CHECK(m.video.frame[26*640+514]==0x230e && !m.reg(VIDEO_ERR));
    click(540,94); click(510,321); // Flood across all four DRAM banks.
    m.run(170000000);
    CHECK(std::all_of(m.mem.begin()+paper,m.mem.begin()+paper+256000,[](Byte b){return b==7;}));
    click(540,276);
    CHECK(m.mem[paper+255999]==0);
    // The hotspot of an even brush is its upper-left central pixel.
    for(int size : {2,3,4}) {
        click(526+(size-1)*20,180);
        click(178,75);
        int left=178-(size-1)/2, top=75-(size-1)/2;
        for(int y=top-1;y<=top+size;y++)
            for(int x=left-1;x<=left+size;x++){
                bool inside=x>=left && x<left+size && y>=top && y<top+size;
                CHECK(m.mem[paper+y*640+x]==(inside ? 7 : 0));
            }
        key('E'); key('2'); click(178,75);
        CHECK(m.mem[paper+75*640+178]==0 && m.mem[paper+76*640+179]==0);
        key('D'); key('N'); key('2');
    }
    key('9');
    for (int k : {'6','7','8'}) {
        key(k);
        click(384,305);
        int ink=0;
        for (int y=301;y<=309;y++)
            for (int x=380;x<=388;x++)
                ink+=m.mem[paper+y*640+x]==7;
        CHECK(ink>0 && ink<81);
        key('U');
        CHECK(m.mem[paper+305*640+384]==0);
    }
    key('D');
    click(606,180); // 5-pixel brush
    click(382,305); // paper + 305*640 + 384 starts bank 19
    CHECK(m.mem[paper+305*640+380]==7 && m.mem[paper+305*640+384]==7);
    CHECK(m.mem[paper+305*640+385]==0);
    click(610,68); click(384,305); // Erase
    CHECK(m.mem[paper+305*640+381]==7 && m.mem[paper+305*640+382]==0);
    click(540,276); // Undo
    CHECK(m.mem[paper+305*640+382]==7);
    click(540,360); // Side
    CHECK(m.video.frame[26*640+2]==0x230e && m.mem[paper+26*640+2]==0);
    click(28,122); // Copy, drag backwards
    point(384,307,1); point(380,303,1); point(380,303,0);
    click(638,398); // Paste clipped at both edges
    CHECK(m.mem[paper+255999]==7 && m.mem[paper+399*640]==0);
    click(94,360); // Hide
    CHECK(!m.reg(SPRITE_COUNT));
    key('J'); click(26,360);
    click(540,154); click(320,300); // Zoom
    CHECK(m.mem[screen+2*(303-200)*640+2*(380-160)]==7);
    click(526,180); click(21,31); // Single pixel at 2x
    CHECK(m.mem[paper+215*640+170]==7 && m.mem[paper+215*640+171]==0);
    CHECK(m.mem[screen+31*640+21]==7 && m.mem[screen+31*640+22]==0);
    click(602,154); // 1x
    click(606,210); click(64,74); // Palette sets, grayscale
    CHECK(m.video.palette[0]==0 && m.video.palette[255]==65535);
    const Word gray=m.video.palette[7], neighbor=m.video.palette[8];
    click(574,210); // RGB
    click(64,150); click(575,214); click(64,276);
    CHECK(m.video.palette[8]==gray && m.video.palette[9]==0x07e0);
    click(160,350); // Cancel
    CHECK(m.video.palette[7]==gray && m.video.mode==4);
    key('M'); click(64,150); click(575,214); click(64,276);
    key(13);
    CHECK(m.video.palette[7]==0x07e0 && m.mem[paper+255999]==7);
    key('U');
    CHECK(m.video.palette[7]==gray);
    click(574,210);
    point(64,150,1); point(160,150,1); point(160,150,0);
    click(448,212); click(544,278);
    click(450,352); // Apply a non-primary color
    constexpr Word mixed=(6<<11)|(48<<5)|30;
    CHECK(m.video.palette[7]==mixed && m.video.palette[8]==neighbor);
    click(540,334); // Save, including last chunk and palette
    m.run(450000000);
    CHECK(m.disk.dirty && !m.disk.busy && !m.reg(SPRITE_COUNT));
    key(13);
    CHECK(m.mem[paper+255999]==7 && m.mem[paper+215*640+170]==7);
    key('N');key('3');
    for (char c : std::string("37\r19\r")) key(c);
    CHECK(m.video.mode==1 && m.mem[paper]==0);
    click(72,36);
    CHECK(m.mem[paper+37*19-1]==7 && m.mem[screen+18*320+36]==7);
    click(74,36);
    CHECK(m.mem[paper+37*19]==0 && m.mem[screen+18*320+37]==1);
    click(610,304); // Open
    m.run(280000000);
    CHECK(m.video.mode==4 && m.reg(SPRITE_COUNT)==16 && m.mem[paper+255999]==7);
    CHECK(m.mem[paper+215*640+170]==7 && m.video.palette[255]==65535);
    CHECK(m.video.palette[7]==mixed);
    CHECK(!m.reg(VIDEO_ERR) && m.reg(GPU)==2 && !m.cpu[0].fault);
    key('U');
    CHECK(m.video.mode==1 && m.mem[paper+37*19-1]==7);
    return 0;
}

int main(){
    if (editor()) return 1;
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
    auto fileOffset=[&](std::string name){
        for(unsigned i=68*512;i<72*512;i+=32)
            if(std::equal(name.begin(),name.end(),m.disk.image.begin()+i))
                return 68*512+(read(&m.disk.image[i+14])-2)*2048;
        return 0;
    };
    CHECK(fileOffset("CANVAS.IMG"));
    CHECK(m.disk.dirty && m.disk.image[fileOffset("CANVAS.IMG")+63999]==17 && m.video.mode==4);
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
