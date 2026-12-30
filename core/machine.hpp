#pragma once
#include "contract.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <deque>
#include <memory>
#include <cstdio>
#include <filesystem>
#include <ostream>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>
namespace fm {
using Byte = std::uint8_t;
using Word = std::uint16_t;
using Addr = std::uint32_t;
using Tick = std::uint64_t;
constexpr Addr ROM = 0xf00000, RAM = 0x100000, TOP = 0x140000;
constexpr Word Z = 1, N = 2, C = 4, V = 8, IE = 16;
inline Addr pair(Word l, Word h) {
    return l | (Addr(h) << 16);
}
inline Word read(const Byte *p) {
    return p[0] | p[1] << 8;
}
inline void write(Byte *p, Word w) {
    p[0] = w;
    p[1] = w >> 8;
}
enum Stage { Stopped, Fetch, Extension, Execute, Bus, VectorLo, VectorHi };
struct CPU {
    Word r[16]{}, flags{}, edges{}, mask{}, fault{}, ir{}, ext{}, saved[3]{};
    Addr pc{}, next{}, addr{}, target{}, sp{}, vector{};
    Stage stage = Stopped;
    unsigned delay{}, count{}, index{};
    bool entering{}, blocked{}, exclusive{};
    Tick retired{};
    Addr pointer(int b) const { return pair(r[b], r[b + 1]); }
    void stack(Addr p) {
        r[14] = p;
        r[15] = p >> 16;
    }
    void finish() {
        pc = next;
        stage = Fetch;
        blocked = false;
        retired++;
    }
};
struct Timer {
    Addr left{}, reload{};
};
struct Channel {
    Addr src{}, dst{}, left{}, unread{};
    Tick eligible{};
    Word control{}, status{}, error{};
    std::deque<Word> fifo;
    bool busy() const { return status & 1; }
    unsigned width() const { return control & 4 ? 2 : 1; }
};
struct Input {
    enum Kind { Key, Motion, Stick, Link, SamplerPlug, PCM, Clock, CardPlug, Line, Pixels } kind;
    Tick tick;
    int a, b, c;
    std::vector<Byte> pixels;
};
int instructionWords(Word);
enum class Actor { CPU0, CPU1, DMA0, DMA1, DMA2, DMA3, Prism, Clover };
struct Observer {
    virtual bool beforeFetch(int core) = 0;
    virtual void access(Actor, Addr, unsigned width, bool store, int old, Word value) = 0;
    virtual void trap(int core, int vector, int code) = 0;
    virtual ~Observer() = default;
};
struct Machine {
    Observer *observer{}; // Borrowed only while advancing a debug session.
    bool pendingStep{}; // Tick prefix complete, selected CPU has yet to fetch.
    void observe(Actor actor, Addr p, unsigned width, bool store, int old, Word value) {
        if (observer)
            observer->access(actor, p, width, store, old, value);
    }
    Word deviceWord(Actor actor, Addr p) {
        Word value = read(&mem[p]);
        observe(actor, p, 2, false, value, value);
        return value;
    }
    Byte deviceByte(Actor actor, Addr p) {
        Byte value = mem[p];
        observe(actor, p, 1, false, value, value);
        return value;
    }
    void prismWrite(Addr p, Byte value) {
        observe(Actor::Prism, p, 1, true, mem[p], value);
        mem[p] = value;
    }
    std::ostream *trace{}, *record{};
    bool recordPCM{}, fetchedProgram{};
    struct BusProfile { Tick requests{}, grants{}, reserved{}; };
    std::array<BusProfile,10> *profile{};
    void inputEvent(const char *name, int a, int b);
    void log(const char *kind, unsigned id, Addr address, Word value) {
        if (trace)
            *trace << ticks << ' ' << kind << ' ' << id << ' ' << address << ' ' << value << '\n';
    }
    std::vector<Byte> mem = std::vector<Byte>(1 << 24);
    Word io[768]{};
    Word &reg(Addr a) { return io[(a - MODEL) / 2]; }
    CPU cpu[2];
    std::deque<Word> pipe[2];
    Timer timers[2];
    Channel dma[4];
    Tick ticks{}, samples{};
    Addr phase{};
    unsigned turn[10]{};
    bool unlocked{};
    int owner = -1;
    Machine() {
        reg(ICON_X) = 620;
        reg(ICON_Y) = 380;
        cpu[0].pc = ROM;
        cpu[0].stack(TOP);
        cpu[0].stage = Fetch;
    }
    void load(std::span<const Byte> rom) {
        if (rom.size() > 32768)
            throw std::runtime_error("oversized ROM");
        std::copy(rom.begin(), rom.end(), mem.begin() + ROM);
    }
    std::deque<Input> external;
    void schedule(Input e);
    void deliver();
    Tick repeatAt{};
    Word repeating{};
    void run(Tick n);
    Tick stateHash();
    void saveState(const std::string &path);
    void loadState(const std::string &path);
    // Per-tick entry points. The inline fast paths skip the out-of-line
    // bodies on ticks where they would return without changing state.
    void step(int i) {
        auto &c = cpu[i];
        if (c.stage == Stopped || c.stage == Bus)
            return;
        if (c.stage == Execute && !c.blocked && c.delay > 1) {
            --c.delay;
            return;
        }
        execute(i);
    }
    void execute(int);
    void grant(int);
    void arbitrate() {
        if (active || cpu[0].stage == Bus || cpu[1].stage == Bus)
            arbitrateBus();
    }
    void arbitrateBus();
    void trap(int, int, int = 0);
    void push(int, int);
    bool executable(Addr p) const {
        return !(p & 1) && ((!unlocked && p < 0x40000) || (p >= ROM && p < ROM + 32768));
    }
    Word pending(int i) const {
        return cpu[i].edges | (!pipe[1 - i].empty()) | (!keys.empty() ? 1024 : 0) |
               ((pipe[i].size() < 32) << 1);
    }
    void event(Word bits) {
        for (auto &c : cpu)
            c.edges |= bits;
    }
    bool access(int, Addr, bool, Word &);
    unsigned active{};
    bool endpoint(Addr, bool, Word &, bool, bool viaDMA = true);
    bool reserved[10]{};
    void start(int);
    void stop(int, int);
    void devices();
    using Controls = std::array<Word,X_COUNT>;
    static constexpr Controls defaults{128,128,255,255,4096,4096,0,0,0,0,2047};
    Controls controls[4]{defaults,defaults,defaults,defaults};
    struct Program {
        std::array<Word,23> fields{};
        Controls controls{};
        bool valid{};
    };
    std::array<Program,128> programs{};
    std::array<int,4> allocation{-1,-1,-1,-1};
    Tick age[4]{}, noteSerial{};
    Addr loopPC{}, loopLeft{}, aramBusy{};
    bool program(int voice, unsigned slot, bool save);
    Tick nextDelay();
    void sequenceTick();
    struct Voice {
        Addr a{}, b{}, position{}, level{}, elapsed{}, initial{};
        int low{}, stage{}, hold{}, bandState{}, lowState{}, band2{}, low2{};
        Addr fLevel{}, fInitial{}, fElapsed{}, lfoPhase{};
        int fStage{};
    };
    Voice voices[4];
    struct Effect {
        Addr base{}, phase{}, frames{}, words{};
        int mode{}, damping[2]{}, stages[4]{}, feedback{};
    } effects[4];
    int processEffect(int voice, int input);
    Addr noise = 1, sequence{};
    Tick due{};
    struct OutputState {
        unsigned mode{};
        int x1{}, x2{}, y1{}, y2{};
    } line[2];
    std::int16_t lineSample(unsigned channel, int dac);
    std::deque<std::int16_t> audio;
    // Effect writes retire in Clover's reserved ARAM slots.
    struct Store { Tick tick; Addr address; Word value; };
    std::deque<Store> effectWrites;
    bool clockedSample{};
    void sample();
    bool sound(Addr, bool, Word &);
    struct Drive {
        std::vector<Byte> image;
        bool writable{}, dirty{}, writing{}, busy{};
        std::array<Byte, 512> sector{};
        unsigned channel{}, seek{}, phase{}, offset{}, end{}, next = 0xffffffff;
        std::deque<Word> fifo;
    };
    Drive disk;
    bool mount(std::vector<Byte>, bool);
    void eject();
    void diskTick();
    void diskEnd(int);
    bool storage(Addr, bool, Word &);
    struct Display {
        Addr front{}, flip{}, list{}, src{}, dst{}, length{}, pos{}, hold{}, budget{};
        std::array<Byte, 512> customIcon{};
        Word cursorColors[16]{0, 0xffff};
        Word iconColors[16]{0x0803, 0xffff, 0x243d, 0x47ff, 0xfe40, 0xf940, 0x57ec, 0x4310,
                            0x0000, 0xbdf7, 0x801f, 0xf81f, 0xfd20, 0xffe0, 0x07e0, 0x07ff};
        Word mode = 4, cmd[25]{}, palette[256]{}, cursor[64]{};
        int fetched{}, phase{};
        bool reverse{}, pending{};
        int x{}, y{}, dx{}, dy{}, err{};
        Byte value{};
        std::vector<Word> background = std::vector<Word>(640 * 400);
        std::vector<Word> frame = std::vector<Word>(640 * 400);
    } video;
    void layers(int, int, Word *, const Byte *const *);
    bool raster(int, const Byte **);
    void overlay(int, Word *);
    void scan() { scan(ticks % 1000 == 0); }
    // run() tracks line starts with a countdown. lineStart == (ticks % 1000 == 0).
    void scan(bool lineStart) {
        auto &d = video;
        if (lineStart)
            scanLine();
        reserved[2] = d.budget || d.phase || (reg(GPU) == 1 && ticks % 4 != 3);
        if (d.budget)
            --d.budget;
        else if (reserved[2] && reg(GPU) == 1)
            render();
        reserved[4] = reg(GPU) == 1 && d.fetched == 10 && d.cmd[0] == 3;
    }
    void scanLine();
    void render();
    bool peripheral(Addr, bool, Word &);
    std::deque<Word> keys, links[4];
    enum Profile : Word { Modem=3, Printer, Scanner, Camera, Ethernet, FuryDrive };
    struct LinkDrive {
        std::shared_ptr<std::FILE> file;
        std::filesystem::path path;
        std::vector<Byte> image;
        std::array<Byte,512> sector{};
        Word model=1, type{}, count{}, completed{};
        Addr generation{}, lba{}, words{}, phase{}, sequential=~Addr{};
        bool writable{}, dirty{}, writing{}, retry{};
        Addr capacity() const { return type==2 ? 524288 : type ? 65536 : 0; }
        std::shared_ptr<std::FILE> openImage(const std::filesystem::path &, bool allowWrites) const;
        bool block(Addr, bool, Byte *);
        bool backingHash(Tick &digest) const;
        bool flush();
    } drives[4];
    bool mountDrive(int, const std::filesystem::path &, bool);
    bool mountDrive(int, std::vector<Byte>, bool);
    bool ejectDrive(int);
    bool driveRegister(int, unsigned, bool, Word &);
    void driveTick(int);
    void driveComplete(int);
    bool drivePort(int, bool, Word &);
    struct Card {
        Word id{}, length{}, error{}, width{}, height{}, x{}, y{}, seq{}, drops{},
             baud=9600, framing{}, row{}, dial{}, plus{}, stale{};
        bool active{}, done{}, offline{}, carrier{}, online{}, echo=true, raster{}, live{}, fresh{};
        Tick next{}, answer{}, last{};
        std::deque<Word> tx;
        std::deque<Byte> reply;
        std::string command;
        std::vector<Byte> job, printed, pixels;
        Word capacity() const { return id==Camera ? 16000 : id==Scanner ? 640 : id==Ethernet ? 1024 : 256; }
    } cards[4];
    Tick nextCard=~Tick{};
    void installCard(int, Word);
    void lineState(int, bool);
    void awaitCamera(int);
    void feedPixels(int, std::vector<Byte>);
    void cardTick();
    void cardError(int, Word);
    void scheduleCard(int, Tick);
    void cancelLink(int);
    bool cardRegister(int, unsigned, bool, Word &);
    void serialTick(int);
    void imageTick(int);
    void sendFrame(int);
    struct Sampler {
        bool installed{}, pending{}, overflow{};
        enum Mode : Word { Off, Record, Monitor } mode{};
        Word peak{};
        Byte low{};
        std::deque<Byte> input;
        static constexpr unsigned capacity = 256; // guest FIFO in words
    } samplers[4];
    void installSampler(int port);
    void feedSampler(int port, std::span<const Byte> pcm);
    void sampleInputs();
    struct LinkControl {
        Word irq{}, mask = 15, dma = 3, control{};
    } linkControl[4];
    void linkEvent(int port, Word bits);
    bool attached[4]{}, down[512]{};
    void key(Word, bool);
    void mouse(int, int, Word);
    void attach(int, bool);
    bool ready(Addr, bool);
};
void replay(Machine &, const std::string &);
std::vector<Byte> file(const std::string &);
} // namespace fm
