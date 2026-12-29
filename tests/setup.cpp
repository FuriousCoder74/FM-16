#include "setup.hpp"
#include <fstream>
#include <iostream>
using namespace fm;
namespace fs = std::filesystem;
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << " failed " << #x << "\n"; return 1; } } while (0)

int main(int argc, char **argv) {
    CHECK(argc==2);
    fs::path root=argv[1], file=root/"setup.txt", first=root/"one", second=root/"two";
    Machine m;
    Setup setup;
    setup.boot=BootOrder::parse("link2,internal,link1");
    setup.filter=3;
    setup.keypad=true;
    for (int k : {0,1}) {
        m.installCard(k,Machine::FuryDrive);
        m.drives[k].model=2;
        CHECK(m.mountDrive(k,k ? second : first,true));
        setup.remember(m,k,k==1);
    }
    m.installSampler(2);
    m.installCard(3,Machine::Camera);
    setup.capture(m);
    setup.save(file);
    {
        auto loaded=Setup::load(file,{});
        CHECK(loaded.boot.text()=="link2,internal,link1" && loaded.filter==3 && loaded.keypad);
        Machine restored;
        CHECK(loaded.restoreDesktop(restored).empty());
        CHECK(restored.samplers[2].installed && restored.samplers[2].mode==Machine::Sampler::Off);
        CHECK(restored.cards[3].id==Machine::Camera && !restored.cards[3].live);
        CHECK(restored.drives[0].type==2 && !restored.drives[0].writable);
        CHECK(restored.drives[1].writable);
        std::array<Byte,512> block{};
        block[0]=73;
        CHECK(restored.drives[1].block(300,true,block.data()));
        CHECK(Setup::recordingHeader(restored,"link2").find(root.string())==std::string::npos);
        CHECK(restored.ejectDrive(1));
        CHECK(loaded.restore(restored,1));
        CHECK(restored.drives[1].block(300,false,block.data()) && block[0]==73);
        CHECK(restored.ejectDrive(1));
        CHECK(!loaded.restore(restored,1,false));
        loaded.capture(restored);
        CHECK(loaded.slots[1].image && loaded.slots[1].image->writable);
        loaded.filter=2;
        loaded.save(file);
        CHECK(Setup::load(root/"setup.txt.setup.bak",{}).filter==3);
    }
    CHECK(m.ejectDrive(0) && m.ejectDrive(1));
    fs::rename(first,root/"moved");
    {
        Machine missing;
        CHECK(!setup.restoreDesktop(missing).empty() && !missing.drives[0].type);
        CHECK(!fs::exists(first) && missing.drives[1].type==2);
    }
    fs::copy_file(root/"moved",first); // Same bytes and serial, different file.
    {
        Machine replaced;
        CHECK(!setup.restoreDesktop(replaced).empty() && !replaced.drives[0].type);
        CHECK(replaced.ejectDrive(1));
        std::fstream changed(second,std::ios::in|std::ios::out|std::ios::binary);
        changed.seekp(52);
        changed.put(63);
        changed.close();
        CHECK(!setup.restore(replaced,1) && !replaced.drives[1].type);
    }
    auto pi=root/"fm16.txt";
    const std::string user="# keep this\r\nautoboot = library\nbluetooth = no\nsaves = yes\n";
    std::ofstream(pi,std::ios::binary)<<user;
    setup.save(pi);
    CHECK(Setup::load(pi,{}).slots[0].image);
    Setup::reset(pi);
    CHECK(fs::file_size(pi)==user.size());
    CHECK(!Setup::load(pi,{}).slots[0].image);
    std::ofstream(file)<<"fm16_setup = 12 unknown";
    try { Setup::load(file,{}); CHECK(false); } catch (const std::exception &) {}
    try { setup.save(file); CHECK(false); } catch (const std::exception &) {}
    Setup::reset(file);
    CHECK(Setup::load(file,{}).boot.text()=="internal");
    CHECK(fs::file_size(first)==268435456 && fs::file_size(second)==268435456);
    auto duplicate=setup;
    duplicate.slots[1].image=duplicate.slots[0].image;
    try { duplicate.save(file); CHECK(false); } catch (const std::exception &) {}
    try { setup.save(file/"blocked"); CHECK(false); } catch (const std::exception &) {}
}
