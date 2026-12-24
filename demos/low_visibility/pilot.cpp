// Native acceptance pilot. Only schedules input; samples the stock Machine to
// decide what a player would do next. Run from build/ after building the disk.
#include "machine.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <map>
#include <regex>
using namespace fm;
Machine m;
std::map<std::string, int> addr;
int v(std::string k, int i = 0) { return int16_t(read(&m.mem[RAM + addr.at(k) + 2 * i])); }

void capture(std::string s) {
    std::ofstream f("lowvis/" + s + ".ppm", std::ios::binary);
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
#include <cmath>
void stats() {
    for (auto s : {"mode", "frames", "fail", "level", "step", "x", "z", "yaw", "hull", "ammo",
                   "clock30", "radio", "signal", "generation", "n"})
        std::cout << s << "=" << v(s) << " ";
    std::cout << "gpu " << m.reg(GPU) << " vid " << m.reg(VIDEO_ERR) << " snd " << m.reg(SOUND_ERR)
              << " pc " << m.cpu[0].pc << " " << m.cpu[1].pc << " faults " << m.cpu[0].fault << " "
              << m.cpu[1].fault << std::endl;
}
int active[8], flips[8], gap, worst;
std::ofstream sound;
void run(int n) {
    for (int i = 0; i < n; i++) {
        int before = m.reg(FRONT_H), l = v("level");
        m.run(400000);
        if (v("mode") == 2 && l == v("level") && l >= 0 && l < 8) {
            active[l]++;
            gap++;
            if (m.reg(FRONT_H) != before) {
                flips[l]++;
                worst = std::max(worst, gap);
                gap = 0;
            }
        } else
            gap = 0;
        if (sound.is_open() && m.ticks < 1000000000) {
            for (short w : m.audio)
                sound.write(reinterpret_cast<char *>(&w), 2);
            m.audio.clear();
        }
        if (m.reg(VIDEO_ERR) || m.reg(SOUND_ERR) || m.cpu[0].fault || m.cpu[1].fault || v("fail") ||
            m.dma[0].error || m.dma[1].error || m.dma[2].error || m.dma[3].error) {
            stats();
            exit(2);
        }
    }
}
void tap(int k) {
    key(k, 1);
    run(6);
    key(k, 0);
    run(5);
}
void go(int a, int b, int radius) {
    for (int i = 0; i < 460; i++) {
        int dx = a - v("x"), dz = b - v("z");
        if (v("mode") != 2 || std::hypot(dx, dz) < radius) {
            key('W', 0);
            key('A', 0);
            key('D', 0);
            if (v("mode") == 2) {
                key(32, 1);
                run(5);
                key(32, 0);
            }
            run(3);
            return;
        }
        int d = int16_t(int(atan2(dx, dz) * 32768 / M_PI) - v("yaw"));
        key('W', abs(d) < 3500);
        key('A', d < -650);
        key('D', d > 650);
        run(2);
    }
    stats();
    capture("stuck");
    exit(3);
}
int cell(int a, int b) { return m.mem[RAM + addr.at("data") + 512 + a + 24 * b]; }
bool clear(int a, int b) {
    int x = v("x"), z = v("z");
    for (int j = 0; j <= 200; j++) {
        int k = cell((x + (a - x) * j / 200) / 16, (z + (b - z) * j / 200) / 16);
        if (k && k != 18 && k != 12 && !(k == 17 && v("poweroff")))
            return false;
    }
    return true;
}
void navigate(int a, int b, int radius) {
    for (int cycle = 0; cycle < 35 && v("mode") == 2; cycle++) {
        int src = v("x") / 16 + 24 * (v("z") / 16), dst = a / 16 + 24 * (b / 16);
        std::vector<int> q{src};
        int prev[576] = {};
        prev[src] = -1;
        for (size_t j = 0; j < q.size() && !prev[dst]; j++) {
            for (int step : {24, -1, 1, -24}) {
                int u = q[j] + step, i = u % 24, k = u / 24;
                if (i < 1 || i > 22 || k < 1 || k > 22 || prev[u])
                    continue;
                int c = cell(i, k);
                if (u != dst && c && c != 18 && !(c == 17 && v("poweroff")))
                    continue;
                q.push_back(u);
                prev[u] = q[j];
            }
        }
        assert(prev[dst]);
        int u = prev[dst];
        if (src == dst || u == src) {
            go(a, b, radius);
            return;
        }
        while (u != src && !clear(u % 24 * 16 + 8, u / 24 * 16 + 8))
            u = prev[u];
        int x = u % 24 * 16 + 8, z = u / 24 * 16 + 8;
        if (u == prev[dst] && std::hypot(a - v("x"), b - v("z")) < 40) {
            go(a, b, radius);
            return;
        }
        go(x, z, 4);
    }
    if (v("mode") == 2) {
        stats();
        exit(5);
    }
}
void play(int branch) {
    for (int loop = 0; loop < 60; loop++) {
        stats();
        int l = v("level"), st = v("step");
        std::string name = "S" + std::to_string(l + 1) + "-" + std::to_string(st);
        if (v("mode") == 10) {
            capture("ending" + std::to_string(branch));
            return;
        }
        if (v("mode") == 1) {
            run(110);
            if (v("hull") < 90) {
                tap('E');
                tap('1');
                run(165);
                tap('4');
            }
            capture(name);
        }
        assert(v("mode") == 2);
        if (!v("locked")) {
            navigate(200, 344, 9);
            run(18);
            continue;
        }
        int a = v("tx"), b = v("tz");
        if (l == 7 && st == 1)
            a = branch == 1 ? 104 : 296;
        navigate(a, b, 19);
        if (v("mode") != 2) {
            stats();
            exit(4);
        }
        int action = v("action");
        capture(name + "site");
        if (action == 16) {
            for (int j = 0; j < 70; j++) {
                int d = int16_t(int(atan2(a - v("x"), b - v("z")) * 32768 / M_PI) - v("yaw"));
                key('A', d < -900);
                key('D', d > 900);
                run(2);
                if (abs(d) <= 900)
                    break;
            }
            mouse(320, 152, 1);
            run(12);
            mouse(320, 152, 0);
            run(15);
        } else {
            tap('E');
            run(10);
            if (v("mode") == 3) {
                capture(name + "log");
                tap(13);
            }
            if (v("mode") == 12) {
                capture("choice" + std::to_string(branch));
                tap('Y');
            }
        }
        if (st == v("step")) {
            stats();
            capture("failed");
            exit(6);
        }
    }
    assert(false);
}
void reboot(std::vector<Byte> image, bool writable) {
    m = Machine{};
    held.clear();
    m.load(file("furyos.bin"));
    assert(m.mount(std::move(image), writable));
    m.run(100000000);
    assert(v("frames") > 10 && v("mode") == 0);
}
void services() {
    tap('1');
    run(110);
    assert(v("mode") == 2 && v("hull") == 100 && v("generation") == 1);
    mouse(220, 350, 1);
    run(12);
    mouse(220, 350, 0);
    run(4);
    assert(v("ammo") == 24 && v("ax") == 160);
    tap('M');
    int stamp = v("clock30");
    run(30);
    assert(v("mode") == 6 && v("clock30") == stamp);
    capture("map");
    tap('M');
    go(152, 152, 20);
    int call = v("calltime");
    while (v("clock30") < call + 10)
        run(2);
    assert(v("signal") > 180 && v("playing") == 1);
    if (v("lba", 4))
        assert(m.voices[2].stage && m.reg(V2_RATE) == 2048);
    if (v("lba", 4))
        assert(m.reg(V2_DRIVE) == 24 && m.reg(V2_CRUSH) == 0x0104);
    capture("radio");
    tap('E');
    tap(13);
    navigate(236, 157, 7);
    for (int j = 0; j < 300 && v("hull") == 100; j++)
        run(2);
    assert(v("hull") < 100);
    go(200, 40, 12);
    tap('E');
    tap('2');
    run(40);
    stats();
    int damaged = v("hull");
    assert(v("mode") == 4 && damaged < 100 && v("generation") == 2);
    tap('1');
    run(66);
    capture("repair");
    assert(v("hull") > damaged && v("hull") < 100);
    run(100);
    assert(v("hull") == 100);
    tap('2');
    run(40);
    assert(v("generation") == 3);
    auto image = m.disk.image;
    reboot(image, false);
    assert(v("generation") == 3);
    tap('2');
    run(110);
    assert(v("hull") == 100 && v("step") == 1);
    tap('E');
    tap('2');
    run(18);
    assert(v("notice") < 0 && !m.disk.dirty);
    // Simulate torn newest journal record on an in-memory copy only.
    int offset = 0;
    for (int p = 68 * 512; p < 72 * 512; p += 32)
        if (std::string((char *)&image[p], 9) == "SAVE1.DAT")
            offset = (68 + (read(&image[p + 14]) - 2) * 4) * 512;
    assert(offset > 0);
    image[offset + 4] ^= 1;
    reboot(image, true);
    assert(v("generation") == 2);
    tap('2');
    run(110);
    stats();
    assert(v("hull") == damaged && v("step") == 1 && v("logs") == 1);
    navigate(236, 157, 7);
    for (int i = 0; i < 180 && v("mode") == 2; i++)
        run(15);
    stats();
    assert(v("mode") == 9);
    capture("death");
    tap(13);
    run(110);
    assert(v("mode") == 2 && v("hull") == damaged && v("x") == 200 && v("z") == 40);
    std::cout << "Service, journal recovery, read-only and retry OK" << std::endl;
}
int main(int argc, char **argv) {
    std::ifstream a("lowvis/addresses.json");
    std::string line;
    std::regex re("\"@(\\w+)\": (\\d+)");
    while (getline(a, line)) {
        std::smatch sm;
        if (regex_search(line, sm, re))
            addr[sm[1]] = stoi(sm[2]);
    }
    m.load(file("furyos.bin"));
    m.mount(file("LOWVIS.f32"), true);
    m.run(100000000);
    m.audio.clear();
    stats();
    if (argc > 1 && std::string(argv[1]) == "combat") {
        std::ofstream events("lowvis/combat.events");
        m.record = &events;
        tap('3');
        capture("controls");
        tap(13);
        tap('1');
        run(105);
        navigate(236, 157, 7);
        for (int j = 0; j < 400 && v("hp"); j++) {
            int dx = v("ex") - v("x"), dz = v("ez") - v("z");
            int d = int16_t(int(atan2(dx, dz) * 32768 / M_PI) - v("yaw"));
            key('A', d < -950);
            key('D', d > 950);
            if (abs(d) <= 950 && v("reload") == 0)
                capture("patrol");
            key('F', abs(d) <= 950);
            run(2);
        }
        stats();
        assert(!v("hp") && v("ammo") <= 22 && v("hull") > 0);
        key('F', 0);
        key('A', 0);
        key('D', 0);
        run(4);
        assert(v("blast") > 0 && m.reg(V3_WAVES) == 4 && m.reg(V3_DECAY) == 10290);
        for (int phase = 0; phase < 5; phase++) {
            assert((20 - v("blast")) / 4 == phase);
            capture("blast" + std::to_string(phase));
            run(8);
        }
        assert(!v("blast") && !v("boom"));
        std::cout << "Patrol destroyed, five explosion phases and Clover noise verified"
                  << std::endl;
        return 0;
    }
    if (argc > 1) {
        services();
        return 0;
    }
    std::ofstream events("lowvis/campaign.events");
    m.record = &events;
    sound.open("lowvis/gameplay.raw", std::ios::binary);
    capture("title");
    tap('1');
    run(40);
    capture("ignition");
    run(65);
    stats();
    capture("start");
    assert(v("radio") == 1 && v("locked") == 1 && cell(12, 21) == 5);
    assert(m.reg(V2_RATE) == 2048 && m.cpu[1].stage != Stopped);
    mouse(410, 110, 1);
    run(7);
    mouse(410, 110, 0);
    run(6);
    assert(v("ammo") == 23 && v("ax") == 205 && v("ay") == 55);
    tap('E');
    tap('2');
    run(25);
    stats();
    capture("save");
    assert(v("generation") == 2);
    tap('1');
    run(160);
    assert(v("mode") == 4 && v("hull") == 100);
    tap('4');
    go(152, 152, 21);
    stats();
    capture("bunker");
    tap('E');
    stats();
    capture("log");
    tap(13);
    go(264, 264, 21);
    stats();
    tap('E');
    tap(13);
    assert(v("step") == 2 && !v("locked") && cell(12, 21) == 0);
    go(200, 344, 9);
    run(10);
    stats();
    play(1);
    assert(v("route") == 1 && v("logs") == 15);
    tap(13);
    run(30);
    tap('2');
    run(20);
    assert(v("level") == 7 && v("step") == 1);
    play(2);
    assert(v("route") == 2 && v("endings") == 3);
    stats();
    int total = 0, ticks = 0;
    for (int i = 0; i < 8; i++) {
        std::cout << "S" << i + 1 << " " << flips[i] << " / " << active[i] << " "
                  << 60. * flips[i] / active[i] << " FPS\n";
        total += flips[i];
        ticks += active[i];
    }
    std::cout << "Total " << total << " / " << ticks << " " << 60. * total / ticks
              << " FPS. Max refresh gap " << worst << std::endl;
}
