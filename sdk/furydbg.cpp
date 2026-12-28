#include "debug.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
using namespace fm;
using namespace fm::debug;

namespace {
constexpr const char *help =
    R"(furydbg ROM [--disk image.f32] [--replay controls.txt] [--map symbols.map | --debug-map app.fmdebug.json]
Read commands on stdin. Each response is one JSON line. Numbers accept decimal or 0x hex.
  save PATH / restore PATH       save a new local state or resume it
  hash                           canonical state checksum
  when CORE REG VALUE MAX_TICKS  stop when register equals value
  state                          inspect CPUs, pipes, DMA, disk, video and audio
  run TICKS                      advance the whole machine
  step CORE MAX_TICKS            advance to next retirement or limit
  cursor CORE TARGET [MAX_TICKS]  run to the next matching fetch or fault
  until CORE ADDRESS MAX_TICKS   stop before fetch at PC or limit
  watch ADDRESS MAX_TICKS        stop on a changed byte or limit
  peek ADDRESS BYTES             read 1..4096 memory bytes without MMIO
  profile TICKS                  measure virtual activity over the interval
  capabilities / reset / pause
  symbols load PATH / symbols list
  break add 0|1|both TARGET [if R0==1] / break source PATH:LINE 0|1|both
  break list / break del ID / watch list / watch del ID
  watch add read|write|access ADDRESS BYTES [all|cpu|cpu0|cpu1|dma|dma0..3|prism|clover]
  continue [MAX_TICKS] / tick / step|next|out CORE [MAX_TICKS]
  regs CORE / disasm ADDRESS COUNT / words ADDRESS COUNT
  device system|pipes|dma|prism|clover|disk|input|link
  trace start [ACTOR [CAPACITY]] / trace read / trace stop
  quit                           end session
Addresses also accept exact names from the map. The disk is read-only.
)";

int core(const std::string &token, bool both = false) {
    if (both && token == "both")
        return 2;
    auto i = number(token);
    if (i > 1)
        throw std::runtime_error("expected core 0 or 1");
    return int(i);
}

struct Debugger {
    Machine m;
    Session session{m};
    std::vector<Byte> rom;
    std::string controls;

    void loadMap(const std::string &path) {
        std::ifstream input(path);
        if (!input)
            throw std::runtime_error("cannot open symbol map");
        std::string line;
        while (std::getline(input, line)) {
            std::istringstream row(line);
            std::string value, name, extra;
            if (!(row >> value >> name) || row >> extra ||
                !session.legacy.emplace(name, number(value, 16)).second)
                throw std::runtime_error("bad map entry: " + line);
        }
    }

    void profile(Tick duration) {
        Tick retired[2]{};
        Tick blocked[2]{}, full[2]{}, bus[2]{}, dma[4]{}, disk{}, gpu{};
        Tick samples = m.samples;
        std::array<Machine::BusProfile, 10> counters{};
        m.profile = &counters;
        for (Tick n = 0; n < duration; ++n) {
            for (int k = 0; k < 2; ++k) {
                auto &c = m.cpu[k];
                blocked[k] += c.blocked && c.stage != Stopped;
                full[k] += m.pipe[k].size() == 32;
                bus[k] += c.stage == Bus;
            }
            for (int k = 0; k < 4; ++k)
                dma[k] += m.dma[k].busy();
            disk += m.disk.busy;
            gpu += m.reg(GPU) == 1;
            auto selected = m.ticks & 1;
            auto before = m.cpu[selected].retired;
            if (!n || session.tracing())
                session.advance(Action::Profile, 1);
            else
                m.run(1);
            retired[selected] += m.cpu[selected].retired > before;
        }
        std::cout << "{\"ticks\":" << m.ticks << ",\"duration\":" << duration << ",\"cpu\":[";
        for (int k = 0; k < 2; ++k)
            std::cout << (k ? "," : "") << "{\"retired\":" << retired[k]
                      << ",\"blocked_ticks\":" << blocked[k] << ",\"bus_ticks\":" << bus[k]
                      << ",\"full_pipe_ticks\":" << full[k] << "}";
        std::cout << "],\"dma_busy_ticks\":[" << dma[0] << "," << dma[1] << "," << dma[2] << ","
                  << dma[3] << "],\"disk_busy_ticks\":" << disk << ",\"gpu_busy_ticks\":" << gpu
                  << ",\"samples\":" << m.samples - samples << ",\"buses\":[";
        m.profile = nullptr;
        for (size_t i = 0; i < counters.size(); ++i) {
            const auto &b = counters[i];
            std::cout << (i ? "," : "") << "{\"requests\":" << b.requests
                      << ",\"grants\":" << b.grants << ",\"reserved_ticks\":" << b.reserved << "}";
        }
        std::cout << "]}" << std::endl;
    }

