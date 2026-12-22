#include "machine.hpp"
#include <filesystem>
#include <iostream>
using namespace fm;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            std::cerr << __LINE__ << " failed: " #x "\n";                                          \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)
int main() {
    Machine m;
    m.load(file("furyos.bin"));
    int port = 0;
    auto put = [&](int off, Word v) { return m.peripheral(L0_ID + port * 256 + off, true, v); };
    auto get = [&](int off) {
        Word v = 0;
        if (!m.peripheral(L0_ID + port * 256 + off, false, v))
            throw std::runtime_error("read");
        return v;
    };
    auto readText = [&]() {
        std::string s;
        while (get(8))
            s += char(get(14));
        return s;
    };
    auto send = [&](std::string s) {
        for (char x : s)
            put(16, x);
        m.run(4000000);
        return readText();
    };
    m.installCard(0, Machine::Modem);
    CHECK(send("AT\r").find("OK") != std::string::npos);
    send("ATDT3\r");
    CHECK(!m.cards[0].carrier);
    m.run(12000000);
    CHECK(readText().find("BUSY") != std::string::npos);
    put(12, 1);
    put(10, 1);
    put(52, 1200);
    put(54, 5);
    put(16, 255);
    m.run(240000);
    CHECK(!get(8));
    m.run(2);
    CHECK(get(14) == 255);
    m.installCard(0, Machine::Printer);
    put(12, 2);
    m.lineState(0, true);
    for (int i = 0; i < 256; i++)
        CHECK(put(16, i));
    CHECK(!m.ready(L0_OUT, true));
    m.run(5000);
    CHECK(m.cards[0].job.empty());
    m.lineState(0, false);
    m.run(700000);
    put(12, 3);
    CHECK(m.cards[0].printed.size() == 256 && m.cards[0].printed[255] == 255);
    put(12, 1);
    put(10, 1);
    put(12, 2);
    for (int n = 0; n < 125; n++) {
        for (int j = 0; j < 256; j++)
            CHECK(put(16, 0x55aa));
        m.run(615000);
    }
    put(12, 3);
    CHECK(m.cards[0].raster && m.cards[0].printed.size() == 64000 && m.cards[0].printed[0] == 170);
    m.installCard(0, Machine::Scanner);
    put(40, 3);
    put(42, 2);
    put(12, 2);
    m.run(150000);
    CHECK(get(8) == 2 && get(34) == 3 && get(62) == 1);
    get(14);
    CHECK((get(14) & 0xff00) == 0);
    m.run(48000);
    CHECK(get(62) == 2);
    m.installCard(0, Machine::Camera);
    m.awaitCamera(0);
    put(10, 1);
    put(12, 2);
    m.run(2400001);
    CHECK(!get(8));
    m.feedPixels(0, std::vector<Byte>(32000, 0x5a));
    m.run(2400000);
    CHECK(get(8) == 16000 && get(14) == 0x5a5a);
    m.installCard(0, Machine::Camera);
    put(10, 1);
    put(12, 2);
    m.run(4800001);
    CHECK(get(50) == 1 && get(8) == 16000 && get(14) == 65535);
    auto path = std::filesystem::temp_directory_path() /
                ("fm16-camera-" + std::to_string(m.stateHash()) + ".snap");
    m.saveState(path.string());
    auto hash = m.stateHash();
    m.run(1000);
    m.loadState(path.string());
    std::filesystem::remove(path);
    CHECK(hash == m.stateHash() && get(8) == 15999);
    m.reg(D2_SRC) = 14;
    m.reg(D2_SRC_H) = 241;
    m.reg(D2_DST_H) = 32;
    m.reg(D2_LEN) = 32000;
    m.reg(D2_CTRL) = 13;
    m.start(2);
    m.run(1000);
    m.attach(0, false);
    CHECK(m.dma[2].error == 3);
    for (int j = 0; j < 2; j++)
        m.installCard(j, Machine::Ethernet);
    put(34, 13);
    put(12, 2);
    CHECK(get(38) == 1);
    put(12, 1);
    for (int i = 0; i < 2; ++i) {
        for (auto w : {0x4602, 0x164d, 0x200, 0x4602, 0x164d, 0x100, 0x1234, 0xaa12})
            put(16, w);
        put(34, 15);
        put(12, 2);
        m.run(2000);
    }
    port = 1;
    CHECK(get(8) == 8 && get(50) == 1 && get(38) == 4);
    for (int i = 0; i < 7; i++)
        get(14);
    CHECK(get(14) == 0x12);
    auto boot = [&](const char *image, int id) {
        m = Machine{};
        m.load(file("furyos.bin"));
        m.mount(file(image), true);
        m.installCard(3, id);
        m.run(72000000);
    };
    auto press = [&](int x) {
        m.key(x, true);
        m.run(400000);
        m.key(x, false);
        m.run(400000);
    };
    boot("FuryTerminal.f32", 3);
    for (char x : std::string("ATDT1\r"))
        press(x);
    m.run(16000000);
    CHECK(m.cards[3].carrier && !m.cpu[0].fault);
    for (char x : std::string("BYE\r"))
        press(x);
    CHECK(!m.cards[3].carrier);
    boot("FuryNet.f32", 7);
    CHECK(read(&m.mem[RAM + 30]) == 1 && m.cards[3].done && !m.cpu[0].fault);
    boot("FuryEdit.f32", 4);
    for (int x : {65, 66, 336, 88, 335, 13, 67, 314})
        press(x);
    auto &job = m.cards[3].printed;
    CHECK(std::string(job.begin(), job.end()) == "AXB\nC");
    press(315);
    press('A');
    press(13);
    m.run(15000000);
    CHECK(m.disk.dirty);
    press('Z');
    press(316);
    press('A');
    press(13);
    m.run(15000000);
    press(314);
    CHECK(std::string(job.begin(), job.end()) == "AXB\nC" && !m.cpu[0].fault);
}
