// Exercise the actual disk, CPU, tile output, keyboard and storage controller.
#include "machine.hpp"
#include <iostream>
using namespace fm;

struct Session {
    Machine m;
    explicit Session(std::vector<Byte> disk, bool writable=true) {
        m.load(file("furyos.bin"));
        if (!m.mount(std::move(disk),writable)) throw std::runtime_error("mount");
        m.run(105000000);
        wait();
    }
    std::string screen() {
        std::string text;
        // Read displayed tile IDs, including both glyph halves and the reverse bit.
        for (int y=0;y<25;y++) {
            for(int x=0;x<80;x++) {
                auto p=&m.mem[0x250010+y*640+x*4];
                Word glyph=read(p);
                if (glyph && read(p+320)!=glyph+1) throw std::runtime_error("split character");
                text += glyph ? char(glyph/2%128) : ' ';
            }
            text+='\n';
        }
        return text;
    }
    void check(bool ok,const std::string &why) {
        if (!ok) {
            auto &c=m.cpu[0];
            std::cerr<<why<<" pc "<<std::hex<<c.pc<<" story "<<c.pointer(8)
                     <<" mode "<<m.video.mode<<" fault "<<c.fault<<" ticks "<<std::dec<<m.ticks<<"\n";
            if (m.reg(TILE_COUNT)) std::cerr<<screen();
            throw std::runtime_error(why);
        }
    }
    void expect(const std::string &s) {check(screen().find(s)!=std::string::npos,s);}
    void wait() {
        auto &c=m.cpu[0];
        for(int i=0;i<1800;i++) {
            m.run(50000);
            if (c.fault) break;
            if (m.keys.empty() && c.blocked && (c.ext==1152 || c.ext==1024) && !m.disk.busy) {
                check(!m.reg(VIDEO_ERR),"video fault");
                return;
            }
        }
        check(false,"did not reach input");
    }
    void tap(Word k) {m.key(k,true);m.key(k,false);}
    void key(Word k) {tap(k);wait();}
    void command(std::string cmd) {for(auto k:cmd) tap(k);key(13);}
    void play() {
        key('1');
        expect("cryotube.");
        expect("SPACE  MORE");
        key(' ');
        expect("Cold Place");
        expect("Fuzzy grayness");
        expect("Moves: 0");
    }
};

int main() {
    Session s(file("Splashdown.f32"));
    auto &m=s.m;
    s.check(m.video.mode==5 && !m.cpu[0].fault,"menu");
    auto first=read(&m.mem[0x200000+(197*640+34)*2]);
    s.key(337);
    s.check(first!=read(&m.mem[0x200000+(197*640+34)*2]),"menu selection");
    s.key(13);
    s.check(m.video.mode==4 && m.reg(LBA)==4000,"cover");
    s.key(337);
    s.check(m.video.front==25600,"scroll");
    s.key(335);
    s.key(335);
    s.check(m.reg(LBA)==13200,"page three");
    s.key('Z');
    s.check(m.reg(LBA)==14200,"left column");
    s.key(' ');
    s.key(335);
    s.check(m.reg(LBA)==16000 && m.video.front==9*25600,"right column");
    s.key(27);
    s.play();
    s.command("HELP");
    s.expect("Splashdown Hints");
    s.key('Q');
    s.expect("Cold Place");
    s.command("LOOO\bK");
    s.expect("Moves: 1");
    s.expect("hazy red light");
    s.command("SAVE");
    s.expect("Save to slot");
    s.key('2');
    s.expect("Ok.");
    s.check(m.disk.dirty && m.reg(LBA)==552,"save slot");
    auto saved=m.disk.image;
    s.command("WAIT");
    s.expect("Moves: 2");
    s.command("WAKE UP");
    s.expect("Cryotube 451");
    s.command("PULL LEVER");
    s.expect("Score: 2");
    s.command("UNDO");
    s.expect("Previous turn undone");
    s.expect("Score: 0");
    s.command("SCRIPT");
    s.command("INVENTORY");
    s.expect("carrying nothing");
    s.command("UNSCRIPT");
    auto transcript=reinterpret_cast<const char*>(&m.disk.image[744*512]);
    s.check(std::string(transcript,65536).find("carrying nothing")!=std::string::npos,"transcript");
    s.command("QUIT");
    s.expect("sure you want to quit");
    s.command("Y");
    s.check(m.video.mode==5,"quit");
    s.key('3');
    s.check(m.cpu[0].pc>=ROM && m.video.mode==4,"warm exit");

    // Restore a slot on a fresh machine. A damaged slot must fail cleanly.
    std::copy_n(saved.begin()+552*512,32768,saved.begin()+488*512);
    saved[488*512+12500]^=1;
    Session resumed(std::move(saved),false);
    resumed.play();
    resumed.command("RESTORE");
    resumed.key('1');
    resumed.expect("Moves: 0");
    resumed.command("RESTORE");
    resumed.key('2');
    resumed.expect("Moves: 1");
    resumed.command("SAVE");
    resumed.key('3');
    resumed.check(!resumed.m.disk.dirty,"read-only");
    resumed.command("WAIT");
    resumed.expect("Moves: 2");
    resumed.key(27);
    resumed.check(resumed.m.video.mode==5,"escape");
}
