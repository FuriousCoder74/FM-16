#include "machine.hpp"
#include <charconv>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
using namespace fm;

namespace {
constexpr const char *help = R"(furydbg ROM [--disk image.f32] [--map symbols.map]
Read commands on stdin. Each response is one JSON line. Numbers accept decimal or 0x hex.
  save PATH / restore PATH       save a new local state or resume it
  hash                           canonical state checksum
  when CORE REG VALUE MAX_TICKS  stop when register equals value
  state                          inspect CPUs, pipes, DMA, disk, video and audio
  run TICKS                      advance the whole machine
  step CORE MAX_TICKS            advance to next retirement or limit
  until CORE ADDRESS MAX_TICKS   stop before fetch at PC or limit
  watch ADDRESS MAX_TICKS        stop on a changed byte or limit
  peek ADDRESS BYTES             read 1..4096 memory bytes without MMIO
  profile TICKS                  measure virtual activity over the interval
  quit                           end session
Addresses also accept exact names from the map. The disk is read-only.
)";

Tick number(std::string_view token, int base = 10) {
    if (token.starts_with("0x") || token.starts_with("0X")) {
        token.remove_prefix(2);
        base = 16;
    }
    Tick value{};
    auto end = token.data() + token.size();
    auto result = std::from_chars(token.data(), end, value, base);
    if (result.ec != std::errc{} || result.ptr != end)
        throw std::runtime_error("invalid number or unknown symbol");
    return value;
}

struct Debugger {
    Machine m;
    std::map<std::string, Tick> names;

    void loadMap(const std::string &path) {
        std::ifstream input(path);
        if (!input)
            throw std::runtime_error("cannot open symbol map");
        std::string line;
        while (std::getline(input, line)) {
            std::istringstream row(line);
            std::string value, name, extra;
            if (!(row >> value >> name) || row >> extra ||
                !names.emplace(name, number(value, 16)).second)
                throw std::runtime_error("bad map entry: " + line);
        }
    }

    Addr address(const std::string &token, Tick length) const {
        Tick p = names.contains(token) ? names.at(token) : number(token);
        if (length && length <= 4096) {
            for (const auto &[start, end] : memoryRegions)
                if (p >= start && p < end && length <= end - p)
                    return Addr(p);
        }
        throw std::runtime_error("expected 1..4096 bytes in a single memory region");
    }

    void state(const char *reason) {
        std::cout << "{\"reason\":\"" << reason << "\",\"ticks\":" << m.ticks << ",\"cpu\":[";
        for (int k = 0; k < 2; ++k) {
            auto &c = m.cpu[k];
            std::cout << (k ? "," : "") << "{\"pc\":" << c.pc << ",\"stage\":" << c.stage
                      << ",\"blocked\":" << c.blocked << ",\"retired\":" << c.retired
                      << ",\"fault\":" << c.fault << ",\"flags\":" << c.flags
                      << ",\"mask\":" << c.mask << ",\"pending\":" << m.pending(k)
                      << ",\"ir\":" << c.ir << ",\"extension\":" << c.ext << ",\"regs\":[";
            for (int i = 0; i < 16; ++i)
                std::cout << (i ? "," : "") << c.r[i];
            std::cout << "],\"outgoing\":[";
            for (size_t i = 0; i < m.pipe[k].size(); ++i)
                std::cout << (i ? "," : "") << m.pipe[k][i];
            std::cout << "]}";
        }
        std::cout << "],\"dma\":[";
        for (int k = 0; k < 4; ++k) {
            auto &d = m.dma[k];
            std::cout << (k ? "," : "") << "{\"src\":" << d.src << ",\"dst\":" << d.dst
                      << ",\"left\":" << d.left << ",\"status\":" << d.status
                      << ",\"error\":" << d.error << "}";
        }
        std::cout << "],\"disk\":{\"busy\":" << m.disk.busy << ",\"offset\":" << m.disk.offset
                  << ",\"lba\":" << m.reg(LBA) << ",\"error\":" << m.reg(DISK_ERR)
                  << "},\"video\":{\"mode\":" << m.video.mode << ",\"front\":" << m.video.front
                  << ",\"gpu\":" << m.reg(GPU) << ",\"error\":" << m.reg(VIDEO_ERR)
                  << "},\"audio\":{\"samples\":" << m.samples << ",\"play\":" << m.reg(PLAY)
                  << ",\"error\":" << m.reg(SOUND_ERR) << ",\"voices\":[";
        for (int k = 0; k < 4; ++k) {
            auto &v = m.voices[k];
            std::cout << (k ? "," : "") << "{\"position\":" << v.position
                      << ",\"stage\":" << v.stage << ",\"level\":" << v.level << "}";
        }
        std::cout << "]}}" << std::endl;
    }

