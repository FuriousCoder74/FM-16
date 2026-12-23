// Optional capture. Replay only input events, read the stock scanout and DAC queues.
#include "machine.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
using namespace fm;
int main(int argc, char **argv) {
    bool combat = argc == 2 && std::string(argv[1]) == "combat";
    Machine m;
    m.load(file("furyos.bin"));
    if (!m.mount(file("LOWVIS.f32"), true))
        return 1;
    std::ifstream events(combat ? "lowvis/combat.events" : "lowvis/campaign.events");
    std::ofstream audio("lowvis/movie.s16", std::ios::binary);
    std::string line;
    Tick delay = 0;
    while (std::getline(events, line)) {
        std::istringstream row(line);
        Input e{};
        std::string kind;
        if (!(row >> e.tick >> kind >> e.a >> e.b))
            return 2;
        if (e.tick > 550000000)
            break;
        if (kind == "mouse") {
            e.kind = Input::Motion;
            row >> e.c;
        } else if (kind == "key") {
            e.kind = Input::Key;
            // Leave the reader time on each paused archive panel.
            if (!combat && e.a == 13 && e.b)
                delay += 144000000;
        } else
            return 3;
        e.tick += delay;
        m.schedule(e);
    }
    if (!combat && delay != 288000000)
        return 4;
    m.run(combat ? 132000000 : 72000000);
    m.audio.clear();
    for (int i = 0; i < (combat ? 10 : 34) * 30; i++) {
        m.run(800000);
        if (m.cpu[0].fault || m.cpu[1].fault || m.reg(VIDEO_ERR) || m.reg(SOUND_ERR))
            return 5;
        std::cout.write(reinterpret_cast<const char *>(m.video.frame.data()), 640 * 400 * 2);
        for (short w : m.audio)
            audio.write(reinterpret_cast<const char *>(&w), 2);
        m.audio.clear();
    }
}
