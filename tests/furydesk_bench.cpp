// Measure guest time through the final flip and return to input wait.
// Sampled counters can overlap when the CPU prepares work during a blit.
#include "setup.hpp"
#include <iomanip>
#include <iostream>
#include <stdexcept>

using namespace fm;

struct Sample {
    Tick ticks{}, rom{}, prism{}, flips{};
};

static Sample measure(Machine &m, std::string keys = {}, Word special = 0) {
    auto press = [&](Word key) {
        m.key(key, true);
        m.key(key, false);
    };
    for (unsigned char c : keys)
        press(c);
    if (special)
        press(special);

    constexpr Tick step = 1000;
    Sample sample;
    auto &cpu = m.cpu[0];
    auto front = m.video.front;
    while (sample.ticks < 140000000) {
        m.run(step);
        sample.ticks += step;
        if (cpu.fault || m.cpu[1].fault || m.reg(VIDEO_ERR))
            throw std::runtime_error("CPU or video fault");
        if (cpu.pc >= ROM)
            sample.rom += step;
        if (m.reg(GPU) == 1)
            sample.prism += step;
        if (front != m.video.front) {
            front = m.video.front;
            ++sample.flips;
        }
        if (sample.flips && cpu.pc < 0x40000 && cpu.blocked && cpu.ext == 1152 && m.keys.empty() &&
            !m.reg(FLIP)) {
            if (m.reg(GPU) != 2)
                throw std::runtime_error("expected a completed redraw");
            return sample;
        }
    }
    throw std::runtime_error("desktop timeout");
}

int main(int argc, char **argv) {
    if (argc != 2) {
        std::cerr << "Expected the benchmark HD path\n";
        return 1;
    }
    Machine m;
    m.load(file("furyos.bin"));
    m.installCard(1, Machine::FuryDrive);
    m.drives[1].model = 2;
    if (!m.mountDrive(1, argv[1], false))
        return 1;
    BootOrder::parse("link2").apply(m);
    measure(m);
    measure(m, {}, 27);
    measure(m, "T");
    measure(m, "CD ART\r");
    std::cout << "terminals,action,total_ms,rom_ms,prism_ms,flips\n"
              << std::fixed << std::setprecision(2);
    auto report = [](int n, const char *name, Sample s) {
        std::cout << n << ',' << name << ',' << s.ticks / 24000.0 << ',' << s.rom / 24000.0 << ','
                  << s.prism / 24000.0 << ',' << s.flips << '\n';
    };
    for (int n = 1; n <= 4; ++n) {
        if (n > 1)
            report(n, "open", measure(m, {}, 315));
        // Fill both pages and the terminal viewport before measuring.
        measure(m, "DIR\r");
        measure(m, "DIR\r");
        measure(m, "DIR\r");
        auto dir = measure(m, "DIR\r");
        report(n, "DIR", dir);
        auto win = read(&m.mem[RAM + 48]);
        auto row = (read(&m.mem[RAM + win + 14]) + 127) % 128;
        auto last = &m.mem[RAM + 65536 + read(&m.mem[RAM + win + 10]) + row * 80];
        if (std::string(reinterpret_cast<const char *>(last), 9) != "3 entries")
            throw std::runtime_error("unexpected ART listing");
        report(n, "first key", measure(m, "H"));
        report(n, "next key", measure(m, "E"));
        measure(m, "L");
        measure(m, "P");
        report(n, "HELP", measure(m, {}, 13));
    }
    report(4, "focus", measure(m, {}, 9));
    // Mouse input is sampled on the next refresh. Hold through the first
    // flip, then allow the desktop to observe release before dismissing.
    m.mouse(260 - m.reg(MX), 8 - m.reg(MY), 1);
    report(4, "Window menu", measure(m));
    m.mouse(0, 0, 0);
    m.run(800000);
    report(4, "dismiss", measure(m, {}, 27));
    auto win = read(&m.mem[RAM + 48]);
    m.mouse(read(&m.mem[RAM + win]) + 64 - m.reg(MX), read(&m.mem[RAM + win + 2]) + 8 - m.reg(MY),
            1);
    m.run(800000);
    m.mouse(10, 0, 1);
    report(4, "first outline", measure(m));
    m.mouse(10, 0, 1);
    report(4, "next outline", measure(m));
    m.mouse(0, 0, 0);
    report(4, "drop", measure(m));
    std::cerr << "Core 1 instructions: " << m.cpu[1].retired << "\n";
}