    void profile(Tick duration) {
        Tick retired[2]{};
        Tick blocked[2]{}, full[2]{}, bus[2]{}, dma[4]{}, disk{}, gpu{};
        Tick samples = m.samples;
        std::array<Machine::BusProfile,10> counters{};
        m.profile=&counters;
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
            m.run(1);
            retired[selected] += m.cpu[selected].retired > before;
        }
        std::cout << "{\"ticks\":" << m.ticks << ",\"duration\":" << duration << ",\"cpu\":[";
        for (int k = 0; k < 2; ++k)
            std::cout << (k ? "," : "") << "{\"retired\":" << retired[k]
                      << ",\"blocked_ticks\":" << blocked[k] << ",\"bus_ticks\":" << bus[k]
                      << ",\"full_pipe_ticks\":" << full[k] << "}";
        std::cout << "],\"dma_busy_ticks\":[" << dma[0] << "," << dma[1] << "," << dma[2]
                  << "," << dma[3] << "],\"disk_busy_ticks\":" << disk
                  << ",\"gpu_busy_ticks\":" << gpu << ",\"samples\":" << m.samples - samples
                  << ",\"buses\":[";
        m.profile=nullptr;
        for (size_t i=0;i<counters.size();++i) {
            const auto &b=counters[i];
            std::cout << (i ? "," : "") << "{\"requests\":" << b.requests
                      << ",\"grants\":" << b.grants << ",\"reserved_ticks\":" << b.reserved << "}";
        }
        std::cout << "]}" << std::endl;
    }

    bool command(const std::string &line) {
        std::istringstream row(line);
        std::vector<std::string> args;
        for (std::string word; row >> word;)
            args.push_back(word);
        if (args.empty() || args[0].starts_with("#"))
            return true;
        auto &op = args[0];
        if (op == "quit" && args.size() == 1)
            return false;
        if (op=="hash" && args.size()==1) {
            std::cout << "{\"hash\":\"" << std::hex << m.stateHash() << std::dec << "\"}" << std::endl;
        } else if ((op=="save" || op=="restore") && args.size()==2) {
            if (op=="save") m.saveState(args[1]);
            else m.loadState(args[1]);
            state(op.c_str());
        } else if (op=="when" && args.size()==5) {
            auto k=number(args[1]), r=number(args[2]), v=number(args[3]), ticks=number(args[4]);
            if (k>1 || r>15 || v>65535) throw std::runtime_error("invalid register condition");
            while (m.cpu[k].r[r]!=v && ticks) { m.run(1); --ticks; }
            state(m.cpu[k].r[r]==v ? "when" : "limit");
        } else if (op == "state" && args.size() == 1) {
            state("state");
        } else if (op == "peek" && args.size() == 3) {
            auto length = number(args[2]);
            auto p = address(args[1], length);
            std::cout << "{\"address\":" << p << ",\"bytes\":[";
            for (Tick i = 0; i < length; ++i)
                std::cout << (i ? "," : "") << unsigned(m.mem[p + i]);
            std::cout << "]}" << std::endl;
        } else if ((op == "run" || op == "profile") && args.size() == 2) {
            auto duration = number(args[1]);
            if (op == "profile")
                profile(duration);
            else {
                m.run(duration);
                state("run");
            }
        } else if ((op == "watch" && args.size() == 3) || (op == "step" && args.size() == 3) ||
                   (op == "until" && args.size() == 4)) {
            auto k = op == "watch" ? 0 : number(args[1]);
            if (k > 1)
                throw std::runtime_error("expected core 0 or 1");
            auto p = op == "watch" ? address(args[1], 1) : op == "until" ? address(args[2], 2) : 0;
            if (op == "until" && ((p & 1) || (p >= RAM && p < ROM)))
                throw std::runtime_error("expected aligned code address");
            auto &c = m.cpu[k];
            auto retired = c.retired;
            auto value = m.mem[p];
            auto limit = number(args.back());
            auto hit = [&] {
                if (op == "watch")
                    return m.mem[p] != value;
                if (op == "step")
                    return c.retired > retired;
                return c.stage == Fetch && c.pc == p;
            };
            while (!hit() && limit) {
                m.run(1);
                --limit;
            }
            state(hit() ? op.c_str() : "limit");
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
        d.m.load(file(argv[1]));
        for (int i = 2; i < argc; i += 2) {
            if (i+1 == argc)
                throw std::runtime_error("missing option value");
            std::string key = argv[i];
            if (key == "--disk" && d.m.disk.image.empty()) {
                if (!d.m.mount(file(argv[i+1]), false))
                    throw std::runtime_error("invalid image size");
            } else if (key == "--map" && d.names.empty())
                d.loadMap(argv[i+1]);
            else
                throw std::runtime_error("unknown or repeated option: " + key);
        }
        std::string line;
        while (std::getline(std::cin, line) && d.command(line)) {}
    } catch (const std::exception &error) {
        std::cerr << error.what() << "\n";
        return 1;
    }
}
