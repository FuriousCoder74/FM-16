// Determinism check shared by FM-16 OS and the desktop reference tool
// (pi/tools/selftest.cpp): run a disk headless and hash the whole machine.
#pragma once
#include "machine.hpp"
#include <cstdio>
#include <string>
#include <vector>

namespace pi {

constexpr fm::Tick selftestTicks = 72000000; // three emulated seconds

inline fm::Tick selftestHash(const std::vector<fm::Byte> &rom, std::vector<fm::Byte> image) {
    fm::Machine m;
    m.load(rom);
    if (!image.empty()) m.mount(std::move(image), false);
    m.run(selftestTicks);
    return m.stateHash();
}

inline std::string selftestLine(const std::string &name, fm::Tick hash) {
    char line[160];
    std::snprintf(line, sizeof line, "selftest %s %016llx", name.c_str(), (unsigned long long)hash);
    return line;
}

} // namespace pi
