// Unit calls into the assembled library. The disk test separately exercises FuryOS.
#include "machine.hpp"
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <numbers>
#include <stdexcept>
using namespace fm;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::to_string(__LINE__)+" failed " #x); } while(0)
namespace {
Machine guest;
std::map<std::string, int> labels;
void call(const std::string &name) {
    auto &cpu=guest.cpu[0];
    cpu.pc=labels.at("P3D_"+name);
    cpu.stack(TOP-4);
    write(&guest.mem[TOP-4],0xfffe);
    write(&guest.mem[TOP-2],0);
    cpu.stage=Fetch;
    for(int i=0;i<2000 && cpu.stage!=Stopped;i++) guest.run(100);
    CHECK(!cpu.fault && cpu.stage==Stopped && cpu.pc==65536);
}
void put(int offset, std::initializer_list<int> values) {
    for(auto x:values) {
        write(&guest.mem[RAM+offset],x);
        offset+=2;
    }
}
int get(int offset) { return int16_t(read(&guest.mem[RAM+offset])); }
void arithmetic() {
    auto &r=guest.cpu[0].r;
    for(int i=0;i<65536;i+=31) {
        double a=(i>>6)*std::numbers::pi/512;
        r[0]=i;
        call("SIN");
        CHECK(std::abs(int16_t(r[0])-16384*std::sin(a))<=0.501);
        r[0]=i;
        call("COS");
        CHECK(std::abs(int16_t(r[0])-16384*std::cos(a))<=0.501);
    }
    for(int a:{-32768,-29999,-256,-1,0,255,32767})
        for(int b:{-32768,-511,-1,0,1,255,12751,32767}) {
            r[0]=a;
            r[1]=b;
            call("WIDE");
            CHECK(pair(r[0],r[1])==uint32_t(a*b));
        }
    for(int sign:{-1,0,1}) {
        r[0]=sign*16384;
        r[1]=0;
        call("EULER");
        r[0]=23;
        r[1]=7;
        r[2]=31;
        call("ROTATE");
        CHECK(int16_t(r[0])==(sign?sign*31:23) && r[1]==7 && int16_t(r[2])==(sign?-sign*23:31));
    }
    put(400,{0,0,128,0,128,0,-128,0,0});
    r[0]=r[2]=400;
    r[4]=420;
    r[1]=r[3]=r[5]=16;
    call("COMPOSE");
    CHECK(get(420)==-128 && get(428)==128 && get(436)==-128);
    put(500,{3,4,0,0,0,0});
    r[0]=500;
    r[2]=506;
    r[1]=r[3]=16;
    call("DISTANCE2");
    CHECK(r[0]==25);
    r[0]=500;
    call("UNIT");
    CHECK(!r[0] && get(500)==76 && get(502)==102);
    r[0]=506;
    call("UNIT");
    CHECK(r[0]==1);
}
void geometry() {
    auto &r=guest.cpu[0].r;
    put(0,{1,160,100});
    r[0]=16;
    r[1]=-8;
    r[2]=64;
    call("PROJECT");
    CHECK(r[0]==192 && r[1]==116);
    r[2]=0;
    call("PROJECT");
    CHECK(!r[2]);
    put(128,{-8,0,16,8,0,48,0,8,48});
    for(int j=0;j<3;j++) write(&guest.mem[60000+2*j],128+6*j);
    r[6]=60000;
    r[7]=0;
    call("CLIP");
    CHECK(r[4]==1256);
    CHECK(get(1240)==160 && get(1242)==79 && get(1244)==144 && get(1246)==84);
    CHECK(get(1248)==160 && get(1250)==100);
    put(1300,{-2,2,6,2,6,10});
    r[6]=1300;
    r[7]=51;
    r[8]=2048;
    r[9]=16;
    call("TRIANGLE");
    CHECK(r[8]==2076 && get(2052)==640 && get(2056)==7 && get(2058)==9);
    CHECK(get(2064)==-2 && get(2066)==0 && get(2074)==8);
    call("FINISH");
    CHECK(r[0]==32 && get(2076)==0 && get(2078)==2);
    r[2]=r[0];
    r[12]=0;
    r[13]=242;
    call("SUBMIT");
    CHECK(!r[0] && guest.reg(WORDS)==16);
    for(int y=0;y<200;y++)
        for(int x=0;x<320;x++)
            CHECK(guest.mem[0x210000+320*y+x]==(y>=2 && x<6 && y<=x+4?51:0));
    r[0]=80;
    r[1]=0;
    r[2]=-14;
    r[3]=16384;
    call("FLOOR");
    int row=16384+3200+24*112;
    CHECK(get(row)==0 && get(row+2)==1 && get(row+10)==-160 && get(row+22)==82);
}
void tables() {
    auto light=file("prism3d/LIGHT.LUT"), mean=file("prism3d/MEAN.LUT");
    CHECK(light.size()==65536 && mean.size()==65536);
    for(int i=0;i<65536;i++) {
        int s=i/256,d=i%256,ink=d%32,bank=d-ink,expected=d;
        if(s>=1 && s<=32)
            expected=33+std::max(0,int(std::round(63*std::cos((s-1-d)*std::numbers::pi/16))));
        if(s>=33 && s<=96) expected=bank+std::min(31,4+ink*(s-33)/48);
        if(s>=97 && s<=128) expected=bank+(ink*(128-s)+5*(s-97))/31;
        if(s>=129 && s<=192) expected=128+(ink*(192-s)+22*(s-129))/63;
        if(s>=193 && s<=224) expected=64+std::min(31,ink+s-193);
        CHECK(expected==light[i] && mean[i]==(s+d+1)/2);
    }
}
// The builder writes one quoted symbol and decimal address per line.
void loadSymbols() {
    std::ifstream map("prism3d/symbols.json");
    CHECK(map.is_open());
    std::string line;
    while (std::getline(map,line)) {
        auto begin=line.find("\"P3D_");
        if (begin==std::string::npos) continue;
        auto end=line.find("\":",++begin);
        CHECK(end!=std::string::npos);
        labels.emplace(line.substr(begin,end-begin),std::stoi(line.substr(end+2)));
    }
    CHECK(!labels.empty());
}
} // namespace

int main() try {
    std::cerr<<"Prism3D: loading symbols and program\n";
    loadSymbols();
    auto &r=guest.cpu[0].r;
    auto exe=file("prism3d/BOOT.EXE");
    CHECK(exe.size()>512 && exe.size()<=127*512);
    std::copy(exe.begin()+512,exe.end(),guest.mem.begin());
    write(&guest.mem[65534],HALT<<10);
    r[10]=0;
    r[11]=16;
    std::cerr<<"Prism3D: arithmetic\n";
    arithmetic();
    std::cerr<<"Prism3D: geometry\n";
    geometry();
    std::cerr<<"Prism3D: tables\n";
    tables();
    std::cout<<"Prism3D native arithmetic, geometry, raster and both LUTs passed\n";
} catch (const std::exception &e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
