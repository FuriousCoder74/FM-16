// Desktop runner for the FM-16 determinism suite (pi/tests/determinism.suite).
// Prints the same "selftest NAME TICK STATE AUDIO" lines as FM-16 OS's
// "selftest" setting. pi/tools/determinism.py builds it against different
// cores and compilers and compares the output.
//
//   selftest SUITE [--search DIR]... [--tier quick|full] [--only NAME]...
#include "selftest.hpp"
#include <filesystem>
#include <iostream>
#include <set>

int main(int argc, char **argv) {
    if (argc < 2) {
        std::cerr << "usage: selftest SUITE [--search DIR]... [--tier quick|full] [--only NAME]...\n";
        return 2;
    }
    std::vector<std::filesystem::path> search;
    std::set<std::string> only;
    std::string tier = "full";
    for (int i = 2; i + 1 < argc; i += 2) {
        std::string flag = argv[i];
        if (flag == "--search") search.emplace_back(argv[i + 1]);
        else if (flag == "--tier") tier = argv[i + 1];
        else if (flag == "--only") only.insert(argv[i + 1]);
        else {
            std::cerr << "unknown option " << flag << '\n';
            return 2;
        }
    }
    auto load = [&](const std::string &name) -> std::vector<fm::Byte> {
        for (auto &dir : search)
            if (std::filesystem::is_regular_file(dir / name)) return fm::file((dir / name).string());
        return {};
    };
    try {
        auto bytes = fm::file(argv[1]);
        auto suite = pi::parseSuite(std::string(bytes.begin(), bytes.end()));
        int ran = 0;
        for (auto &s : suite) {
            if (!only.empty() ? !only.count(s.name) : tier == "quick" && s.tier != "quick") continue;
            for (auto &c : pi::runScenario(s, load)) std::cout << pi::selftestLine(s.name, c) << '\n';
            std::cout.flush();
            ++ran;
        }
        if (!ran) {
            std::cerr << "no scenarios selected\n";
            return 2;
        }
    } catch (const std::exception &e) {
        std::cerr << "selftest: " << e.what() << '\n';
        return 1;
    }
}