    bool command(const std::string &line) {
        std::istringstream row(line);
        std::vector<std::string> args;
        for (std::string word; row >> std::quoted(word);)
            args.push_back(word);
        if (args.empty() || args[0].starts_with("#"))
            return true;
        auto &op = args[0];
        auto n = args.size();
        auto send = [](const string &s) { std::cout << s << std::endl; };
        auto id = [&](unsigned value) { send("{\"id\":" + std::to_string(value) + "}"); };
        auto go = [&](Action a, Tick ticks, int k = 0, Addr p = 0, Word v = 0) {
            auto stop = session.advance(a, ticks, k, p, v);
            send(session.state(stop.reason, stop.reason != "watch" && stop.reason != "run"));
        };
        constexpr Tick budget = 50000000;
        if (op == "quit" && n == 1)
            return false;
        if (op == "capabilities" && n == 1)
            send(R"({"protocol":2,"map":"fm16-debug-map-v1","cores":2,"read_only":true})");
        else if (op == "hash" && n == 1)
            send("{\"hash\":" + quote(hex(m.stateHash())) + "}");
        else if ((op == "save" || op == "restore") && n == 2) {
            if (op == "save")
                m.saveState(args[1]);
            else {
                m.loadState(args[1]);
                session.rewind();
            }
            send(session.state(op));
        } else if (op == "reset" && n == 1) {
            Machine fresh;
            fresh.load(rom);
            if (!controls.empty())
                replay(fresh, controls);
            if (!m.disk.image.empty())
                fresh.mount(std::move(m.disk.image), false);
            m = std::move(fresh);
            session.rewind();
            send(session.state(op));
        } else if (op == "symbols" && n == 3 && args[1] == "load") {
            session.loadMap(args[2]);
            send("{\"boot_id\":" + quote(session.map.boot) + "}");
        } else if (op == "symbols" && n == 2 && args[1] == "list") {
            std::ostringstream out;
            out << "{\"symbols\":[";
            bool comma = false;
            for (auto &[name, l] : session.map.symbols) {
                out << (comma ? "," : "") << "{\"name\":" << quote(name)
                    << ",\"kind\":" << quote(l.kind) << ",\"address\":" << l.address
                    << ",\"path\":" << quote(l.path) << ",\"line\":" << l.line << "}";
                comma = true;
            }
            send(out.str() + "]}");
        } else if ((op == "watch" || op == "break") && n == 2 && args[1] == "list")
            send(session.list(op == "watch"));
        else if ((op == "watch" || op == "break") && n == 3 && args[1] == "del") {
            auto target = number(args[2]);
            auto match = [&](auto &item) { return item.id == target; };
            if (!(op == "watch" ? std::erase_if(session.watches, match)
                                : std::erase_if(session.breaks, match)))
                throw std::runtime_error("unknown ID");
            id(unsigned(target));
        } else if (op == "break" && (n == 4 || (n == 6 && args[4] == "if")) &&
                   (args[1] == "add" || args[1] == "source")) {
            bool source = args[1] == "source";
            id(session.addBreak(core(args[source ? 3 : 2], true), args[source ? 2 : 3],
                                n == 6 ? args[5] : ""));
        } else if (op == "watch" && (n == 5 || n == 6) && args[1] == "add")
            id(session.addWatch(args[2], session.address(args[3]), number(args[4]),
                                n == 6 ? args[5] : "all"));
        else if (op == "when" && n == 5) {
            auto r = number(args[2]), v = number(args[3]);
            if (r > 15 || v > 65535)
                throw std::runtime_error("invalid register condition");
            go(Action::When, number(args[4]), core(args[1]), Addr(r), Word(v));
        } else if ((op == "state" || op == "pause") && n == 1)
            send(session.state(op));
        else if (op == "regs" && n == 2)
            send(session.devices("cpu" + std::to_string(core(args[1]))));
        else if (op == "device" && n == 2)
            send("{\"device\":" + quote(args[1]) + ",\"state\":" + session.devices(args[1]) + "}");
        else if ((op == "peek" || op == "words") && n == 3) {
            auto count = number(args[2]);
            unsigned width = op == "words" ? 2 : 1;
            if (count > 4096)
                throw std::runtime_error("range too large");
            auto p = memory(session.address(args[1]), count * width);
            if (p % width)
                throw std::runtime_error("unaligned word");
            std::ostringstream out;
            out << "{\"address\":" << p << ",\"bank\":" << quote(regionNames[region(p)])
                << ",\"offset\":" << p - memoryRegions[region(p)][0]
                << (width == 2 ? ",\"words\":[" : ",\"bytes\":[");
            for (Tick i = 0; i < count; ++i)
                out << (i ? "," : "") << (width == 2 ? read(&m.mem[p + i * 2]) : m.mem[p + i]);
            send(out.str() + "]}");
        } else if (op == "disasm" && n == 3) {
            auto p = session.address(args[1]);
            auto count = number(args[2]);
            if (!count || count > 1024)
                throw std::runtime_error("expected 1..1024 instructions");
            std::ostringstream out;
            out << "{\"instructions\":[";
            for (Tick i = 0; i < count && code(p); ++i) {
                if (i && !session.map.program.empty() && p < ROM && !session.map.lines.contains(p))
                    break;
                auto ins = session.instruction(p);
                out << (i ? "," : "") << "{\"address\":" << p << ",\"bytes\":" << ins.size
                    << ",\"text\":" << quote(ins.text) << ",\"word\":" << ins.word
                    << ",\"extension\":" << ins.extension << ",\"symbol\":" << quote(ins.symbol);
                if (auto loc = ins.source)
                    out << ",\"path\":" << quote(loc->path) << ",\"line\":" << loc->line
                        << ",\"column\":" << loc->column << ",\"source\":" << quote(loc->text);
                out << "}";
                p += ins.size;
            }
            send(out.str() + "]}");
        } else if (op == "trace" && n >= 2 && n <= 4 && args[1] == "start") {
            session.traceStart(n >= 3 ? args[2] : "all", n == 4 ? number(args[3]) : 1024);
            send("{\"trace\":\"started\"}");
        } else if (op == "trace" && n == 2 && (args[1] == "stop" || args[1] == "read")) {
            if (args[1] == "stop")
                session.traceStop();
            std::ostringstream out;
            out << "{\"lost\":" << session.lost << ",\"events\":[";
            bool comma = false;
            for (auto &event : session.trace) {
                out << (comma ? "," : "") << event;
                comma = true;
            }
            send(out.str() + "]}");
        } else if (op == "profile" && n == 2)
            profile(number(args[1]));
        else if (op == "run" && n == 2)
            go(Action::Run, number(args[1]));
        else if (op == "continue" && n <= 2)
            go(Action::Continue, n == 2 ? number(args[1]) : budget);
        else if (op == "tick" && n == 1)
            go(Action::TickOnce, 1);
        else if ((op == "step" || op == "next" || op == "out") && (n == 2 || n == 3))
            go(op == "step"   ? Action::Step
               : op == "next" ? Action::Next
                              : Action::Out,
               n == 3 ? number(args[2]) : budget, core(args[1]));
        else if ((op == "until" && n == 4) || (op == "cursor" && (n == 3 || n == 4))) {
            auto targets = session.resolve(args[2]);
            if (targets.size() != 1)
                throw std::runtime_error("expected one destination");
            go(op == "cursor" ? Action::Cursor : Action::Until, n == 4 ? number(args[3]) : budget,
               core(args[1]), targets.front());
        } else if (op == "watch" && n == 3) {
            auto p = memory(session.address(args[1]), 1);
            go(Action::Change, number(args[2]), 0, p, m.mem[p]);
        } else
            throw std::runtime_error("invalid command, see --help");
        return true;
    }
};
} // namespace

