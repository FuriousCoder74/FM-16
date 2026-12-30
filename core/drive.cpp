#include "machine.hpp"
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace fm {
// One sector in flight. A failed host write retains the whole sector for retry.
// File offsets are bounded by the fixed geometry, even on 32-bit hosts.
bool Machine::LinkDrive::block(Addr index, bool store, Byte *bytes) {
    if (index >= capacity() || (store && !writable)) return false;
    auto offset = index * 512;
    if (file) {
        auto f = file.get();
        std::clearerr(f);
        if (std::fseek(f, offset, SEEK_SET)) return false;
        return store ? std::fwrite(bytes, 1, 512, f)==512 : std::fread(bytes, 1, 512, f)==512;
    }
    if (offset+512 > image.size()) return false;
    if (store) std::copy_n(bytes,512,image.data()+offset);
    else std::copy_n(image.data()+offset,512,bytes);
    return true;
}

// Snapshots and input recordings identify the bytes of the open image.
// Drive I/O always seeks explicitly, so this never advances the guest LBA.
bool Machine::LinkDrive::backingHash(Tick &digest) const {
    auto f = file.get();
    if (!f || !type || std::fseek(f,0,SEEK_END) || std::ftell(f)!=long(capacity()*512) ||
        std::fseek(f,0,SEEK_SET)) return false;
    digest = 14695981039346656037ull;
    std::array<Byte,65536> block;
    for (Addr n=0; n<capacity(); n+=128) {
        if (std::fread(block.data(),1,block.size(),f)!=block.size()) return false;
        for (Byte b : block) digest = (digest ^ b) * 1099511628211ull;
    }
    return true;
}

bool Machine::LinkDrive::flush() {
    if (retry) {
        if (!block(lba+completed,true,sector.data())) return false;
        retry = false;
        ++completed;
    }
    if (dirty && file) {
        if (std::fflush(file.get())) return false;
#ifdef _WIN32
        if (_commit(_fileno(file.get()))) return false;
#else
        if (fsync(fileno(file.get()))) return false;
#endif
    }
    dirty = false;
    return true;
}

std::shared_ptr<std::FILE> Machine::LinkDrive::openImage(const std::filesystem::path &imagePath,
                                                        bool allowWrites) const {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(imagePath, ec)) return {};
#ifdef _WIN32
    auto f = _wfopen(imagePath.c_str(), allowWrites ? L"r+b" : L"rb");
#else
    auto f = std::fopen(imagePath.c_str(), allowWrites ? "r+b" : "rb");
#endif
    if (!f) return {};
    std::shared_ptr<std::FILE> handle(f,std::fclose);
    std::setbuf(f,nullptr);
    if (std::fseek(f,0,SEEK_END) || std::ftell(f)!=(model==2 ? 268435456 : 33554432)) return {};
    return handle;
}

bool Machine::mountDrive(int k, const std::filesystem::path &path, bool writable) {
    if (unsigned(k)>=4 || cards[k].id!=FuryDrive || drives[k].type) return false;
    std::error_code ec;
    for (const auto &other:drives)
        if (other.file && std::filesystem::equivalent(path,other.path,ec)) return false;
    auto &d=drives[k];
    auto handle = d.openImage(path, writable);
    if (!handle) return false;
    d.path=path;
    d.file=std::move(handle);
    d.type=d.model;
    d.writable=writable;
    cards[k].done=false;
    cards[k].error=0;
    ++d.generation;
    linkEvent(k,8);
    return true;
}

bool Machine::mountDrive(int k, std::vector<Byte> data, bool writable) {
    if (unsigned(k)>=4 || cards[k].id!=FuryDrive || drives[k].type) return false;
    auto &d=drives[k];
    if (data.size()!=(d.model==2 ? 268435456 : 33554432)) return false;
    d.image=std::move(data);
    d.type=d.model;
    d.writable=writable;
    cards[k].done=false;
    cards[k].error=0;
    ++d.generation;
    linkEvent(k,8);
    return true;
}

bool Machine::ejectDrive(int k) {
    if (unsigned(k)>=4 || cards[k].id!=FuryDrive || cards[k].active) return false;
    auto &d=drives[k];
    if (!d.type || !d.flush()) return false;
    auto gen=d.generation+1;
    auto model=d.model;
    d={};
    d.model=model;
    d.generation=gen;
    cards[k].done=false;
    cards[k].error=0;
    cancelLink(k);
    linkEvent(k,8);
    return true;
}

static Tick interval(Machine::LinkDrive &d) {
    Addr rate=d.type==2 ? 2097152 : 524288;
    Addr ticks=(48000000-d.phase+rate-1)/rate;
    d.phase=d.phase+ticks*rate-48000000;
    return ticks;
}

