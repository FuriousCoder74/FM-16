#include "machine.hpp"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
using namespace fm;
static void replay(Machine &m, const std::string &name) {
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
// Only publish a separate copy, and only after the guest has finished its write.
static void saveCopy(const Machine &m, const std::string &name) {
    if (m.disk.busy && m.disk.writing)
        throw std::runtime_error("guest write still active, run for more ticks");
    auto *out = std::fopen(name.c_str(), "wbx");
    if (!out)
        throw std::runtime_error("cannot create new disk copy: " + name);
    auto &image = m.disk.image;
    auto written = std::fwrite(image.data(), 1, image.size(), out);
    if (std::fclose(out) || written != image.size()) {
        std::remove(name.c_str());
        throw std::runtime_error("failed writing disk copy");
    }
}

// Drain the same sample queue as the front end. Stay well below its two-second limit.
static void renderAudio(Machine &m, Tick ticks, const std::string &name) {
    constexpr Tick hz = 24000000, rate = 22050, frameBytes = 4;
    if (ticks > Tick(0xffffffff - 36) / frameBytes * hz / rate)
        throw std::runtime_error("capture exceeds WAV size limit");
    auto size = std::uint32_t(ticks * rate / hz * frameBytes);
    std::ofstream out;
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out.open(name, std::ios::binary);
    auto put = [&](std::uint32_t value, int bytes = 4) {
        for (int i = 0; i < bytes; ++i)
            out.put(char((value >> (8 * i)) & 255));
    };
    out << "RIFF";
    put(36 + size);
    out << "WAVEfmt ";
    put(16);
    put(1, 2);
    put(2, 2);
    put(rate);
    put(rate * frameBytes);
    put(frameBytes, 2);
    put(16, 2);
    out << "data";
    put(size);
    while (ticks) {
        auto chunk = std::min(ticks, hz / 2);
        m.run(chunk);
        ticks -= chunk;
        for (auto sample : m.audio)
            put(std::uint16_t(sample), 2);
        m.audio.clear();
    }
    out.close();
}

int main(int argc, char **argv) {
    const bool help = argc == 2 && std::string(argv[1]) == "--help";
    if (argc < 3 || argc % 2 == 0) {
        std::cerr << "fm16 rom.bin ticks [--disk image.f32] [--link1 image.f32] [--link2-rw working.f256] [--replay events.txt] [--record new.txt] [--require pram] [--trace "
                     "trace.txt] [--frame screen.ppm] [--save-copy new.f32] [--audio output.wav] [--output-filter 8000|off|6000|7000|9000]\n";
        return help ? 0 : 2;
    }
    try {
        Machine m;
        std::ofstream trace, screen, recording;
        std::map<std::string, std::string> options;
        for (int i = 3; i < argc; i += 2) {
            std::string key = argv[i];
            bool drive = key.starts_with("--link") && key.size()>=7 && key[6]>='1' && key[6]<='4'
                && (key.size()==7 || key.substr(7)=="-rw");
            if (!drive && key != "--disk" && key != "--save-copy" && key != "--trace" &&
                key != "--frame" && key != "--require" && key != "--record" && key != "--replay" && key != "--audio" && key != "--output-filter")
                throw std::runtime_error("unknown option " + key);
            if (!options.emplace(key, argv[i+1]).second)
                throw std::runtime_error("duplicate option " + key);
        }
        if (options.contains("--output-filter")) {
            const std::map<std::string,Word> modes{{"8000",0},{"off",1},{"6000",2},{"7000",3},{"9000",4}};
            m.reg(OUTPUT_MODE)=modes.at(options.at("--output-filter"));
        }
        const bool writable = options.contains("--save-copy");
        if (writable && !options.contains("--disk"))
            throw std::runtime_error("--save-copy requires --disk");
        namespace fs = std::filesystem;
        std::vector<fs::path> paths{argv[1]};
        for (auto key : {"--disk", "--replay"})
            if (options.contains(key))
                paths.emplace_back(options.at(key));
        for (const auto &[key,path] : options) {
            if (!key.starts_with("--link")) continue;
            int k=key[6]-'1';
            if (m.attached[k]) throw std::runtime_error("duplicate slot");
            for (const auto &other:paths)
                if (fs::equivalent(path,other)) throw std::runtime_error("duplicate image");
            paths.emplace_back(path);
            m.installCard(k,Machine::FuryDrive);
            m.drives[k].model=fs::file_size(path)==268435456 ? 2 : 1;
            if (!m.mountDrive(k,fs::path(path),key.ends_with("-rw")))
                throw std::runtime_error("cannot mount FuryDrive image");
        }
        for (auto key : {"--save-copy", "--record", "--trace", "--frame", "--audio"}) {
            if (!options.contains(key))
                continue;
            fs::path dest = options.at(key);
            if (fs::is_symlink(dest) || (fs::exists(dest) &&
                (!fs::is_regular_file(dest) || key == std::string("--save-copy") || key == std::string("--record"))))
                throw std::runtime_error("unsafe or existing output: " + dest.string());
            for (const auto &other : paths)
                if (fs::weakly_canonical(fs::absolute(dest)) == fs::weakly_canonical(fs::absolute(other)) ||
                    (fs::exists(dest) && fs::exists(other) && fs::equivalent(dest, other)))
                    throw std::runtime_error("output collision: " + dest.string());
            paths.push_back(dest);
        }
        std::string duration = argv[2];
        if (duration.empty() || duration.find_first_not_of("0123456789") != std::string::npos)
            throw std::runtime_error("expected decimal tick count");
        Tick ticks = std::stoull(duration);
        m.load(file(argv[1]));
        if (options.contains("--disk") && !m.mount(file(options.at("--disk")), writable))
            throw std::runtime_error("invalid image");
        if (options.contains("--record")) {
            recording.exceptions(std::ios::badbit | std::ios::failbit);
            recording.open(options.at("--record"));
            m.record=&recording;
            m.recordPCM=true; // Headless has no live input.
        }
        if (options.contains("--replay"))
            replay(m, options.at("--replay"));
        if (options.contains("--trace")) {
            trace.exceptions(std::ios::badbit | std::ios::failbit);
            trace.open(options.at("--trace"));
            m.trace = &trace;
        }
        if (options.contains("--frame")) {
            screen.exceptions(std::ios::badbit | std::ios::failbit);
            screen.open(options.at("--frame"), std::ios::binary);
        }
        if (options.contains("--audio"))
            renderAudio(m, ticks, options.at("--audio"));
        else
            m.run(ticks);
        if (options.contains("--require") && (options.at("--require")!="pram" || !m.fetchedProgram))
            throw std::runtime_error("expected Core 0 to fetch from PRAM");
        for (auto &drive : m.drives)
            if (!drive.flush()) throw std::runtime_error("FuryDrive flush failed");
        if (writable)
            saveCopy(m, options.at("--save-copy"));
        std::cout << "ticks " << m.ticks << " samples " << m.samples << "\n";
        for (auto &c : m.cpu) {
            std::cout << "retired " << std::dec << c.retired << " pc " << std::hex << c.pc
                      << " flags " << c.flags << " fault " << c.fault << " regs";
            for (auto r : c.r)
                std::cout << " " << r;
            std::cout << "\n";
        }
        if (screen.is_open()) {
            screen << "P6\n640 400\n255\n";
            for (Word p : m.video.frame) {
                screen.put(char((p >> 11) * 255 / 31));
                screen.put(char((p >> 5 & 63) * 255 / 63));
                screen.put(char((p & 31) * 255 / 31));
            }
            screen.close();
        }
        if (recording.is_open()) recording.close();
        if (trace.is_open())
            trace.close();
    } catch (const std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
