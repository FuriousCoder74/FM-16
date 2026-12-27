#include "machine.hpp"
#include <fstream>
#include <sstream>

namespace fm {
void replay(Machine &m, const std::string &name) {
    std::ifstream stream(name);
    if (!stream)
        throw std::runtime_error(name);
    std::string line;
    while (std::getline(stream, line)) {
        if (line.empty() || line[0] == '#')
            continue;
        std::istringstream row(line);
        Input e{};
        std::string kind;
        if (!(row >> e.tick >> kind >> e.a >> e.b))
            throw std::runtime_error(line);
        if (kind == "key" && e.a > 0 && e.a < 512)
            e.kind = Input::Key;
        else if (kind == "mouse" && (row >> e.c) && e.a >= -32768 && e.a <= 32767 &&
                 e.b >= -32768 && e.b <= 32767)
            e.kind = Input::Motion;
        else if (kind == "joy" && e.a >= 0 && e.a <= 1)
            e.kind = Input::Stick;
        else if (kind=="clock" && !e.tick && unsigned(e.a)<=65535 && unsigned(e.b)<=65535)
            e.kind=Input::Clock;
        else if (kind=="pcm" && unsigned(e.a)<4 && unsigned(e.b)<256)
            e.kind=Input::PCM;
        else if (kind=="card" && unsigned(e.a)<4 && e.b>=3 && e.b<=8)
            e.kind=Input::CardPlug;
        else if (kind=="line" && unsigned(e.a)<4 && unsigned(e.b)<2)
            e.kind=Input::Line;
        else if (kind=="pixels" && unsigned(e.a)<4 && (e.b==0 || e.b==32000 || e.b==1024000)) {
            e.kind=Input::Pixels;
            std::string hex;
            row>>hex;
            if (hex.size()!=2u*e.b) throw std::runtime_error("invalid pixel event");
            for (size_t i=0;i<hex.size();i+=2) {
                auto digit=[](char x) {
                    if (x>='0' && x<='9') return x-'0';
                    if (x>='a' && x<='f') return x-'a'+10;
                    throw std::runtime_error("invalid pixel data");
                };
                e.pixels.push_back((digit(hex[i])<<4)|digit(hex[i+1]));
            }
        }
        else if (kind=="sampler" && unsigned(e.a)<4 && e.b==1)
            e.kind=Input::SamplerPlug;
        else if (kind == "link" && e.a >= 0 && e.a < 4)
            e.kind = Input::Link;
        else
            throw std::runtime_error(line);
        m.schedule(std::move(e));
    }
}
} // namespace fm
