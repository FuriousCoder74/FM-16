// Determinism suite shared by FM-16 OS ("selftest = quick" or "full" in
// fm16.txt) and the desktop tool pi/tools/selftest.cpp.
//
// pi/tests/determinism.suite lists scenarios: a ROM program or FuryOS with a
// disk, optional recorded or generated input, and a run length. Each scenario
// prints the whole-machine state hash (CPU, memory, pipes, DMA, video, Clover,
// FuryLink, disk image) and a running hash of every audio sample at regular
// checkpoints:
//
//   selftest NAME TICK STATEHASH AUDIOHASH
//
// Identical lines from two builds mean identical emulation, checkpoint for
// checkpoint. pi/tools/determinism.py compares the current core with an older
// revision, arm64 with x86_64, and the Raspberry Pi with the desktop.
#pragma once
#include "machine.hpp"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace pi {

struct Scenario {
    std::string name, program, disk, input, tier;
    bool writable = false;
    fm::Tick ticks = 0, every = 0;
};

// Columns: name program disk mode input ticks every tier; "-" for none.
inline std::vector<Scenario> parseSuite(const std::string &text) {
    std::vector<Scenario> suite;
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        if (auto hash = line.find('#'); hash != std::string::npos) line.erase(hash);
        std::istringstream row(line);
        Scenario s;
        std::string mode;
        if (!(row >> s.name)) continue;
        if (!(row >> s.program >> s.disk >> mode >> s.input >> s.ticks >> s.every >> s.tier) || !s.ticks ||
            !s.every || (mode != "-" && mode != "ro" && mode != "rw"))
            throw std::runtime_error("bad suite line: " + line);
        if (s.disk == "-") s.disk.clear();
        if (s.input == "-") s.input.clear();
        s.writable = mode == "rw";
        suite.push_back(s);
    }
    return suite;
}

// Inputs in the fm16 --replay format: "TICK key CODE 0|1", "TICK joy PORT BITS",
// "TICK mouse DX DY BUTTONS", "TICK link|line PORT 0|1", "TICK card PORT TYPE".
inline std::vector<fm::Input> parseEvents(const std::string &text) {
    std::vector<fm::Input> events;
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream row(line);
        fm::Input e{};
        std::string kind;
        if (!(row >> e.tick >> kind >> e.a >> e.b)) throw std::runtime_error("bad event: " + line);
        if (kind == "key") e.kind = fm::Input::Key;
        else if (kind == "joy") e.kind = fm::Input::Stick;
        else if (kind == "mouse" && (row >> e.c)) e.kind = fm::Input::Motion;
        else if (kind == "link") e.kind = fm::Input::Link;
        else if (kind == "line") e.kind = fm::Input::Line;
        else if (kind == "card") e.kind = fm::Input::CardPlug;
        else throw std::runtime_error("unsupported event: " + line);
        events.push_back(std::move(e));
    }
    return events;
}

// "fuzz:SEED": a reproducible player. After boot, every 0.2 emulated seconds
// it presses a key (letters, digits, Enter, Space, Esc, arrows, F1), moves a
// joystick, or moves and clicks the mouse, letting go 0.1 s later.
inline std::vector<fm::Input> fuzzEvents(std::uint64_t seed, fm::Tick until) {
    std::vector<fm::Input> events;
    std::uint64_t x = seed * 0x9e3779b97f4a7c15ull + 1;
    auto next = [&] {
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        return x;
    };
    const int keys[] = {13, 32, 27, 335, 336, 337, 338, 314, 'a', 'e', 'n', 's', 'w', 'd', '1', '2', 'y'};
    constexpr fm::Tick start = 48000000, step = 4800000, hold = 2400000;
    auto add = [&](fm::Input::Kind kind, fm::Tick t, int a, int b, int c) {
        fm::Input e{};
        e.kind = kind;
        e.tick = t;
        e.a = a;
        e.b = b;
        e.c = c;
        events.push_back(std::move(e));
    };
    for (fm::Tick t = start; t + step < until; t += step) {
        switch (next() % 4) {
        case 0:
        case 1: {
            int key = keys[next() % std::size(keys)];
            add(fm::Input::Key, t, key, 1, 0);
            add(fm::Input::Key, t + hold, key, 0, 0);
            break;
        }
        case 2: {
            int port = int(next() % 2), bits = int(next() % 256);
            add(fm::Input::Stick, t, port, bits, 0);
            add(fm::Input::Stick, t + hold, port, 0, 0);
            break;
        }
        default: {
            int dx = int(next() % 121) - 60, dy = int(next() % 81) - 40, buttons = int(next() % 4);
            add(fm::Input::Motion, t, dx, dy, buttons);
            add(fm::Input::Motion, t + hold, 0, 0, 0);
            break;
        }
        }
    }
    return events;
}

struct Checkpoint {
    fm::Tick tick, state, audio;
};

// Run one scenario. load(name) returns a file's bytes, empty if missing.
inline std::vector<Checkpoint> runScenario(const Scenario &s,
                                           const std::function<std::vector<fm::Byte>(const std::string &)> &load) {
    fm::Machine m;
    auto program = load(s.program);
    if (program.empty()) throw std::runtime_error("missing " + s.program);
    m.load(program);
    if (!s.disk.empty()) {
        auto image = load(s.disk);
        if (image.empty() || !m.mount(std::move(image), s.writable)) throw std::runtime_error("cannot mount " + s.disk);
    }
    std::vector<fm::Input> events;
    if (s.input.rfind("fuzz:", 0) == 0) {
        events = fuzzEvents(std::stoull(s.input.substr(5)), s.ticks);
    } else if (!s.input.empty()) {
        auto bytes = load(s.input);
        if (bytes.empty()) throw std::runtime_error("missing " + s.input);
        events = parseEvents(std::string(bytes.begin(), bytes.end()));
    }
    for (auto &e : events)
        if (e.tick < s.ticks) m.schedule(std::move(e));
    std::vector<Checkpoint> out;
    std::uint64_t audio = 0xcbf29ce484222325ull; // FNV-1a over every sample
    for (fm::Tick at = 0; at < s.ticks;) {
        auto n = std::min(s.every, s.ticks - at);
        m.run(n);
        at += n;
        for (auto sample : m.audio) audio = (audio ^ std::uint16_t(sample)) * 0x100000001b3ull;
        m.audio.clear();
        out.push_back({at, m.stateHash(), audio});
    }
    return out;
}

inline std::string selftestLine(const std::string &name, const Checkpoint &c) {
    char line[200];
    std::snprintf(line, sizeof line, "selftest %s %llu %016llx %016llx", name.c_str(), (unsigned long long)c.tick,
                  (unsigned long long)c.state, (unsigned long long)c.audio);
    return line;
}

} // namespace pi