bool Machine::driveRegister(int k, unsigned off, bool store, Word &v) {
    auto &c=cards[k];
    auto &d=drives[k];
    auto &rx=links[k];
    auto free=c.active && d.writing ?
        std::min<size_t>(256-c.tx.size(),Addr(d.count)*256-d.words-c.tx.size()) : 0;
    if (!store) {
        switch (off) {
        case L0_FD_TYPE-L0_ID: v=d.type; break;
        case L0_FD_SECTOR_BYTES-L0_ID: v=d.type ? 512 : 0; break;
        case L0_FD_CAP_LO-L0_ID: v=0; break;
        case L0_FD_CAP_HI-L0_ID: v=d.capacity()>>16; break;
        case L0_FD_LBA_LO-L0_ID: v=d.lba; break;
        case L0_FD_LBA_HI-L0_ID: v=d.lba>>16; break;
        case L0_FD_COUNT-L0_ID: v=d.count; break;
        case L0_FD_FLAGS-L0_ID:
            v=!!d.type | (d.writable<<1) | (c.active<<2) | (c.done<<3) |
              (!!c.error<<4) | (!rx.empty()<<5) | (!!free<<6) | (d.dirty<<7);
            break;
        case L0_FD_ERROR-L0_ID: v=c.error; break;
        case L0_FD_DONE-L0_ID: v=d.completed; break;
        case L0_FD_GEN_LO-L0_ID: v=d.generation; break;
        case L0_FD_GEN_HI-L0_ID: v=d.generation>>16; break;
        case L0_FD_OUT_FREE-L0_ID: v=free; break;
        default: v=0;
        }
        return true;
    }
    auto fail=[&](Word code) {
        c.error=code;
        c.done=false;
        d.sequential=~Addr{};
        linkEvent(k,4);
        return true;
    };
    if (off==10 && !v) return true;
    if (off==12 && (v==1 || v==6)) {
        cancelLink(k);
        c.active=c.done=false;
        c.next=c.error=0;
        d.phase=0;
        rx.clear();
        c.tx.clear();
        d.sequential=~Addr{};
        if (v==6) return fail(6);
        linkControl[k].irq=0;
        if (!d.retry) d.words=d.lba=d.count=d.completed=0;
        return true;
    }
    if (c.active) return fail(3);
    if (d.retry && !d.flush()) return fail(8);
    if (off==L0_FD_LBA_LO-L0_ID) { d.lba=pair(v,d.lba>>16); return true; }
    if (off==L0_FD_LBA_HI-L0_ID) { d.lba=pair(d.lba,v); return true; }
    if (off==L0_FD_COUNT-L0_ID) { d.count=v; return true; }
    if (off!=12 || v<2 || v>7) return fail(1);
    c.error=0;
    c.done=false;
    d.words=d.completed=0;
    if (!d.type && v!=2) return fail(2);
    if (v==2 || v==5 || v==7) {
        if (v==5 && !d.flush()) return fail(8);
        if (v==7 && !ejectDrive(k)) return fail(8);
        c.done=true;
        linkEvent(k,v==2 ? 1 : v==5 ? 2 : 8);
        return true;
    }
    if (!d.count) return fail(1);
    if (d.lba>=d.capacity() || d.count>d.capacity()-d.lba) return fail(5);
    if (v==4 && !d.writable) return fail(4);
    d.writing=v==4;
    c.active=true;
    scheduleCard(k,(d.sequential==d.lba ? 0 : d.type==2 ? 192000 : 720000)+interval(d));
    return true;
}

void Machine::driveComplete(int k) {
    auto &c=cards[k];
    auto &d=drives[k];
    c.active=false;
    c.done=true;
    c.next=0;
    d.sequential=d.lba+d.count;
    linkEvent(k,d.writing ? 2 : 1);
}

bool Machine::drivePort(int k, bool store, Word &v) {
    auto &d=drives[k];
    if (store) cards[k].tx.push_back(v);
    else {
        v=links[k].front();
        links[k].pop_front();
        d.completed=(d.words-links[k].size())/256;
        if (d.completed==d.count) driveComplete(k);
    }
    return true;
}

void Machine::driveTick(int k) {
    auto &d=drives[k];
    auto &c=cards[k];
    auto &rx=links[k];
    auto offset=(d.words%256)*2;
    auto index=d.lba+d.words/256;
    if (d.writing && !c.tx.empty()) {
        write(d.sector.data()+offset,c.tx.front());
        c.tx.pop_front();
        ++d.words;
        linkEvent(k,2);
        if (offset==510) {
            d.dirty=true;
            if (!d.block(index,true,d.sector.data())) {
                d.retry=true;
                d.sequential=~Addr{};
                c.tx.clear();
                return cardError(k,8);
            }
            if (++d.completed==d.count) return driveComplete(k);
        }
    } else if (!d.writing && rx.size()<256) {
        if (!offset && !d.block(index,false,d.sector.data())) {
            d.sequential=~Addr{};
            rx.clear();
            return cardError(k,8);
        }
        rx.push_back(read(d.sector.data()+offset));
        ++d.words;
        linkEvent(k,1);
        if (d.words==Addr(d.count)*256) return; // DONE on drain
    }
    scheduleCard(k,interval(d));
}
} // namespace fm
