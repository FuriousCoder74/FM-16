#include "machine.hpp"
#include <iostream>
using namespace fm;
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << " failed " #x "\n"; return 1; } } while (0)
int main() {
    // Instruction timing from Core 0's fetch slot through retirement.
    Machine timing;
    auto &t=timing.cpu[0];
    auto execute=[&](Word instruction,Word operand=0) {
        timing.ticks=0;
        t.pc=ROM;
        t.stage=Fetch;
        t.retired=t.fault=0;
        write(timing.mem.data()+ROM,instruction);
        write(timing.mem.data()+ROM+2,operand);
        while (!t.retired && !t.fault && timing.ticks<64) timing.run(1);
        return timing.ticks;
    };
    t.flags=IE|C;
    CHECK(execute(NOP<<10)==3 && t.flags==(IE|C));
    CHECK(execute(LDI<<10,32768)==5 && t.r[0]==32768 && t.flags==(IE|C));
    t.r[1]=65535;
    CHECK(execute((DIV<<10)|5)==33 && t.r[0]==32768 && t.flags==(IE|N|V));
    CHECK(execute((MUL<<10)|4)==9 && t.r[0]==32768 && t.flags==(IE|N|C));
    t.r[1]=0;
    CHECK(execute((DIV<<10)|4)==33 && t.fault==3 && t.saved[1]==0 && t.saved[0]==240);
    CHECK(execute(0xffff)==1 && t.fault==1);
    t.r[2]=1;
    t.r[3]=16;
    CHECK(execute((LD<<10)|8)==3 && t.fault==2);
    t.r[2]=0;
    write(&timing.mem[RAM],1234);
    CHECK(execute((XCHG<<10)|8)==5 && t.r[0]==1234 && read(&timing.mem[RAM])==32768);
    CHECK(timing.owner==-1);
    t.stack(RAM);
    CHECK(execute(PUSH<<10)==3 && t.fault==4);
    timing.ticks=24000000;
    timing.reg(RTC)=65535;
    Word lo=0,hi=0;
    CHECK(timing.access(0,RTC,false,lo) && timing.access(0,RTC_H,false,hi));
    CHECK(pair(lo,hi)==65536 && !timing.access(0,RTC,true,lo));
    Machine m;
    m.load(file("furyos.bin"));
    CHECK(m.mount(file("Services.f32"),true));
    for (int i=0;i<256;++i) {
        auto p=m.mem.data()+ROM+256+4*i;
        auto pc=pair(read(p),read(p+2));
        CHECK(pc>=ROM && m.executable(pc));
    }
    m.run(54000000);
    auto &c=m.cpu[0];
    CHECK(!c.fault && c.r[7]==0x600d && c.blocked && c.pc>=ROM && c.pointer(14)==TOP);
    CHECK(!m.reg(CORE_STATUS) && !m.timers[0].left && !c.mask && !m.video.pending);
    CHECK(m.video.mode==4 && !m.video.front && !m.active);
    c.stage=Stopped;
    auto put=[&](Addr p,Word v) { if (!m.access(0,p,true,v)) throw std::runtime_error("write"); };
    auto get=[&](Addr p) {
        Word v=0;
        if (!m.access(0,p,false,v)) throw std::runtime_error("read");
        return v;
    };
    auto pairReg=[&](Addr p,Addr v) { put(p,v); put(p+2,v>>16); };
    auto transfer=[&](Addr src,Addr dst,Addr count,Word control) {
        pairReg(D0_SRC,src); pairReg(D0_DST,dst); pairReg(D0_LEN,count);
        put(D0_STATUS,6); put(D0_CTRL,control);
    };
    // All four channels can progress despite a stalled FuryLink read.
    m.attach(0,true);
    put(L0_IRQ,15); put(L0_MASK,0); put(ACK0,2048);
    put(L0_OUT,123);
    CHECK(!(m.pending(0)&2048) && get(L0_IRQ)==1);
    put(L0_MASK,1);
    CHECK((m.pending(0)&2048) && get(L0_IN)==123);
    put(L0_DMA,0);
    transfer(L0_IN,RAM,2,13);
    CHECK(get(D0_ERR)==1);
    put(L0_DMA,3);
    transfer(L0_IN,RAM,2,13);
    for (int i=1;i<4;i++) {
        Addr b=D0_SRC+i*32;
        pairReg(b,RAM+100);
        pairReg(b+4,RAM+i*1024);
        pairReg(b+8,512);
        put(b+12,13);
    }
    m.run(3000);
    CHECK(m.active==1);
    put(L0_OUT,0x1234);
    m.run(20);
    CHECK(!m.active && read(&m.mem[RAM])==0x1234);
    write(&m.mem[RAM+2],0xabcd);
    put(PAL,254);
    transfer(RAM,COLOR,4,37);
    m.run(30);
    CHECK(m.video.palette[254]==0x1234 && m.video.palette[255]==0xabcd);
    put(X_INDEX,0);
    transfer(RAM,X_DATA,4,37);
    m.run(30);
    CHECK(m.controls[0][0]==0x1234 && m.controls[0][1]==0xabcd);
    transfer(RAM,MODE,2,37);
    CHECK(get(D0_ERR)==1);
    transfer(RAM+2,RAM+10,4,85);
    m.run(30);
    CHECK(read(&m.mem[RAM+8])==0x1234 && read(&m.mem[RAM+10])==0xabcd);
    transfer(RAM,RAM,0,1);
    CHECK(get(D0_STATUS)==2 && !m.active);
    // DMA read-ahead must not count as a committed write.
    put(CHANNEL,0); put(LBA,65534); pairReg(SECTORS,2);
    transfer(RAM,FIFO,1024,36);
    put(DISK,5);
    m.run(5000);
    CHECK(get(D0_LEFT)==1024 && !m.disk.dirty && (get(FIFO_STATUS)&511)==256);
    m.run(740000);
    CHECK(get(D0_LEFT)==512 && m.disk.dirty);
    put(DISK,3);
    CHECK(get(D0_LEFT)==512 && get(D0_ERR)==2 && !m.disk.busy);
    CHECK(read(&m.disk.image[65534*512])==0x1234);
    put(SECTORS,1);
    transfer(FIFO,0x210000,512,12);
    put(DISK,4);
    m.run(800000);
    CHECK(get(DISK_STATUS)==2 && read(&m.mem[0x210000])==0x1234);
}
