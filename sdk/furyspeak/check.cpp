#include "machine.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace fm;
Machine m;
int main() {
    m.load(file("furyos.bin"));
    assert(m.mount(file("FurySpeak.f32"), false));
    m.run(78000000);
    int index = 0;
    for (std::string phrase : {"QZ 42", "-73%", "@hEloU"}) {
        for (int c : phrase + "\r") {
            m.schedule({Input::Key, m.ticks, c, 1});
            m.schedule({Input::Key, m.ticks + 1000, c, 0});
            m.run(1200000);
        }
        m.run(6000000);
        unsigned n = m.reg(V3_END);
        std::cout << phrase << " " << n << " samples" << std::endl;
        assert(!m.cpu[0].fault && !m.cpu[1].fault && !m.reg(SOUND_ERR) && !m.reg(VIDEO_ERR));
        assert(n && n <= 31000 && m.reg(V3_RATE) == 1486 && m.voices[3].stage);
        std::ofstream output("furyspeak/test" + std::to_string(index++) + ".pcm", std::ios::binary);
        output.write(reinterpret_cast<char *>(&m.mem[0x300000]), n);
        m.run(64000000);
        assert(!m.voices[3].stage && m.voices[3].position >= n);
    }
}
