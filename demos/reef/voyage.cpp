// Native acceptance pilot. Only schedules input; samples the stock Machine to
// decide what a player would do next. Run from build/ after building the disk.
#include "machine.hpp"
#include <fstream>
#include <iostream>
#include <map>
#include <regex>
#include <cassert>
using namespace fm;
Machine m;
std::map<std::string, int> addr;
int v(std::string k, int i = 0) { return int16_t(read(&m.mem[RAM + addr.at(k) + 2 * i])); }
int g(int i) { return v("g", i); }
void capture(std::string s) {
    std::ofstream f("reef/" + s + ".ppm", std::ios::binary);
    f << "P6\n640 400\n255\n";
    for (auto p : m.video.frame) {
        f.put((p >> 11) * 255 / 31);
        f.put((p >> 5 & 63) * 255 / 63);
        f.put((p & 31) * 255 / 31);
    }
}
std::map<int, int> held;
void key(int k, int b) {
    if (held[k] != b) {
        m.schedule({Input::Key, m.ticks, k, b});
        held[k] = b;
    }
}
void mouse(int x, int y, int b) {
    x = std::clamp(x, 0, 639);
    y = std::clamp(y, 0, 399);
    if (x != m.reg(MX) || y != m.reg(MY) || b != m.reg(BUTTONS))
        m.schedule({Input::Motion, m.ticks, x - m.reg(MX), y - m.reg(MY), b});
}
void stats() {
    std::cout << m.ticks << " state " << v("mode") << " level " << g(6) << " at " << g(24) << ","
              << g(25) << " hull " << g(8) << " fish " << g(15) << " timer " << g(30) << " hp "
              << g(31) << " ai " << g(34) << " gen " << v("generation") << " err "
              << m.reg(VIDEO_ERR) << " " << m.reg(SOUND_ERR) << " worker " << v("steps")
              << std::endl;
}
int main(int argc, char **argv) {
    bool loss = argc == 2 && std::string(argv[1]) == "--sink";
    bool detour = argc == 2 && std::string(argv[1]) == "--detour";
    bool routed = false;
    int submerged = 0, lastX = 730, lastY = 240;
    bool sunk = false, back = false;
    std::ifstream a("reef/addresses.json");
    std::string line;
    std::regex re("\"@(\\w+)\": (\\d+)");
    while (getline(a, line)) {
        std::smatch sm;
        if (regex_search(line, sm, re))
            addr[sm[1]] = stoi(sm[2]);
    }
    std::ofstream events(detour ? "reef/detour.events"
                         : loss ? "reef/sink.events"
                                : "reef/voyage.events");
    m.record = &events;
    m.load(file("furyos.bin"));
    m.mount(file(detour ? "reef/detour.f32" : "Reef.f32"), true);
    m.run(97600000);
    capture("title");
    stats();
    int last = -1, cycle = 0, pressed = 0, oldAI = 0, mode = 0;
    const std::vector<int> chapters{1, 2, 6, 3, 7, 8, 4, 9, 5};
    std::vector<int> visited, times;
    int prev = 0, old = 0;
    for (int j = 0; j < 85000; j++) {
        m.run(400000);
        mode = v("mode");
        if (m.dma[0].error || m.dma[1].error || m.dma[2].error || m.dma[3].error ||
            m.cpu[0].fault || m.cpu[1].fault || m.reg(VIDEO_ERR) || m.reg(SOUND_ERR) ||
            v("vfail")) {
            stats();
            capture("fault");
            return 2;
        }
        if (mode != last) {
            stats();
            last = mode;
            cycle = 0;
            events.flush();
        }
        cycle++;
        if (cycle == 18)
            capture("L" + std::to_string(g(6)) + "-" + std::to_string(mode));
        if (j % 900 == 0)
            stats();
        if (pressed) {
            key(pressed, 0);
            pressed = 0;
        }
        auto tap = [&](int k) {
            key(k, 1);
            pressed = k;
        };
        if (mode == 0 && cycle == 3)
            tap(back || detour ? '2' : '1');
        if (mode == 5 && cycle == 55) {
            visited.push_back(g(6));
            if (back) {
                stats();
                capture("continued");
                return g(8) != 5 || g(15) != 0 || v("generation") != 1;
            }
            tap(13);
        }
        if (mode == 14 && cycle == 70) {
            sunk = true;
            capture("sinking");
        }
        if (mode == 0 && sunk)
            back = true;
        if (detour && mode == 6) {
            if (g(34) == 5) {
                if (submerged == 48)
                    capture("dive");
                ++submerged;
                if (g(8) != 4 || !routed || submerged > 180)
                    return 6;
            } else if (submerged) {
                stats();
                std::cout << "Dive duration " << submerged << " frames, resurfaced at " << g(32)
                          << "," << g(33) << std::endl;
                return g(34) != 1 || submerged < 100 ||
                       abs(g(32) - lastX) + abs(g(33) - lastY) < 275;
            } else {
                // Reject jumps or a path through the collision ellipse.
                int u = (g(32) - 944) * 64 / 107, w = (g(33) - 240) * 64 / 61;
                if (abs(g(32) - lastX) + abs(g(33) - lastY) > 10 || cycle > 700 ||
                    u * u + w * w < 4096)
                    return 7;
                lastX = g(32);
                lastY = g(33);
                if (!routed && v("routing") && abs(lastY - 240) > 70) {
                    routed = true;
                    stats();
                    capture("detour");
                }
            }
            continue;
        }
        if (mode == 6) {
            if (old && v("frame") != prev)
                times.push_back((j - old) * 400000);
            if (v("frame") != prev) {
                old = j;
                prev = v("frame");
            }
            if (!g(31) && !g(34)) {
                key(68, g(24) < 440);
                if (v("spot") >= 0 && cycle % 8 == 0)
                    tap(32);
            } else if (!loss && g(34) && g(31) > 0) {
                if (oldAI != g(34)) {
                    oldAI = g(34);
                    if (oldAI == 2)
                        capture("boss" + std::to_string(g(6)));
                }
                int x = g(32), y = g(33);
                mouse(x - v("camx"), y - v("camy"), 1);
                // The hammerhead gives only 43 ticks of warning. Start the
                // sidestep as soon as it locks, across the charging line.
                bool evade = g(34) == 2 && g(35) >= (g(6) == 2 ? 0 : g(6) >= 4 ? 8 : 33);
                bool horizontal = evade && ((g(6) == 9 && (g(38) & 1)) ||
                    ((g(6) == 2 || g(6) == 6 || g(6) == 7 || g(6) == 8) &&
                     abs(x - g(36)) < abs(y - g(37))));
                key(68, horizontal && g(36) < 480);
                key(65, horizontal && g(36) >= 480);
                evade = evade && !horizontal;
                key(83, evade && g(37) < 380);
                key(87, evade && g(37) >= 380);
            } else {
                mouse(160, 120, 0);
                key(68, 0);
                key(65, 0);
                key(83, 0);
                key(87, 0);
            }
        } else
            old = 0;
        if (mode == 7 && (v("angle") & 31) == v("targetArc"))
            tap(32);
        if (mode == 8) {
            if (cycle == 12)
                tap(82);
            if (cycle == 16)
                mouse(108, 108, 1);
        }
        if (mode == 12 && cycle == 20)
            tap(13);
        if (mode == 13 && cycle == 20)
            tap(13);
        if (mode == 2 && cycle == 20)
            tap(13);
        if (mode == 0 && j > 1000 && !loss) {
            stats();
            break;
        }
        if ((!loss && mode == 14 && cycle > 30) || mode == 16 || (cycle > 300 && mode != 6) ||
            (mode == 6 && cycle > 9000)) {
            capture("stuck");
            stats();
            return 3;
        }
    }
    if (loss || mode != 0 || visited != chapters || v("generation") != 9)
        return 5;
    std::cout << "Retired " << m.cpu[0].retired << " / " << m.cpu[1].retired << std::endl;
    std::cout << "Over one display frame "
              << std::count_if(times.begin(), times.end(), [](int t) { return t > 400000; })
              << std::endl;
    std::sort(times.begin(), times.end());
    if (!times.empty())
        std::cout << "frames " << times.size() << " p50 " << times[times.size() / 2] << " p95 "
                  << times[times.size() * 95 / 100] << " worst " << times.back() << std::endl;
    std::ofstream("reef/played.f32", std::ios::binary)
        .write((char *)m.disk.image.data(), m.disk.image.size());
    return mode || g(6) != 5;
}