int main(int argc, char **argv) {
    if (argc < 2 || std::string(argv[1]) == "--help") {
        std::cout << help;
        return argc < 2 ? 2 : 0;
    }
    try {
        Debugger d;
        d.rom = file(argv[1]);
        d.m.load(d.rom);
        std::string sidecar;
        for (int i = 2; i < argc; i += 2) {
            if (i + 1 == argc)
                throw std::runtime_error("missing option value");
            std::string key = argv[i];
            if (key == "--disk" && d.m.disk.image.empty()) {
                if (!d.m.mount(file(argv[i + 1]), false))
                    throw std::runtime_error("invalid image size");
            } else if (key == "--replay" && d.controls.empty())
                d.controls = argv[i + 1];
            else if (key == "--map" && d.session.legacy.empty() && sidecar.empty())
                d.loadMap(argv[i + 1]);
            else if (key == "--debug-map" && d.session.legacy.empty() && sidecar.empty())
                sidecar = argv[i + 1];
            else
                throw std::runtime_error("unknown or repeated option: " + key);
        }
        if (!d.controls.empty())
            replay(d.m, d.controls);
        if (!sidecar.empty())
            d.session.loadMap(sidecar);
        std::string line;
        int result = 0;
        while (std::getline(std::cin, line)) {
            try {
                if (!d.command(line))
                    break;
            } catch (const std::exception &e) {
                std::cout << "{\"error\":" << quote(e.what()) << "}" << std::endl;
                result = 1;
            }
        }
        return result;
    } catch (const std::exception &error) {
        std::cerr << error.what() << "\n";
        return 1;
    }
}
