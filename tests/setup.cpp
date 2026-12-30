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
    {
        Machine live;
        auto image = root/"test.f32";
        std::ofstream(image, std::ios::binary).put(0);
        fs::resize_file(image, 33554432);
        CHECK(!canChangeWriteAccess(live, 0) && !canChangeWriteAccess(live, 5));
        CHECK(live.mount(std::vector<Byte>(33554432), false));
        live.disk.busy = true;
        CHECK(!setWriteAccess(live, 0, true, image));
        live.disk.busy = false;
        CHECK(setWriteAccess(live, 0, true, image));
        live.disk.dirty = true;
        CHECK(!setWriteAccess(live, 0, false) && live.disk.writable);
        live.disk.dirty = false;
        CHECK(setWriteAccess(live, 0, false));
        std::ofstream(image, std::ios::binary | std::ios::in).seekp(33554431).put(1);
        CHECK(!setWriteAccess(live, 0, true, image) && !live.disk.writable);
        live.eject();

        live.installCard(3, Machine::FuryDrive);
        CHECK(!canChangeWriteAccess(live, 4) && live.mountDrive(3, image, false));
        auto &d = live.drives[3];
        auto generation = d.generation;
        live.cards[3].active = true;
        CHECK(!setWriteAccess(live, 4, true));
        live.cards[3].active = false;
        CHECK(setWriteAccess(live, 4, true));
        std::array<Byte, 512> bytes{};
        bytes[0] = 123;
        CHECK(d.block(300, true, bytes.data()));
        d.dirty = true;
        CHECK(setWriteAccess(live, 4, false) && !d.dirty && d.generation == generation);
        bytes[0] = 0;
        CHECK(!d.block(300, true, bytes.data()));
        CHECK(d.block(300, false, bytes.data()) && bytes[0] == 123);
#ifndef _WIN32
        fs::rename(image, root/"original.f32");
        std::ofstream(image, std::ios::binary).put(0);
        fs::resize_file(image, 33554432);
        CHECK(!setWriteAccess(live, 4, true) && !d.writable && d.generation == generation);
        CHECK(d.block(300, false, bytes.data()) && bytes[0] == 123);
#endif
    }
    Setup setup;
    setup.boot=BootOrder::parse("link2,internal,link1");
    setup.filter=3;
    setup.keypad=true;
    for (int k : {0,1}) {
        m.installCard(k,Machine::FuryDrive);
        m.drives[k].model=2;
        CHECK(m.mountDrive(k,k ? second : first,true));
        setup.saveAttachment(file,m,k);
        CHECK(setup.slots[k].image && !setup.slots[k].image->writable);
        if (k==1) setup.remember(m,k,true);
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
    {
        auto changed=setup;
        Machine other;
        CHECK(changed.restoreDesktop(other).empty());
        CHECK(other.ejectDrive(0));
        // A failed host save keeps the previous binding. A guest eject
        // or a generic preferences save also leaves it intact.
        try { changed.saveAttachment(file/"blocked",other,0); CHECK(false); }
        catch (const std::exception &) {}
        changed.capture(other);
        CHECK(changed.slots[0].image && Setup::load(file,{}).slots[0].image);
        CHECK(other.ejectDrive(1));
        CHECK(other.mountDrive(0,second,true));
        CHECK(other.mountDrive(1,first,true));
        changed.slots[0].image.reset(); // Explicit Forget.
        changed.capture(other);
        CHECK(!changed.slots[0].image);
        auto swap=root/"swap.txt";
        changed.saveAttachment(swap,other,1);
        auto saved=Setup::load(swap,{});
        CHECK(!saved.slots[0].image && saved.slots[1].image->path==first);
        CHECK(!saved.slots[1].image->writable); // New file cannot inherit write access.
        CHECK(other.ejectDrive(1));
        other.installCard(1,Machine::Printer);
        changed.capture(other);
        CHECK(!changed.slots[1].image);
        other.installCard(2,Machine::FuryDrive);
        CHECK(other.mountDrive(2,std::vector<Byte>(33554432),false));
        changed.saveAttachment(root/"removable",other,2);
        CHECK(!fs::exists(root/"removable"));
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
