// Stock FM-16 acceptance pilot. Only input events cross into the machine.
#include "machine.hpp"
#include <algorithm>
#include <cassert>
#include <fstream>
#include <iostream>
#include <map>
#include <regex>
using namespace fm;
Machine m;
std::string scenario;
std::map<std::string, int> addr;
int v(std::string s, int i = 0) {
    return int16_t(read(&m.mem[RAM + addr.at(s) + 2 * i]));
}
void capture(std::string s) {
    if (scenario != "clear" && s != "loss" && s != "timeout" && s.find("sector") != 0)
        return;
    std::ofstream f("hostile/" + s + ".ppm", std::ios::binary);
    f << "P6\n640 400\n255\n";
    for (auto p : m.video.frame) {
        f.put((p >> 11) * 255 / 31);
        f.put((p >> 5 & 63) * 255 / 63);
        f.put((p & 31) * 255 / 31);
    }
}
void stats() {
    std::cout << m.ticks / 400000 << " ";
    for (auto s : {"frames", "mode", "level", "room", "tile", "phase", "x", "y", "ground", "hp",
                   "kills", "spoken", "seconds"})
        std::cout << s << "=" << v(s) << " ";
    std::cout << "gpu " << m.reg(GPU) << " video " << m.reg(VIDEO_ERR) << " audio "
              << m.reg(SOUND_ERR) << std::endl;
}
std::array<Machine::BusProfile, 10> buses{};
unsigned driver;
int dma0, dma3, drawSlots, dram0 = 65535, dram1 = 65535, sp0 = 65535, sp1 = 65535;
int count, flips, peak, sprites, scan, lag, asked, pcm, highwater;
std::vector<int> slots[2];
std::ofstream audio;
void run(int frames) {
    for (int i = 0; i < frames; i++) {
        int page = m.reg(FRONT_H), active[2] = {}, copy = 0, voice = 0, draw = 0;
        for (int l = 0; l < 400; l++) {
            m.run(1);
            copy += m.dma[0].busy();
            voice += m.dma[3].busy();
            draw += m.reg(GPU) == 1;
            if (m.cpu[0].pc < ROM) {
                if (m.cpu[0].pc < driver)
                    dram0 = std::min(dram0, int(m.cpu[0].r[6]));
                if (m.cpu[1].pc < driver)
                    dram1 = std::min(dram1, int(m.cpu[1].r[6]));
                sp0 = std::min(sp0, int(m.cpu[0].r[14]));
                sp1 = std::min(sp1, int(m.cpu[1].r[14]));
            }
            if (m.dma[3].busy() && m.voices[3].stage) {
                auto playing = m.voices[3].position / 32768;
                auto uploading = m.reg(D3_DST) / 32768;
                assert(playing != uploading);
            }
            scan = std::max(scan, int(m.video.budget) + 1);
            for (int k = 0; k < 2; k++)
                if (!m.cpu[k].blocked)
                    active[k] += 500;
            m.run(999);
        }
        for (int k = 0; k < 2; k++)
            slots[k].push_back(active[k]);
        dma0 = std::max(dma0, copy);
        dma3 = std::max(dma3, voice);
        drawSlots = std::max(drawSlots, draw);
        count++;
        flips += page != m.reg(FRONT_H);
        sprites = std::max(sprites, int(m.reg(SPRITE_COUNT)));
        if (v("busy") && !asked)
            asked = count;
        if (v("spoken") != pcm) {
            lag = std::max(lag, count - asked);
            pcm = v("spoken");
            asked = 0;
            highwater = std::max(highwater, v("length"));
        }
        for (short w : m.audio) {
            peak = std::max(peak, abs(int(w)));
            if (audio.is_open())
                audio.write(reinterpret_cast<char *>(&w), 2);
        }
        m.audio.clear();
        if (m.cpu[0].fault || m.cpu[1].fault || m.reg(VIDEO_ERR) || m.reg(SOUND_ERR) || v("fail") ||
            v("speechError") || m.dma[0].error || m.dma[1].error || m.dma[2].error ||
            m.dma[3].error) {
            stats();
            capture("fault");
            exit(2);
        }
    }
}
void joy(int bits) {
    if (m.reg(JOY) != bits)
        m.schedule({Input::Stick, m.ticks, 0, bits});
}
void mouse(int buttons) {
    m.schedule({Input::Motion, m.ticks, 0, 0, buttons});
}
void tap(int k) {
    m.schedule({Input::Key, m.ticks, k, 1});
    run(3);
    m.schedule({Input::Key, m.ticks, k, 0});
    run(3);
}
// Match the scanned pixels to the native font, including the speaker tint.
void checkText(int x, int y, int pitch, int font, std::string text) {
    for (unsigned char c : text) {
        int src = 0x230000 + font * 8192 + c * 64;
        for (int j = 0; j < 8; j++)
            for (int i = 0; i < pitch; i++) {
                auto ink = m.mem[src + 8 * j + i];
                if (ink)
                    assert(m.video.frame[1280 * (y + j) + 2 * (x + i)] == m.video.palette[ink]);
            }
        x += pitch;
    }
}
void checkIntro() {
    checkText(40, 15, 8, 1, "DIRECTOR:");
    checkText(120, 15, 8, 0, "INTRUDER DETECTED.");
    checkText(6, 191, 6, 0, "A/D MOVE");
}
void report() {
    stats();
    std::cout << "refreshes " << count << " flips " << flips << " peak " << peak << " max sprites "
              << sprites << " max line " << scan << " speech lag " << lag << " frames, bytes "
              << highwater << " missed AI " << v("senseMiss") << " layout " << v("layout")
              << std::endl;
    std::cout << "busy lines DMA0/3 GPU " << dma0 << " " << dma3 << " " << drawSlots
              << " bus grants DRAM VRAM ARAM " << buses[1].grants << " " << buses[2].grants << " "
              << buses[3].grants << " low R6/SP " << dram0 << " " << dram1 << " " << sp0 << " "
              << sp1 << std::endl;
    for (auto &s : slots) {
        sort(s.begin(), s.end());
        std::cout << "active slot samples p50/95/99/max " << s[count / 2] << " "
                  << s[count * 95 / 100] << " " << s[count * 99 / 100] << " " << s.back()
                  << std::endl;
    }
}
// Navigate using the same button inputs as a player. Use the optional
// shortcut when the escape route offers one. No guest state is patched.
bool sectorRun() {
    int level = v("level"), last = -1, started = 0;
    bool back = false, heardLead = false, heardSpeech = false, rush = false;
    assert(m.reg(PLAY) && m.reg(SEQ) && m.reg(SEQ_H) == 1);
    int offset = m.reg(SEQ);
    assert(offset == v("scores", level + 1));
    std::string prefix = "sector" + std::to_string(level + 1);
    for (int f = 0; f < 4500 && v("mode") == 1; f++) {
        assert(m.reg(PLAY) && m.reg(SEQ) == offset && m.reg(V2_WAVES) == 0x42);
        if (v("leadOn")) {
            assert(m.reg(SEQ_RESERVE) == 7 && (!m.voices[3].stage || !(m.reg(V3_GATE) & 4)));
            heardLead |= m.voices[3].level && m.allocation[3] == 2;
        } else {
            assert(m.reg(SEQ_RESERVE) == 15);
            heardSpeech |= m.voices[3].level && (m.reg(V3_GATE) & 4);
        }
        if (v("phase") == 2 && m.reg(SEQ_TEMPO) == 280)
            rush = true;
        int t = v("tile"), r = v("room"), x = v("x"), y = v("y"), g = v("ground");
        int action = v("action");
        if (r != last) {
            started = f;
            last = r;
            back = false;
            stats();
        }
        if (f % 150 == 0)
            stats();
        if (f - started == 64)
            capture(prefix + "-" + std::to_string(t));
        if (v("beam") == 5)
            capture(prefix + "-beam");
        int b = 40;
        if (g && !(v("keys") & 16) &&
            (y == 176 || (t == 2 ? (x > 248 && x < 302) : x > 65 && x < 110)))
            b |= 16;
        if (t == 2 && v("active")) {
            if (x >= 396 && y > 104)
                b = 33;
            if (x >= 350 && y == 104 && g)
                back = true;
            if (back) {
                b = 36;
                if (x <= 385 && g && y == 104)
                    b |= 16;
                if (x < 240 && y < 90)
                    b = 32;
            }
        } else if (v("active") || action == 5) {
            int ladder = t == 6    ? 448
                         : t == 10 ? 224
                         : t == 11 ? 304
                         : t == 12 ? 208
                         : t == 14 ? 336
                                   : 408;
            if (x >= ladder - 6) {
                b = 33;
                if (x > ladder + 6)
                    b |= 4;
            }
        } else if (action == 4 && v("gate") && x >= 313) {
            b = 32;
            if (g && !(v("keys") & 16) &&
                (g == 7 || v("alarm", 2) == 56 || (v("armor", 2) <= 10 && v("alarm", 2) == 34)))
                b |= 16;
            if (v("alarm", 2) == 12)
                capture(prefix + "-warden");
        } else if (action == 3 && x >= 575) {
            b = 32;
            if (y > 144 && g == 7)
                b |= 16;
        }
        if (v("nearby") && (v("active") || action == 3 || action == 5))
            b = 64;
        joy(b);
        run(1);
    }
    joy(0);
    run(24);
    capture(prefix + "-end");
    assert(heardLead && heardSpeech && rush && !m.reg(PLAY) && peak < 32767);
    report();
    return v("mode") == 4 && v("nodes") == v("need") && v("phase") == 2 && !v("senseMiss") &&
           !m.disk.dirty;
}

