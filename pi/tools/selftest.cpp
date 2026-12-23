// Desktop reference for FM-16 OS's "selftest = yes": prints the same lines for
// the same ROM and disks, so a Pi's FM16/Logs/fm16.log can be compared with them.
//   c++ -O2 -std=c++20 -Ibuild -Icore -Ipi/src pi/tools/selftest.cpp build/libmachine.a -o build-pi/selftest
//   build-pi/selftest build/furyos.bin build/Orbit.f32 ...
#include "selftest.hpp"
#include <iostream>

int main(int argc, char **argv) {
    if (argc < 2) {
        std::cerr << "usage: selftest furyos.bin [disk.f32...]\n";
        return 2;
    }
    auto rom = fm::file(argv[1]);
    std::cout << pi::selftestLine("(none)", pi::selftestHash(rom, {})) << '\n';
    for (int i = 2; i < argc; ++i) {
        std::string path = argv[i];
        std::cout << pi::selftestLine(path.substr(path.find_last_of('/') + 1),
                                      pi::selftestHash(rom, fm::file(path)))
                  << '\n';
    }
}
