#include "machine.hpp"
#include <iostream>
using namespace fm;
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << " failed " #x "\n"; return 1; } } while (0)
int main() {
    Machine m;
    m.load(file("furyos.bin"));
    auto disk=file("Diagnostics.f32");
    CHECK(m.mount(disk,true));
    m.run(52000000);
    auto command=[&](std::string s) {
        for (auto key:s+"\r") {
            m.key(key,true); m.key(key,false);
        }
        m.run(10000);
        auto &c=m.cpu[0];
        for(int i=0;i<40000 && !(c.blocked && c.ext==1024 && c.pc>=ROM && m.keys.empty());++i) m.run(1000);
        if(c.fault || !c.blocked || c.ext!=1024 || c.pc<ROM || m.unlocked || m.disk.busy)
            throw std::runtime_error("did not return to monitor");
    };
    auto root=m.disk.image.data()+68*512;
    auto name=[](Byte *p) { std::string raw(reinterpret_cast<char*>(p),12); return raw.substr(0,raw.find('\0')); };
    command("COPY BOOT.EXE CHECK.EXE");
    CHECK(name(root+32)=="CHECK.EXE");
    CHECK(std::equal(root+2048,root+2048+read(root+16),m.disk.image.begin()+200*512));
    command("REN CHECK.EXE TEST.EXE");
    CHECK(name(root+32)=="TEST.EXE");
    command("RUN TEST.EXE");
    CHECK(m.cpu[0].r[7]==0x600d);
    command("RUN");
    CHECK(m.cpu[0].r[7]==0x600d);
    command("DEL TEST.EXE");
    CHECK(name(root+32)=="TEST.EXE");
    command("DEL TEST.EXE YES");
    CHECK(!root[32] && !read(&m.disk.image[512+70]));
    command("MD TOOLS");
    CHECK(name(root+32)=="TOOLS" && root[44]==1);
    command("CD TOOLS");
    command("MD MORE");
    CHECK(name(m.disk.image.data()+200*512+32)=="MORE");
    command("DIR");
    command("CD ..");
    command("MD OTHER");
    CHECK(name(root+64)=="OTHER");
    command("CD /");
    // Fill unused root slots with valid one-cluster files.
    for(int i=3;i<64;i++) {
        auto p=root+32*i;
        auto label="FILE"+std::to_string(i);
        std::copy(label.begin(),label.end(),p);
        write(p+14,100+i);
        write(p+16,1);
        write(&m.disk.image[512+2*(100+i)],65535);
    }
    command("MD EXTENDED");
    auto ext=read(&m.disk.image[516]);
    CHECK(ext>=35 && ext<100);
    auto page=m.disk.image.data()+(60+4*ext)*512;
    CHECK(name(page)=="EXTENDED");
    command("REN EXTENDED LATER");
    CHECK(name(page)=="LATER" && name(root)=="BOOT.EXE");
    command("FORMAT");
    CHECK(name(root)=="BOOT.EXE");
    command("FORMAT YES");
    CHECK(read(root)==0 && read(root+32)==0 && read(&m.disk.image[516])==65535);
    command("RESET");
    // RESET puts the prompt on row one. Compare the rendered help rows.
    command("HELP FILES");
    constexpr unsigned line=640*12;
    auto screen=m.mem.begin()+0x200000;
    std::vector<Byte> fileHelp(screen+2*line,screen+4*line);
    CHECK(std::any_of(fileHelp.begin()+line,fileHelp.end(),[](Byte b){return b!=0;}));
    command("RESET");
    command("HELP");
    CHECK(std::equal(fileHelp.begin(),fileHelp.end(),screen+4*line));
    CHECK(m.cpu[0].pointer(8)==0x200000+7*line+48);
    // Exercise a fragmented boot file even on a small diagnostic image.
    auto fragmented=file("Diagnostics.f32");
    auto meta=fragmented.data()+68*512;
    CHECK(read(meta+16)<=2048);
    write(meta+16,2560);
    write(meta+2048+24,2560);
    write(fragmented.data()+518,90);
    write(fragmented.data()+512+180,65535);
    // Force the PRAM payload into the non-contiguous final sector.
    CHECK(read(meta+2048+44)<=1536);
    auto bytes=read(meta+2048+44);
    auto payload=meta+2048+512;
    std::copy_n(payload+bytes-512,512,fragmented.data()+420*512);
    std::copy_backward(payload,payload+bytes-512,meta+4096);
    write(meta+2048+40,2560-bytes);
    Machine split;
    split.load(file("furyos.bin"));
    CHECK(split.mount(std::move(fragmented),false));
    split.run(65000000);
    CHECK(split.cpu[0].r[7]==0x600d && !split.cpu[0].fault);
    // Redirect the disk entry to the second jump. Move DRAM source by
    // one byte and add zero-fill and unaligned segments, preserving guards.
    Machine service;
    service.load(file("furyos.bin"));
    auto image=file("Services.f32");
    auto header=image.data()+72*512;
    write(header+8,4);
    write(header+16,4);
    auto data=header+56;
    auto source=read(data+8);
    std::copy_backward(header+source,header+source+23,header+source+24);
    write(data+8,source+1);
    write(data+12,23);
    write(data+16,23);
    auto zero=data+24;
    write(zero,0x102);
    write(zero+4,65535);
    write(zero+6,7);
    write(zero+16,3);
    auto tail=zero+24;
    write(tail,3);
    write(tail+4,1);
    write(tail+8,source+24);
    write(tail+12,1);
    write(tail+16,1);
    header[source+24]=42;
    CHECK(service.mount(std::move(image),true));
    std::fill_n(service.mem.begin()+0x27fffe,5,99);
    service.run(85000000);
    CHECK(service.mem[0x27fffe]==99 && !service.mem[0x27ffff] && !service.mem[0x280000]
          && !service.mem[0x280001] && service.mem[0x280002]==99);
    CHECK(service.mem[0x300001]==42);
    CHECK(service.cpu[0].r[7]==0x600d && !service.cpu[0].fault);
    CHECK(service.mem[0x3003ff]=='a');
    CHECK(service.disk.image[200*512+2048]=='B');
}