int main(int argc, char **argv) {
    std::ifstream pc("hostile/driver.pc");
    pc >> driver;
    assert(driver);
    std::ifstream a("hostile/addresses.json");
    std::string line;
    std::regex re("\"@(\\w+)\": (\\d+)");
    while (getline(a, line)) {
        std::smatch sm;
        if (regex_search(line, sm, re))
            addr[sm[1]] = stoi(sm[2]);
    }
    m.load(file("furyos.bin"));
    assert(m.mount(file("HostileSystem.f32"), false));
    m.run(100000000);
    m.profile = &buses;
    m.audio.clear();
    scenario = argc > 1 ? argv[1] : "clear";
    std::ofstream trace("hostile/" + scenario + ".events");
    m.record = &trace;
    capture("title");
    assert(m.reg(PLAY) && m.reg(SEQ_H) == 1 && v("menuPlaying"));
    if (scenario == "music") {
        assert(m.loopLeft == 65535);
        assert(m.reg(V0_FX) == 0 && m.reg(V2_FX) == 2 && m.reg(V2_FX_BASE) == 61440);
        assert(m.controls[2][X_TUNE_A] == 4079 && m.controls[2][X_TUNE_B] == 4109);
        assert(m.controls[3][X_F_DEPTH] == Word(-75));
        // Confirm all channels actually sound and that the sequencer
        // wraps without waiting on the guest frame loop.
        unsigned heard = 0;
        for (int j = 0; j < 900; j++) {
            run(1);
            for (int i = 0; i < 4; i++)
                if (m.voices[i].level)
                    heard |= 1u << i;
        }
        assert(heard == 15);
        assert(m.loopLeft == 65534 && m.reg(PLAY) && m.reg(V2_FX) == 2);
        assert(peak > 1000 && peak < 32767);
        tap('S');
        tap('S');
        tap(13);
        tap('W');
        tap('W');
        tap(13);
        assert(!m.reg(PLAY) && !m.reg(SEQ_ACTIVE) && v("musicOff"));
        tap(27);
        tap(13);
        run(30);
        assert(!m.reg(PLAY) && v("spoken") && (m.reg(V3_GATE) & 4));
        tap(27);
        tap('Q');
        tap('S');
        tap('S');
        tap(13);
        tap('W');
        tap('W');
        tap(13);
        tap(27);
        assert(m.reg(PLAY));
        tap(13);
        assert(m.reg(PLAY) && m.reg(SEQ) && !m.reg(V2_FX) && m.reg(V2_WAVES) == 0x42);
        run(30);
        assert(v("spoken") && m.voices[3].stage && v("backing") == 4);
        assert(m.controls[0][X_GAIN_A] == m.programs[8].controls[X_GAIN_A] / 4);
        run(105);
        assert(v("leadOn") && v("backing") == 16 &&
               m.controls[0][X_GAIN_A] == m.programs[8].controls[X_GAIN_A]);
        tap(27);
        tap('Q');
        assert(m.reg(PLAY) && m.reg(V2_FX) == 2);
        tap('A');
        tap('S');
        tap(13);
        tap(13);
        assert(v("level") == 4 && v("seed") == 1 && v("mode") == 1);
        unsigned rng = 0x1621f00du ^ (4 << 10) ^ 1;
        for (int i = 0; i < 11; i++) {
            rng ^= rng << 13;
            rng ^= rng >> 17;
            rng ^= rng << 5;
            assert(v("layout", i) == 2 - int((rng >> 18) & 1));
        }
        tap(27);
        tap('R');
        assert(v("level") == 4 && v("hp") == 5 && !v("nodes") && m.reg(PLAY) &&
               m.reg(SEQ_TEMPO) == 256);
        report();
        return 0;
    }
    if (scenario.starts_with("sector")) {
        int level = scenario[6] - '1';
        for (int i = 0; i < level; i++)
            tap('D');
        tap(13);
        assert(v("level") == level);
        return sectorRun() ? 0 : 1;
    }
    if (scenario == "seed1" || scenario == "seed2") {
        tap('S');
        tap(13);
        if (scenario == "seed2") {
            tap('S');
            tap(13);
        }
    }
    if (scenario == "clear")
        audio.open("hostile/play.raw", std::ios::binary);
    tap(13);
    unsigned state = 0x1621f00du ^ v("seed");
    for (int i = 0; i < 6; i++) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        assert(v("layout", i) == (v("seed") ? 2 - int((state >> 18) & 1) : 0));
    }
    run(90);
    capture("airlock");
    checkIntro();
    report();
    tap(27);
    int freeze = v("frames");
    run(12);
    assert(v("frames") == freeze && v("mode") == 2);
    checkText(65, 2, 6, 0, "INTRUDER DETECTED.");
    checkText(5, 2, 6, 1, "DIRECTOR:");
    checkText(163, 191, 6, 0, "N");
    checkText(174, 191, 6, 0, "D");
    capture("route");
    tap(27);
    if (scenario == "gate") {
        // Run the lower bypass without activating any terminal.
        for (int i = 0; i < 1050 && v("mode") == 1; i++) {
            int x = v("x"), y = v("y");
            int b = 40;
            if (y == 176 && !(v("keys") & 16))
                b |= 16;
            if (v("room") == 2 && x >= 530)
                b |= 128;
            if (v("room") == 2 && x >= 554) {
                joy(40);
                run(5);
                joy(168);
                run(10);
                assert(v("room") == 2 && v("x") <= 554 && v("gate") && !v("phase"));
                std::cout << "Gate held" << std::endl;
                return 0;
            }
            joy(b);
            run(1);
        }
        stats();
        return 1;
    }
    if (scenario == "loss") {
        run(1600);
        report();
        capture("loss");
        assert(v("mode") == 3);
        tap(13);
        assert(v("mode") == 1 && v("hp") == 5);
        return 0;
    }
    if (scenario == "controls") {
        tap('J');
        tap('K');
        assert(!v("fire") && !v("cool"));
        mouse(1);
        run(1);
        assert(v("fire") == 8 && v("life", 0) && !v("cool"));
        mouse(3);
        run(8);
        assert(v("fire") == 8 && v("dash") && v("cool"));
        mouse(2);
        run(45);
        assert(!v("fire") && !v("cool") && !v("dash"));
        mouse(0);
        run(1);
        mouse(2);
        run(1);
        assert(v("cool") == 45 && v("dash") && !v("fire"));
        mouse(0);
        tap(27);
        tap('R');
        joy(136);
        run(9);
        joy(0);
        run(1);
        assert(v("x") > 79 && v("cool") > 0);
        tap(27);
        tap('R');
        assert(v("hp") == 5 && v("x") == 32);
        tap(27);
        tap('Q');
        assert(v("mode") == 0);
        tap('S');
        tap('S');
        tap(13);
        assert(v("mode") == 5);
        tap(13);
        assert(v("voiceOff"));
        tap(27);
        int before = v("spoken");
        tap(13);
        run(30);
        checkIntro();
        assert(v("spoken") == before && v("leadOn") && m.reg(SEQ_RESERVE) == 7);
        tap(27);
        tap('Q');
        tap(27);
        run(60);
        assert(m.cpu[1].stage == Stopped && m.reg(MODE) != 1);
        std::cout << "Mouse fire and dash, joystick, restart, settings and exit OK" << std::endl;
        return 0;
    }
    bool node = false, archive = false, done = false;
    int last = -1;
    for (int f = 0; f < 3500 && v("mode") == 1; f++) {
        int r = v("room"), x = v("x"), y = v("y"), p = v("phase"), g = v("ground");
        if (r != last || f % 100 == 0) {
            stats();
            last = r;
        }
        if (f == 45)
            capture("action");
        if (r == 1 && x >= 66 && x <= 70)
            capture("combat");
        if (r == 3 && x >= 351 && x <= 354)
            capture("archive");
        if (r == 4 && x >= 140 && x <= 144)
            capture("turbines");
        if (r == 5 && x >= 275 && x <= 278)
            capture("reactor");
        if (r == 1 && x >= 214 && x <= 218)
            capture("foundry");
        if (v("blackout") == 30)
            capture("blackout");
        if (v("blackout") == 4)
            capture("grid");
        if (r == 4 && x >= 230 && x <= 234)
            capture("escape");
        int b = 8 + 32;
        if (g && !(v("keys") & 16) &&
            ((y == 176) || (r == 0 && x > 70 && x < 140) || (r == 1 && x > 48 && x < 110) ||
             (r == 2 && x > 248 && x < 302) || (r == 3 && x > 90 && x < 124) ||
             (r == 4 && x > 85 && x < 120) || (r == 5 && x > 118 && x < 140)))
            b |= 16;
        if (r == 2 && !p) {
            if (x > 356 && y > 104)
                b = 1 + 32;
            if (x < 396 && x > 356 && y > 104)
                b = 8 + 32;
            if (x >= 350 && y == 104 && g)
                node = true;
            if (node) {
                b = 4 + 32;
                if (x <= 385 && g && y == 104)
                    b |= 16;
                if (x < 240 && y < 90)
                    b = 32;
                if (v("nearby"))
                    b = 64;
            }
        }
        if (r == 3 && p == 1) {
            if (x >= 400)
                archive = true;
            if (archive) {
                b = 1 + 32;
                if (x < 403)
                    b |= 8;
                if (x > 413)
                    b |= 4;
                if (v("nearby"))
                    b = 64;
            }
        }
        if (p == 2 && scenario == "timeout") {
            // Stand above the vault after its defenders have been neutralized.
            joy(32);
            run(90);
            joy(0);
            run(120);
            assert(v("seconds") == 25);
            checkText(120, 15, 8, 0, "26 SECONDS.");
            run(1500);
            capture("timeout");
            report();
            assert(v("mode") == 3 && v("hp") > 0 && !v("escape"));
            tap(13);
            assert(v("mode") == 1 && !v("phase") && !v("damage"));
            return 0;
        }
        if (r == 5 && x >= 575)
            done = true;
        if (done) {
            b = 32;
            if (y > 144 && g == 7)
                b |= 16;
            if (v("nearby"))
                b = 64;
        }
        joy(b);
        run(1);
    }
    run(40);
    capture("result");
    report();
    if (v("mode") != 4)
        return 1;
    checkText(65, 2, 6, 0, "YOU ESCAPED.");
    assert(!m.reg(PLAY) && m.loopLeft < 65535);
    assert(v("phase") == 2 && v("kills") && v("spoken") >= 5 && flips == count);
    assert(!v("senseMiss") && !m.disk.dirty);
    if (scenario == "campaign") {
        joy(0);
        run(4);
        for (int i = 1; i < 5; i++) {
            tap('D');
            assert(v("choice") == 1);
            tap('A');
            tap(13);
            assert(v("level") == i && v("kit") == 1 && v("banked") > 0);
            if (!sectorRun())
                return 1;
            assert(flips == count);
        }
        checkText(65, 2, 6, 0, "SYSTEM OFFLINE.");
        tap(13);
        assert(v("mode") == 0 && !v("level") && m.reg(PLAY));
    }
    if (scenario == "seed1")
        assert(v("layout") == 1);
    if (scenario == "seed2")
        assert(v("layout") == 2);
    return 0;
}
