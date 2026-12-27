#include "machine.hpp"
#include <cstdio>
#include <filesystem>
#include <type_traits>

namespace fm {
namespace {
// Canonical little-endian fields, never object padding, pointers or C++ container layout.
struct Archive {
    std::vector<Byte> bytes;
    bool loading{};
    size_t cursor{};
    bool legacy{};
    Addr version=3;
    Machine *mounted=nullptr;

    static void require(bool ok) {
        if (!ok) throw std::runtime_error("invalid or incompatible FM-16 snapshot");
    }
    template<class T> void field(T &v) {
        if constexpr (std::is_integral_v<T> || std::is_enum_v<T>) {
            if (loading) {
                require(cursor+sizeof(T)<=bytes.size());
                Tick x=0;
                for (size_t i=0;i<sizeof(T);++i) x|=Tick(bytes[cursor++])<<(8*i);
                if constexpr (std::is_same_v<T,bool>) require(x<=1);
                if constexpr (std::is_same_v<T,Stage>) require(x<=VectorHi);
                if constexpr (std::is_same_v<T,Input::Kind>) require(x<=Input::Pixels);
                v=static_cast<T>(x);
            } else {
                for (size_t i=0;i<sizeof(T);++i) bytes.push_back(Byte(Tick(v)>>(8*i)));
            }
        } else if constexpr (std::is_same_v<T,std::vector<Byte>>) {
            if (loading) {
                require(cursor+v.size()<=bytes.size());
                std::copy_n(bytes.data()+cursor,v.size(),v.data());
                cursor+=v.size();
            } else bytes.insert(bytes.end(),v.begin(),v.end());
        } else if constexpr (std::is_same_v<T,Machine::Store>) {
            (*this)(v.tick,v.address,v.value);
            require(v.address>=0x300000 && v.address<=0x31fffe);
        } else if constexpr (std::is_same_v<T,Input>) {
            (*this)(v.kind,v.tick,v.a,v.b,v.c);
            if (!legacy) queue(v.pixels,1024000);
        } else {
            for (auto &x:v) field(x);
        }
    }
    template<class... T> void operator()(T &...items) { (field(items),...); }
    template<class T> void queue(T &q,Addr limit) {
        Addr n=q.size();
        field(n);
        require(n<=limit);
        if (loading) q.resize(n);
        field(q);
    }
    // File-backed media are capabilities supplied by the running frontend.
    // Never reopen a pathname from a snapshot or roll back an edited image.
    void storage(Machine &m,int i) {
        auto &d=m.drives[i];
        auto &c=m.cards[i];
        bool external=bool(d.file);
        (*this)(d.model,d.type,d.count,d.completed,d.generation,d.lba,d.words,d.phase,
                d.sequential,d.writable,d.dirty,d.writing,d.retry,d.sector,external);
        require((d.model==1 || d.model==2) && (!d.type || d.type==d.model) &&
                d.phase<2097152 && (!d.type || c.id==Machine::FuryDrive));
        if (c.id==Machine::FuryDrive) {
            if (c.active) {
                require(d.type && d.count && d.lba<d.capacity() && d.count<=d.capacity()-d.lba &&
                    d.words<=Addr(d.count)*256 && d.completed<d.count);
                if (d.writing)
                    require(d.words+c.tx.size()<=Addr(d.count)*256 && m.links[i].empty());
                else require(m.links[i].size()<=d.words && c.tx.empty());
            } else require(!c.next);
            require(!d.retry || (d.dirty && d.writable && !c.active && d.lba<d.capacity()
                              && d.completed<d.capacity()-d.lba));
        }
        if (external) {
            require(d.type);
            if (loading) {
                auto &backing=mounted->drives[i];
                require(backing.file && backing.type==d.type && backing.writable==d.writable &&
                        backing.generation==d.generation && !backing.retry);
                d.file=backing.file;
                d.path=backing.path;
            }
            Tick digest=14695981039346656037ull;
            std::array<Byte,65536> block;
            auto f=d.file.get();
            require(!std::fseek(f,0,SEEK_END) && std::ftell(f)==long(d.capacity()*512));
            require(!std::fseek(f,0,SEEK_SET));
            for (Addr n=0;n<d.capacity();n+=128) {
                require(std::fread(block.data(),1,block.size(),f)==block.size());
                for (Byte b:block) digest=(digest^b)*1099511628211ull;
            }
            Tick saved=digest;
            field(saved);
            require(saved==digest);
        } else {
            auto size=d.capacity()*512;
            if (loading) {
                require(!mounted->drives[i].file && cursor+size<=bytes.size());
                d.image.resize(size);
            }
            require(d.image.size()==size);
            field(d.image);
        }
    }
    void machine(Machine &m) {
        auto &d=m.disk;
        Addr size=d.image.size();
        field(size);
        require(size==0 || size==33554432);
        if (loading) d.image.resize(size);
        (*this)(m.mem,m.io,m.ticks,m.samples,m.phase,m.turn,m.unlocked,m.owner,
                m.repeatAt,m.repeating,m.active,m.reserved,m.fetchedProgram);
        for(auto &c:m.cpu) {
            (*this)(c.r,c.flags,c.edges,c.mask,c.fault,c.ir,c.ext,c.saved,c.pc,c.next,c.addr,
                    c.target,c.sp,c.vector,c.stage,c.delay,c.count,c.index,c.entering,c.blocked,
                    c.exclusive,c.retired);
            require(c.count<=3 && c.index<=3 && c.vector<=ROM+1276);
        }
        for(auto &q:m.pipe) queue(q,32);
        for(auto &t:m.timers) (*this)(t.left,t.reload);
        for(auto &a:m.dma) {
            (*this)(a.src,a.dst,a.left,a.unread,a.eligible,a.control,a.status,a.error);
            queue(a.fifo,16);
        }
        queue(m.external,1000000);
        queue(m.effectWrites,16);
        field(m.controls);
        for(auto &p:m.programs) (*this)(p.fields,p.controls,p.valid);
        (*this)(m.allocation,m.age,m.noteSerial,m.loopPC,m.loopLeft,m.aramBusy);
        for(auto &v:m.voices)
            (*this)(v.a,v.b,v.position,v.level,v.elapsed,v.initial,v.low,v.stage,v.hold,
                v.bandState,v.lowState,v.band2,v.low2,v.fLevel,v.fInitial,v.fElapsed,v.lfoPhase,v.fStage);
        for(auto &e:m.effects)
            (*this)(e.base,e.phase,e.frames,e.words,e.mode,e.damping,e.stages,e.feedback);
        (*this)(m.noise,m.sequence,m.due);
        for(auto &l:m.line) (*this)(l.mode,l.x1,l.x2,l.y1,l.y2);
        queue(m.audio,88200);
        (*this)(d.image,d.writable,d.dirty,d.writing,d.busy,d.sector,d.channel,d.seek,
                d.phase,d.offset,d.end,d.next);
        queue(d.fifo,256);
        auto &v=m.video;
        (*this)(v.front,v.flip,v.list,v.src,v.dst,v.length,v.pos,v.hold,v.budget,v.customIcon,
                v.cursorColors,v.iconColors,v.mode,v.cmd,v.palette,v.cursor,v.fetched,v.phase,
                v.reverse,v.pending,v.x,v.y,v.dx,v.dy,v.err,v.value,v.background,v.frame);
        queue(m.keys,64);
        if (!legacy) field(m.nextCard);
        for(int i=0;i<4;++i) {
            if (legacy) { queue(m.links[i],256); continue; }
            auto &c=m.cards[i];
            (*this)(c.id,c.length,c.error,c.width,c.height,c.x,c.y,c.seq,c.drops,
                c.baud,c.framing,c.row,c.dial,c.plus,c.stale,c.active,c.done,c.offline,
                c.carrier,c.online,c.echo,c.raster,c.live,c.fresh,c.next,c.answer,c.last);
            require(!c.id || (c.id>=Machine::Modem && c.id<=(version>=3 ? Machine::FuryDrive : Machine::Ethernet)));
            require(c.baud>=300 && c.baud<=57600 && c.plus<=3);
            queue(c.tx,c.capacity());
            queue(c.reply,512);
            queue(c.command,80);
            queue(c.job,64000);
            queue(c.printed,64000);
            queue(c.pixels,1024000);
            queue(m.links[i],c.capacity());
            if (c.live) require(c.pixels.size()==(c.id==Machine::Camera ? 32000 : 1024000)
                || (c.id==Machine::Camera && !c.fresh && c.pixels.empty()));
            if (c.id==Machine::Camera) require(c.width==160 && c.height==100 && !c.x && !c.y);
            if (c.id==Machine::Scanner && c.next)
                require(c.width && c.height && c.width+c.x<=640 && c.height+c.y<=800);
            if (c.id==Machine::Ethernet && c.next)
                require(c.length>=14 && c.tx.size()==(c.length+1u)/2);
        }
        for(auto &s:m.samplers) {
            (*this)(s.installed,s.pending,s.overflow,s.mode,s.peak,s.low);
            queue(s.input,22050);
        }
        for(auto &l:m.linkControl) (*this)(l.irq,l.mask,l.dma,l.control);
        (*this)(m.attached,m.down);
        require(m.active<16 && m.owner>=-1 && m.owner<=1 && d.channel<4 &&
            (!d.busy || (d.offset<=d.end && d.end<=size)) && m.phase<24000000 &&
            v.mode<=5 && v.fetched>=0 && v.fetched<=25 && m.reg(ICON_INDEX)<=255);
        if (version>=3)
            for(int i=0;i<4;i++) storage(m,i);
        for(auto t:m.turn) require(t<10);
        if (version >= 4) {
            (*this)(m.pendingStep);
            require(m.pendingStep && m.cpu[m.ticks & 1].stage == Fetch);
        }
    }
};
static_assert(sizeof(int)==4 && sizeof(Stage)==4 && sizeof(Input::Kind)==4);
Tick checksum(std::span<const Byte> data) {
    Tick h=14695981039346656037ull;
    for(Byte x:data) h=(h^x)*1099511628211ull;
    return h;
}
}
Tick Machine::stateHash() {
    Archive a;
    a.bytes.reserve(mem.size()+disk.image.size()+2000000);
    // Preserve the old state encoding when the expansion was never used.
    a.version=2;
    for (int i=0;i<4;i++)
        if (cards[i].id==FuryDrive || drives[i].generation) a.version=3;
    if (pendingStep) a.version=4;
    a.machine(*this);
    return checksum(a.bytes);
}
void Machine::saveState(const std::string &path) {
    Archive a;
    a.bytes.reserve(mem.size()+disk.image.size()+2000000);
    Addr magic=0x53363146,version=pendingStep ? 4 : 3;
    a.version=version;
    a(magic,version);
    a.machine(*this);
    Tick hash=checksum(a.bytes);
    a(hash);
    auto *out=std::fopen(path.c_str(),"wbx");
    if (!out) throw std::runtime_error("choose a new snapshot path");
    auto written=std::fwrite(a.bytes.data(),1,a.bytes.size(),out);
    if (std::fclose(out) || written!=a.bytes.size()) throw std::runtime_error("snapshot write failed");
}
void Machine::loadState(const std::string &path) {
    Archive::require(std::filesystem::file_size(path)<=1120ull*1024*1024);
    Archive a{file(path),true};
    Archive::require(a.bytes.size()>=16);
    a.cursor=a.bytes.size()-8;
    Tick hash{};
    a(hash);
    a.bytes.resize(a.bytes.size()-8);
    Archive::require(hash==checksum(a.bytes));
    a.cursor=0;
    Addr magic{},version{};
    a(magic,version);
    Archive::require(magic==0x53363146 && (version>=1 && version<=4));
    a.legacy=version==1;
    a.version=version;
    a.mounted=this;
    for (auto &d:drives)
        if (d.file && version<3) throw std::runtime_error("unmount FuryDrive media first");
    Machine next;
    a.machine(next);
    Archive::require(a.cursor==a.bytes.size());
    if (!std::equal(mem.begin()+ROM,mem.begin()+ROM+32768,next.mem.begin()+ROM))
        throw std::runtime_error("snapshot ROM mismatch");
    if (!disk.image.empty() && disk.image!=next.disk.image)
        throw std::runtime_error("snapshot disk mismatch");
    next.trace=trace;
    next.record=record;
    next.recordPCM=recordPCM;
    next.profile=profile;
    *this=std::move(next);
}
} // namespace fm
