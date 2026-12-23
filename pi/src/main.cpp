// FM-16 OS for Raspberry Pi. One static binary: PID 1 runs init, which
// starts this same file again as the emulator ("fm16").
// machine.hpp first: its register names (KEY_DOWN) must parse before Linux key macros exist.
#include "machine.hpp"
#include "empty_disk.hpp"
#include "audio.hpp"
#include "display.hpp"
#include "host.hpp"
#include "input.hpp"
#include "keymap.hpp"
#include "selftest.hpp"
#include "ui.hpp"
#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <memory>
#include <mutex>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

namespace pi {
int initMain();

namespace {
using namespace fm;
volatile sig_atomic_t terminate;

// Device choices match FuryLink IDs, as in the Windows Hardware menu.
constexpr int ports = 4;
constexpr Word loopback = 1, sampler = 2;
constexpr const char *deviceNames[] = {"EMPTY",   "LOOPBACK", "MONO SAMPLER", "SERIAL MODEM",
                                       "PRINTER", "SCANNER",  "CAMERA",       "ETHERNET"};

Word deviceAt(const Machine &m, int port) {
    if (!m.attached[port]) return 0;
    if (m.samplers[port].installed) return sampler;
    auto id = m.cards[port].id;
    return id ? id : loopback;
}

void configure(Machine &m, int port, Word id) {
    if (id <= loopback) m.attach(port, id == loopback);
    else if (id == sampler) m.installSampler(port);
    else m.installCard(port, id);
}

// Shows frames on a separate thread: a hardware page flip can wait for vblank.
class Presenter {
public:
    explicit Presenter(Display &d) : display(d), worker([this] { loop(); }) {}
    ~Presenter() {
        {
            std::lock_guard g(lock);
            stopping = true;
        }
        wake.notify_one();
        worker.join();
    }
    void submit(const std::uint16_t *pixels) {
        {
            std::lock_guard g(lock);
            std::copy_n(pixels, screenW * screenH, pending.begin());
            fresh = true;
        }
        wake.notify_one();
    }

private:
    Display &display;
    std::mutex lock;
    std::condition_variable wake;
    std::vector<std::uint16_t> pending = std::vector<std::uint16_t>(screenW * screenH),
                               shown = std::vector<std::uint16_t>(screenW * screenH);
    bool fresh = false, stopping = false;
    std::thread worker;
    void loop() {
        for (;;) {
            {
                std::unique_lock g(lock);
                wake.wait(g, [&] { return fresh || stopping; });
                if (stopping) return;
                std::swap(pending, shown);
                fresh = false;
            }
            display.present(shown.data());
        }
    }
};

// Writes guest disk changes back to the SD card in the background, sector
// blocks only, so a save never stalls the emulator for a full 32 MiB copy.
class Saver {
public:
    ~Saver() { wait(); }
    void begin(const std::string &path, const std::vector<Byte> &image) {
        wait();
        std::lock_guard g(lock);
        target = path;
        saved = image;
    }
    void save(const std::vector<Byte> &image) {
        wait();
        std::lock_guard g(lock);
        if (target.empty()) return;
        auto copy = image;
        busy = std::thread([this, copy = std::move(copy)] { write(copy); });
    }
    void wait() {
        if (busy.joinable()) busy.join();
    }
    bool failed = false;

private:
    std::mutex lock;
    std::string target;
    std::vector<Byte> saved;
    std::thread busy;
    void write(const std::vector<Byte> &image) {
        int fd = open(target.c_str(), O_WRONLY | O_CLOEXEC);
        if (fd < 0 || saved.size() != image.size()) {
            failed = !publish(target, image, true);
            if (fd >= 0) close(fd);
            if (!failed) saved = image;
            return;
        }
        constexpr size_t block = 4096;
        size_t written = 0;
        bool ok = true;
        for (size_t at = 0; at < image.size(); at += block) {
            size_t n = std::min(block, image.size() - at);
            if (!std::memcmp(&image[at], &saved[at], n)) continue;
            ok &= pwrite(fd, &image[at], n, off_t(at)) == ssize_t(n);
            written += n;
        }
        ok &= !fsync(fd);
        close(fd);
        failed = !ok;
        if (ok) saved = image;
        log("saved %zu KiB to %s%s", written / 1024, target.c_str(), ok ? "" : " (FAILED)");
    }
};

class App {
public:
    int run(bool haveBoot);

private:
    Settings settings;
    std::vector<Byte> rom;
    std::unique_ptr<Machine> machine;
    std::unique_ptr<Display> display;
    std::unique_ptr<Presenter> presenter;
    Audio audio;
    Inputs inputs;
    Saver saver;
    std::vector<std::uint16_t> canvas = std::vector<std::uint16_t>(screenW * screenH);

    std::string mountedPath, mountedName;
    bool paused = false, quitting = false;
    int exitCode = PowerOff;
    double dirtySince = 0;

    // Input state
    bool ctrl = false, alt = false;
    std::map<int, Word> held;  // physical key -> guest key delivered on press
    std::map<int, bool> eaten; // shortcut keys whose release must stay with the host
    std::uint16_t pads[2]{}, keypad = 0, published[2]{0xffff, 0xffff};
    int pointerX = 0, pointerY = 0, motionX = 0, motionY = 0;
    double motionFracX = 0, motionFracY = 0, mouseSpeed = 0.5;
    unsigned buttons = 0;
    bool pointerChanged = false, keypadJoystick = false, showSpeed = false, logKeys = false;

    // Menus
    enum class Screen { None, Main, Library, Ports, Settings, Confirm } screen = Screen::None;
    Menu menu;
    std::vector<std::string> libraryPaths;
    std::function<void()> confirmed;
    Screen confirmReturn = Screen::None;
    std::string notice;
    double noticeUntil = 0;

    // Speed meter
    double meterStart = 0;
    int meterFrames = 0, speed = 100;

    void restart();
    bool flush(bool wait);
    bool mountDisk(const std::string &path, bool writable);
    void eject();
    void launch(const std::string &path);
    void quitToLibrary();
    void blankDisk();
    void runFrame();
    void compose();
    void say(const std::string &text) {
        notice = upper(text);
        noticeUntil = now() + 3;
    }

    void onKey(int code, bool down);
    void onPad(int pad, std::uint16_t bits);
    void sendPads();
    void releaseGuest();
    bool shortcut(int code);

    void open(Screen s);
    void menuKey(int code);
    void choose(int index, int direction);
    void confirm(const std::string &question, std::function<void()> action);
    void shutdown(int code) {
        exitCode = code;
        quitting = true;
    }
};

void App::restart() {
    auto fresh = std::make_unique<Machine>();
    fresh->load(rom);
    if (machine && !machine->disk.image.empty())
        fresh->mount(std::move(machine->disk.image), machine->disk.writable);
    if (machine) {
        for (int port = 0; port < ports; ++port) {
            if (!machine->attached[port]) continue;
            configure(*fresh, port, deviceAt(*machine, port));
            auto &card = machine->cards[port];
            if (card.offline) fresh->lineState(port, true);
            fresh->cards[port].printed = std::move(card.printed);
            fresh->cards[port].raster = card.raster;
        }
    }
    machine = std::move(fresh);
    pointerX = pointerY = 0;
    published[0] = published[1] = 0xffff;
    sendPads();
    audio.clear();
}

bool App::flush(bool wait) {
    auto &disk = machine->disk;
    if (!disk.dirty || mountedPath.empty()) return true;
    saver.save(disk.image);
    disk.dirty = false;
    dirtySince = 0;
    if (wait) saver.wait();
    return !saver.failed;
}

bool App::mountDisk(const std::string &path, bool writable) {
    flush(true);
    auto image = readFile(path, diskBytes);
    if (image.size() != diskBytes) {
        say("cannot read " + path.substr(path.rfind('/') + 1));
        return false;
    }
    saver.begin(writable ? path : "", image);
    if (!machine->mount(std::move(image), writable)) return false;
    mountedPath = writable ? path : "";
    mountedName = path.substr(path.rfind('/') + 1);
    log("mounted %s %s", path.c_str(), writable ? "writable" : "read-only");
    return true;
}

void App::eject() {
    flush(true);
    machine->eject();
    mountedPath.clear();
    mountedName.clear();
    saver.begin("", {});
}

// Library disks start from pristine copies in Disks/. Saves go to a working
// copy in Saves/ so the originals stay untouched.
void App::launch(const std::string &path) {
    std::string target = path;
    bool writable = settings.flag("saves", true);
    if (path.rfind(disksDir, 0) == 0 && writable) {
        target = std::string(savesDir) + path.substr(path.rfind('/'));
        if (!exists(target)) {
            auto bytes = readFile(path, diskBytes);
            if (bytes.size() != diskBytes || !publish(target, bytes, false)) {
                log("cannot create %s; mounting read-only", target.c_str());
                target = path;
                writable = false;
            }
        }
    }
    if (path.empty()) eject();
    else if (!mountDisk(target, writable)) return;
    restart();
    paused = false;
}

// Save and close the running program, then pick another disk. FuryOS restarts
// with no disk behind the library, so Esc there leaves a clean machine.
void App::quitToLibrary() {
    auto left = mountedName;
    if (!flush(true)) say("save failed; see fm16/logs");
    eject();
    restart();
    paused = false;
    if (!left.empty()) log("quit %s to library", left.c_str());
    open(Screen::Library);
    // Keep the cursor on the disk just closed.
    for (size_t i = 0; i < libraryPaths.size(); ++i)
        if (!left.empty() && libraryPaths[i].size() > left.size() &&
            libraryPaths[i].compare(libraryPaths[i].size() - left.size() - 1, std::string::npos, "/" + left) == 0)
            menu.selected = int(i);
}

void App::blankDisk() {
    for (int n = 1; n < 1000; ++n) {
        auto path = std::string(savesDir) + "/Blank" + std::to_string(n) + ".f32";
        if (exists(path)) continue;
        std::vector<Byte> image(diskBytes);
        std::copy_n(emptyDiskPrefix, sizeof emptyDiskPrefix, image.begin());
        if (publish(path, image, false) && mountDisk(path, true)) say("mounted Blank" + std::to_string(n));
        return;
    }
}

// One 60 Hz frame. Samplers hear a 440 Hz tone, as on Windows.
void App::runFrame() {
    constexpr Tick frame = 400000;
    for (int port = 0; port < ports; ++port) {
        if (!machine->samplers[port].mode) continue;
        Byte pcm[368];
        auto count = (machine->phase + frame * 22050) / 24000000;
        for (Tick i = 0; i < count; ++i) {
            auto phase = ((machine->samples + i) * 440) % 22050;
            pcm[i] = Byte(int(80 * std::sin(6.283185307179586 * phase / 22050)));
        }
        machine->feedSampler(port, {pcm, size_t(count)});
    }
    machine->run(frame);
    auto &a = machine->audio;
    if (!a.empty()) {
        std::vector<std::int16_t> samples(a.begin(), a.end());
        audio.push(samples.data(), samples.size() / 2);
        a.clear();
    }
}

void App::sendPads() {
    for (int i = 0; i < 2; ++i) {
        std::uint16_t bits = (pads[i] | (i == 1 ? keypad : 0)) & 255;
        if (bits == published[i] || !machine) continue;
        published[i] = bits;
        machine->schedule({Input::Stick, machine->ticks, i, bits, 0});
    }
}

void App::releaseGuest() {
    held.clear();
    keypad = 0;
    pads[0] = pads[1] = 0;
    sendPads();
    buttons = 0;
    machine->deliver();
    machine->mouse(0, 0, 0);
    for (Word k = 1; k < 512; ++k)
        if (machine->down[k]) machine->key(k, false);
}

bool App::shortcut(int code) {
    if (code == KEY_POWER) {
        shutdown(PowerOff);
        return true;
    }
    if (code == KEY_COMPOSE || code == KEY_MENU) {
        open(Screen::Main);
        return true;
    }
    if (ctrl && alt && code == KEY_DELETE) {
        confirm("restart the raspberry pi?", [this] { shutdown(Reboot); });
        return true;
    }
    if (!ctrl) return false;
    switch (code) {
    case KEY_O: open(Screen::Library); return true;
    case KEY_Q: quitToLibrary(); return true;
    case KEY_R: flush(true); restart(); paused = false; say("rebooted"); return true;
    case KEY_E: eject(); say("disk unmounted"); return true;
    case KEY_N: blankDisk(); return true;
    case KEY_P: paused = !paused; say(paused ? "paused" : "running"); return true;
    }
    return false;
}

void App::onKey(int code, bool down) {
    if (logKeys) log("key %d %s", code, down ? "down" : "up");
    if (code == KEY_LEFTCTRL || code == KEY_RIGHTCTRL) ctrl = down;
    if (code == KEY_LEFTALT || code == KEY_RIGHTALT) alt = down;
    // A shortcut's release belongs to the host even if a menu opened meanwhile.
    if (!down && eaten.erase(code)) return;
    if (screen != Screen::None) {
        if (down) menuKey(code);
        return;
    }
    if (down && shortcut(code)) {
        eaten[code] = true;
        return;
    }
    if (keypadJoystick) {
        if (auto bit = keypadStick(code)) {
            keypad = down ? keypad | bit : keypad & ~bit;
            sendPads();
        }
    }
    if (down) {
        if (held.count(code)) return;
        auto key = fm16Key(code);
        held[code] = key;
        if (key) machine->schedule({Input::Key, machine->ticks, key, 1, 0});
    } else {
        auto it = held.find(code);
        if (it == held.end()) return;
        if (it->second) machine->schedule({Input::Key, machine->ticks, it->second, 0, 0});
        held.erase(it);
    }
}

void App::onPad(int pad, std::uint16_t bits) {
    if (pad < 0 || pad > 1) return;
    auto before = pads[pad];
    pads[pad] = bits;
    auto pressed = bits & ~before;
    bool menuChord = (pressed & Guide) || ((bits & (Start | Select)) == (Start | Select) &&
                                           (pressed & (Start | Select)));
    if (screen != Screen::None) {
        if (pressed & Up) menuKey(KEY_UP);
        if (pressed & Down) menuKey(KEY_DOWN);
        if (pressed & Left) menuKey(KEY_LEFT);
        if (pressed & Right) menuKey(KEY_RIGHT);
        if (pressed & A) menuKey(KEY_ENTER);
        if (pressed & (B | Guide)) menuKey(KEY_ESC);
        if (pressed & X) menuKey(KEY_R);
        return;
    }
    if (menuChord) {
        open(Screen::Main);
        return;
    }
    sendPads();
}

void App::open(Screen s) {
    if (screen == Screen::None && s != Screen::None) releaseGuest();
    screen = s;
    menu = Menu{};
    switch (s) {
    case Screen::None:
        return;
    case Screen::Main:
        menu.title = "FM-16";
        menu.items = {"resume",
                      mountedName.empty() ? "disk library" : "quit to disk library",
                      "swap disk (keep running)",
                      "reboot fm-16",
                      mountedName.empty() ? "unmount disk (none)" : "unmount " + mountedName,
                      "new blank disk",
                      paused ? "resume machine" : "pause machine",
                      "furylink hardware",
                      "settings",
                      "restart raspberry pi",
                      "shut down"};
        menu.footer = "enter select   esc back";
        menu.message = mountedName.empty() ? "no disk" : "disk: " + mountedName;
        break;
    case Screen::Library: {
        menu.title = "disk library";
        menu.footer = "enter play   r reset save   esc back";
        libraryPaths.clear();
        auto saves = listDir(savesDir, ".f32");
        for (auto &name : listDir(disksDir, ".f32")) {
            libraryPaths.push_back(std::string(disksDir) + "/" + name);
            bool saved = std::find(saves.begin(), saves.end(), name) != saves.end();
            menu.items.push_back(name.substr(0, name.size() - 4) + (saved ? "  (saved)" : ""));
        }
        auto originals = listDir(disksDir, ".f32");
        for (auto &name : saves)
            if (std::find(originals.begin(), originals.end(), name) == originals.end()) {
                libraryPaths.push_back(std::string(savesDir) + "/" + name);
                menu.items.push_back(name.substr(0, name.size() - 4) + "  (your disk)");
            }
        libraryPaths.push_back("");
        menu.items.push_back("furyos with no disk");
        for (size_t i = 0; i < libraryPaths.size(); ++i) {
            auto file = libraryPaths[i].substr(libraryPaths[i].rfind('/') + 1);
            if (!file.empty() && file == mountedName) menu.selected = int(i);
        }
        menu.message = settings.flag("saves", true) ? "progress saves to the sd card" : "saves are off";
        break;
    }
    case Screen::Ports:
        menu.title = "furylink";
        for (int p = 0; p < ports; ++p) {
            auto id = deviceAt(*machine, p);
            std::string label = "port " + std::to_string(p + 1) + ": " + deviceNames[id];
            auto &card = machine->cards[p];
            if (card.offline) label += card.id == Machine::Printer ? "  (no paper)" : "  (offline)";
            menu.items.push_back(label);
        }
        menu.footer = "left right change device   r line   esc back";
        menu.message = "changes take effect now";
        break;
    case Screen::Settings: {
        menu.title = "settings";
        char volume[32];
        snprintf(volume, sizeof volume, "volume: %d", int(settings.number("volume", 100)));
        menu.items = {volume, std::string("show speed: ") + (showSpeed ? "on" : "off"),
                      std::string("keypad joystick 2: ") + (keypadJoystick ? "on" : "off"),
                      "audio: " + audio.description, "video: " + display->description};
        menu.footer = "left right change   esc back";
        menu.message = "edit fm16/fm16.txt for more";
        break;
    }
    case Screen::Confirm:
        break;
    }
    for (auto &item : menu.items) item = upper(item);
    menu.title = upper(menu.title);
    menu.footer = upper(menu.footer);
    menu.message = upper(menu.message);
}

void App::confirm(const std::string &question, std::function<void()> action) {
    auto back = screen;
    if (screen == Screen::None) releaseGuest();
    confirmReturn = back;
    screen = Screen::Confirm;
    confirmed = std::move(action);
    menu = Menu{};
    menu.title = "are you sure";
    menu.message = upper(question);
    menu.items = {"NO", "YES"};
    menu.footer = "ENTER SELECT   ESC BACK";
    menu.title = upper(menu.title);
}

void App::menuKey(int code) {
    switch (code) {
    case KEY_UP: menu.move(-1); break;
    case KEY_DOWN: menu.move(1); break;
    case KEY_LEFT: choose(menu.selected, -1); break;
    case KEY_RIGHT: choose(menu.selected, 1); break;
    case KEY_ENTER: case KEY_KPENTER: case KEY_SPACE: choose(menu.selected, 0); break;
    case KEY_R:
        if (screen == Screen::Library && menu.selected < int(libraryPaths.size())) {
            auto path = libraryPaths[menu.selected];
            if (path.rfind(disksDir, 0)) break;
            auto save = std::string(savesDir) + path.substr(path.rfind('/'));
            if (!exists(save)) break;
            confirm("erase saved progress for " + path.substr(path.rfind('/') + 1) + "?", [this, save] {
                if (save == mountedPath) eject();
                unlink(save.c_str());
                sync();
                say("save erased");
                open(Screen::Library);
            });
        } else if (screen == Screen::Ports) {
            machine->lineState(menu.selected, !machine->cards[menu.selected].offline);
            int keep = menu.selected;
            open(Screen::Ports);
            menu.selected = keep;
        }
        break;
    case KEY_ESC: case KEY_BACKSPACE:
        if (screen == Screen::Main) open(Screen::None);
        else if (screen == Screen::Confirm) open(confirmReturn == Screen::None ? Screen::None : confirmReturn);
        else open(Screen::Main);
        break;
    }
}

void App::choose(int index, int direction) {
    switch (screen) {
    case Screen::Main:
        if (direction) return;
        switch (index) {
        case 0: open(Screen::None); break;
        case 1: quitToLibrary(); break;
        case 2: open(Screen::Library); break;
        case 3: flush(true); restart(); paused = false; open(Screen::None); say("rebooted"); break;
        case 4: eject(); open(Screen::None); say("disk unmounted"); break;
        case 5: blankDisk(); open(Screen::None); break;
        case 6: paused = !paused; open(Screen::None); break;
        case 7: open(Screen::Ports); break;
        case 8: open(Screen::Settings); break;
        case 9: confirm("restart the raspberry pi?", [this] { shutdown(Reboot); }); break;
        case 10: confirm("shut down fm-16?", [this] { shutdown(PowerOff); }); break;
        }
        break;
    case Screen::Library:
        if (direction || index >= int(libraryPaths.size())) return;
        launch(libraryPaths[index]);
        open(Screen::None);
        say(libraryPaths[index].empty() ? "furyos ready" : "loading " + mountedName);
        break;
    case Screen::Ports: {
        Word id = deviceAt(*machine, index);
        int count = int(std::size(deviceNames));
        id = Word(((id + (direction ? direction : 1)) % count + count) % count);
        configure(*machine, index, id);
        open(Screen::Ports);
        menu.selected = index;
        break;
    }
    case Screen::Settings: {
        int step = direction ? direction : 1;
        if (index == 0) {
            int v = std::clamp(int(settings.number("volume", 100)) + step * 10, 0, 200);
            settings.values["volume"] = std::to_string(v);
            audio.stop();
            audio.start(settings.text("audio", "auto"), v);
        } else if (index == 1) {
            showSpeed = !showSpeed;
        } else if (index == 2) {
            keypadJoystick = !keypadJoystick;
            keypad = 0;
        } else {
            return;
        }
        open(Screen::Settings);
        menu.selected = index;
        break;
    }
    case Screen::Confirm: {
        if (direction) {
            menu.move(direction);
            return;
        }
        auto action = std::move(confirmed);
        auto back = confirmReturn;
        if (index == 1 && action) {
            open(back == Screen::Confirm ? Screen::None : back);
            action();
        } else {
            open(back);
        }
        break;
    }
    case Screen::None:
        break;
    }
}

void App::compose() {
    std::copy_n(machine->video.frame.begin(), screenW * screenH, canvas.begin());
    Canvas c{canvas.data()};
    if (screen != Screen::None) menu.draw(c);
    if (paused && screen == Screen::None) {
        c.fill(0, 0, 80, 14, color::navy);
        c.text(4, 4, "PAUSED", color::amber);
    }
    if (showSpeed) {
        auto s = "SPEED " + std::to_string(speed);
        c.fill(screenW - Canvas::width(s) - 8, 0, Canvas::width(s) + 8, 14, color::navy);
        c.text(screenW - Canvas::width(s) - 4, 4, s, speed >= 98 ? color::sky : color::amber);
    }
    if (!notice.empty() && now() < noticeUntil) {
        int w = Canvas::width(notice) + 16;
        c.fill((screenW - w) / 2, screenH - 22, w, 16, color::navy);
        c.text((screenW - w) / 2 + 8, screenH - 18, notice, color::paper);
    }
}

int App::run(bool haveBoot) {
    settings.load(settingsFile);
    mouseSpeed = settings.number("mouse_speed", 0.5);
    showSpeed = settings.flag("show_speed", false);
    keypadJoystick = settings.flag("keypad_joystick", false);
    logKeys = settings.flag("log_keys", false);

    rom = readFile(std::string(homeDir) + "/furyos.bin", 32768); // optional override
    if (rom.empty()) rom = readFile("/fm16/furyos.bin", 32768);
    if (rom.empty()) {
        log("cannot load the FuryOS ROM");
        return Failure;
    }
    if (settings.flag("selftest", false)) {
        // Same lines as pi/tools/selftest.cpp prints on a desktop for these files.
        log("%s", selftestLine("(none)", selftestHash(rom, {})).c_str());
        for (auto &name : listDir(disksDir, ".f32"))
            log("%s", selftestLine(name, selftestHash(rom, readFile(std::string(disksDir) + "/" + name,
                                                                     diskBytes))).c_str());
        log("selftest done");
    }
    // Run every core at full speed; the emulator needs it more than the power saving.
    auto governor = settings.text("cpu_governor", "performance");
    for (int cpu = 0; cpu < 8; ++cpu) {
        auto path = "/sys/devices/system/cpu/cpu" + std::to_string(cpu) + "/cpufreq/scaling_governor";
        if (FILE *f = fopen(path.c_str(), "w")) {
            fputs(governor.c_str(), f);
            fclose(f);
        }
    }
    consoleGraphics(true);
    // A television may still be off. Wait for one rather than give up.
    for (int tries = 0; !display; ++tries) {
        display = openDisplay(settings.text("scale", "fit"), settings.text("video_mode", ""));
        if (display) break;
        if (!tries) log("no display found; waiting for one");
        if (terminate) return PowerOff;
        sleep(2);
    }
    log("video: %s", display->description.c_str());
    presenter = std::make_unique<Presenter>(*display);
    audio.start(settings.text("audio", "auto"), settings.number("volume", 100));
    inputs.start();
    restart();

    if (!haveBoot) say("no fm16 folder on the sd card");
    auto autoboot = settings.text("autoboot", "library");
    if (autoboot == "library") open(Screen::Library);
    else if (autoboot != "none") {
        auto path = std::string(disksDir) + "/" + autoboot;
        if (exists(path)) launch(path);
        else open(Screen::Library);
    }

    InputSink sink;
    sink.key = [this](int code, bool down) { onKey(code, down); };
    sink.motion = [this](int dx, int dy) {
        motionFracX += dx * mouseSpeed;
        motionFracY += dy * mouseSpeed;
        int mx = int(motionFracX), my = int(motionFracY);
        motionFracX -= mx;
        motionFracY -= my;
        int x = std::clamp(pointerX + motionX + mx, 0, screenW - 1);
        int y = std::clamp(pointerY + motionY + my, 0, screenH - 1);
        motionX = x - pointerX;
        motionY = y - pointerY;
        pointerChanged = true;
    };
    sink.absolute = [this](double ax, double ay) {
        double px = (ax * display->width - display->viewX) * screenW / display->viewW;
        double py = (ay * display->height - display->viewY) * screenH / display->viewH;
        motionX = std::clamp(int(px), 0, screenW - 1) - pointerX;
        motionY = std::clamp(int(py), 0, screenH - 1) - pointerY;
        pointerChanged = true;
    };
    sink.buttons = [this](unsigned b) {
        buttons = b;
        pointerChanged = true;
    };
    sink.pad = [this](int pad, std::uint16_t bits) { onPad(pad, bits); };

    const double frameTime = 1.0 / 60;
    double next = now();
    meterStart = next;
    while (!quitting) {
        if (terminate) shutdown(PowerOff);
        double wait = next - now();
        inputs.poll(sink, wait > 0 ? int(wait * 1000) : 0);
        if (pointerChanged && screen == Screen::None) {
            machine->schedule({Input::Motion, machine->ticks, motionX, motionY, int(buttons)});
            pointerX += motionX;
            pointerY += motionY;
            motionX = motionY = 0;
            pointerChanged = false;
        } else if (screen != Screen::None) {
            motionX = motionY = 0;
            pointerChanged = false;
        }
        double t = now();
        if (t < next) continue;
        next = t - next > 0.25 ? t + frameTime : next + frameTime; // don't chase a long stall
        if (!paused && screen == Screen::None) {
            runFrame();
            ++meterFrames;
        }
        if (t - meterStart >= 1) {
            speed = int(std::lround(meterFrames * 100 / 60.0 / (t - meterStart)));
            meterStart = t;
            meterFrames = 0;
            if (paused || screen != Screen::None) speed = 100;
        }
        // Save shortly after the guest finishes writing, in case power is cut.
        if (machine->disk.dirty && !machine->disk.busy) {
            if (!dirtySince) dirtySince = t;
            else if (t - dirtySince > 2) flush(false);
        } else if (machine->disk.busy) {
            dirtySince = 0;
        }
        compose();
        presenter->submit(canvas.data());
    }
    log("shutting down");
    flush(true);
    presenter.reset();
    audio.stop();
    inputs.release();
    // Leave a goodbye frame up while init powers off.
    std::fill(canvas.begin(), canvas.end(), color::navy);
    Canvas c{canvas.data()};
    auto bye = std::string(exitCode == Reboot ? "RESTARTING" : "IT IS NOW SAFE TO UNPLUG");
    c.text((screenW - Canvas::width(bye, 2)) / 2, 190, bye, color::amber, 2);
    display->present(canvas.data());
    return exitCode;
}

} // namespace
} // namespace pi

int main(int argc, char **argv) {
    if (getpid() == 1) return pi::initMain();
    bool haveBoot = !(argc > 1 && !std::strcmp(argv[1], "--no-boot"));
    signal(SIGTERM, [](int) { pi::terminate = 1; });
    auto logPath = std::string(pi::logsDir) + "/fm16.log";
    struct stat st{};
    if (!stat(logPath.c_str(), &st) && st.st_size > 512 * 1024)
        rename(logPath.c_str(), (logPath + ".old").c_str());
    if (haveBoot) pi::openLog(logPath.c_str());
    try {
        pi::App app;
        return app.run(haveBoot);
    } catch (const std::exception &e) {
        pi::log("fatal: %s", e.what());
        return pi::Failure;
    }
}
