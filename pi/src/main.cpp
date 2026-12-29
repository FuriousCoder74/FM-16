// FM-16 OS for Raspberry Pi. One static binary: PID 1 runs init, which
// starts this same file again as the emulator ("fm16").
// machine.hpp first: its register names (KEY_DOWN) must parse before Linux key macros exist.
#include "machine.hpp"
#include "setup.hpp"
#include "empty_disk.hpp"
#include "audio.hpp"
#include "bluetooth.hpp"
#include "splash.hpp"
#include "display.hpp"
#include "host.hpp"
#include "furydrive.hpp"
#include "input.hpp"
#include "keymap.hpp"
#include "saver.hpp"
#include "selftest.hpp"
#include "ui.hpp"
#include <algorithm>
#include <atomic>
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
                                       "PRINTER", "SCANNER",  "CAMERA",       "ETHERNET", "FURYDRIVE F32", "FURYDRIVE HD-256"};

Word deviceAt(const Machine &m, int port) {
    if (!m.attached[port]) return 0;
    if (m.samplers[port].installed) return sampler;
    auto id = m.cards[port].id;
    if (id==Machine::FuryDrive && m.drives[port].model==2) return id+1;
    return id ? id : loopback;
}

void configure(Machine &m, int port, Word id) {
    if (id <= loopback) m.attach(port, id == loopback);
    else if (id == sampler) m.installSampler(port);
    else if (id==Machine::FuryDrive+1) {
        m.installCard(port,Machine::FuryDrive);
        m.drives[port].model=2;
    } else m.installCard(port, id);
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

// Disk images on the FAT boot partition. Runs on the saver's worker thread.
class CardStorage final : public Storage {
public:
    // test_fail_saves = N makes the next N writes fail after writing part of
    // the data, like an SD card that errors mid-save.
    std::atomic<int> failNext{0};

    bool update(const std::string &path, const Image &image,
                const std::vector<std::pair<size_t, size_t>> &ranges, std::string &error) override {
        int fd = ::open(path.c_str(), O_WRONLY | O_CLOEXEC);
        if (fd < 0) return fail(error, "open");
        bool inject = takeFailure();
        for (size_t i = 0; i < ranges.size(); ++i) {
            auto [at, size] = ranges[i];
            if (inject && i == ranges.size() / 2) {
                close(fd);
                error = "simulated SD card write failure (test_fail_saves)";
                return false;
            }
            size_t done = 0;
            while (done < size) {
                auto n = pwrite(fd, &image[at + done], size - done, off_t(at + done));
                if (n < 0 && errno == EINTR) continue;
                if (n <= 0) {
                    fail(error, "write");
                    close(fd);
                    return false;
                }
                done += size_t(n);
            }
        }
        if (inject) {
            close(fd);
            error = "simulated SD card write failure (test_fail_saves)";
            return false;
        }
        if (fsync(fd)) {
            fail(error, "fsync");
            close(fd);
            return false;
        }
        if (close(fd)) return fail(error, "close");
        return true;
    }

    bool replace(const std::string &path, const Image &image, std::string &error) override {
        if (takeFailure()) {
            error = "simulated SD card write failure (test_fail_saves)";
            return false;
        }
        errno = 0;
        if (publish(path, image, true)) return true;
        return fail(error, "replace");
    }

    bool matches(const std::string &path, size_t size) override {
        struct stat st{};
        return !stat(path.c_str(), &st) && S_ISREG(st.st_mode) && size_t(st.st_size) == size;
    }

private:
    bool takeFailure() {
        int n = failNext.load();
        while (n > 0 && !failNext.compare_exchange_weak(n, n - 1)) {
        }
        return n > 0;
    }
    static bool fail(std::string &error, const char *step) {
        error = std::string(step) + ": " + (errno ? std::strerror(errno) : "failed");
        return false;
    }
};

class App {
public:
    int run(bool haveBoot);

private:
    Settings settings;
    UsbDrive usb;
    std::string driveError;
    std::vector<Byte> rom;
    std::unique_ptr<Machine> machine;
    std::unique_ptr<Display> display;
    std::unique_ptr<Presenter> presenter;
    Audio audio;
    Inputs inputs;
    Bluetooth bluetooth;
    unsigned bluetoothSeen = 0; // status version last reflected on screen
    int bluetoothConnected = 0;
    // What each row of the Bluetooth screen does: "" for the search row,
    // "pair:<id>" for a device found in pairing mode, "forget:<address>".
    std::vector<std::string> bluetoothRows;
    CardStorage storage;
    Saver saver{storage, [](const std::string &line) { log("%s", line.c_str()); }};
    std::vector<std::uint16_t> canvas = std::vector<std::uint16_t>(screenW * screenH);

    std::string mountedPath, mountedName;
    bool paused = false, quitting = false;
    int exitCode = PowerOff;
    double dirtySince = 0;
    // A failed save stays pending: retried with backoff, shown on screen, and
    // blocks anything that would drop the disk until it succeeds or the user
    // explicitly discards the changes.
    bool saveFailureShown = false;
    double retryAt = 0, retryDelay = 2;
    std::function<void()> afterSave;
    std::string afterSaveLabel;

    // Input state
    bool ctrl = false, alt = false, leftShift = false, rightShift = false;
    BootOrder bootOrder;
    Setup setup;
    bool defaultsOnly = false;
    bool savePreferences();
    void restoreSlots(Machine &m);
    std::map<int, Word> held;  // physical key -> guest key delivered on press
    std::map<int, bool> eaten; // shortcut keys whose release must stay with the host
    std::uint16_t pads[2]{}, keypad = 0, published[2]{0xffff, 0xffff};
    int pointerX = 0, pointerY = 0, motionX = 0, motionY = 0;
    double motionFracX = 0, motionFracY = 0, mouseSpeed = 0.5;
    // Right-stick pointer: guest pixels a second at full tilt, and the fraction
    // of a pixel carried to the next frame.
    double padPointerSpeed = 600, padFracX = 0, padFracY = 0, padPointerAt = 0;
    unsigned buttons = 0;
    bool pointerChanged = false, keypadJoystick = false, showSpeed = false, logKeys = false;

    // Menus
    enum class Screen { None, Main, Library, Ports, Bluetooth, Settings, Startup, Confirm, SaveFailed } screen = Screen::None;
    Menu menu;
    std::vector<std::string> libraryPaths;
    std::function<void()> confirmed;
    Screen confirmReturn = Screen::None;
    std::string notice;
    double noticeUntil = 0;
    bool bootHint = false; // "Ctrl+O: disk library" until the first key or button
    bool logo = false;     // the FM-16 logo covers FuryOS starting
    double logoUntil = 0;  // until then: set at the first frame
    double logoShown = 0;  // when the display opened with the logo on it

    // Speed meter
    double meterStart = 0;
    int meterFrames = 0, speed = 100;

    void restart(bool monitor = false, bool libraryDisk = false);
    void reboot(bool monitor = false);
    bool flush(bool wait);
    void whenSaved(const std::string &label, std::function<void()> action);
    void showSaveFailed();
    void watchSaves(double t);
    bool saveFailed() const { return !mountedPath.empty() && saver.status().failed; }
    bool mountDisk(const std::string &path, bool writable);
    void ejectNow();
    void launch(const std::string &path);
    void quitToLibrary();
    void blankDisk();
    void runFrame();
    void compose();
    void say(const std::string &text, double seconds = 3) {
        notice = upper(text);
        noticeUntil = now() + seconds;
    }

    void onKey(int code, bool down);
    void onPad(int pad, std::uint16_t bits);
    void sendPads();
    void releaseGuest();
    bool shortcut(int code);

    void open(Screen s);
    void watchBluetooth();
    void menuKey(int code);
    void choose(int index, int direction);
    void confirm(const std::string &question, std::function<void()> action);
    void shutdown(int code) {
        exitCode = code;
        quitting = true;
    }
};

bool App::savePreferences() {
    if (defaultsOnly) { say("using defaults - changes temporary"); return false; }
    try {
        setup.capture(*machine);
        setup.boot=bootOrder;
        setup.keypad=keypadJoystick;
        setup.speed=showSpeed;
        setup.volume=std::clamp(int(settings.number("volume",100)),0,200);
        setup.save(settingsFile);
        return true;
    } catch (const std::exception &e) {
        log("setup save: %s",e.what());
        say("setup not saved - check fm16.txt");
        return false;
    }
}

void App::restoreSlots(Machine &m) {
    setup.install(m);
    for (int k=0;k<ports;++k) {
        auto &slot=setup.slots[k];
        if (!slot.image || slot.card!=9) continue;
        bool writes=settings.flag("furydrive_writes",false);
        bool restored=false;
        if (settings.number("usb_hd_port",0)==k+1) {
            if (slot.image->path==UsbDrive::image && (!slot.image->writable || writes)) {
                auto result=usb.insert(m,k,slot.image->writable);
                log("startup usb: %s",result.c_str());
                restored=setup.matches(m,k);
                if (!restored && usb.port==k) {
                    m.ejectDrive(k);
                    usb.release();
                }
            }
        } else {
            auto name="LINK"+std::to_string(k+1)+".F256";
            if (slot.image->path==std::filesystem::path(homeDir)/name)
                restored=setup.restore(m,k,writes);
        }
        if (!restored) {
            log("startup link%d unavailable or identity changed",k+1);
            say("link"+std::to_string(k+1)+" empty - check hd and reinsert");
        }
    }
}

void App::reboot(bool monitor) {
    if (!flush(true)) {
        say(driveError.empty() ? "save failed, reboot cancelled" : driveError);
        return;
    }
    restart(monitor);
    paused = false;
    open(Screen::None);
    say("rebooted");
}

void App::restart(bool monitor, bool libraryDisk) {
    auto fresh = std::make_unique<Machine>();
    fresh->load(rom);
    if (machine && !machine->disk.image.empty())
        fresh->mount(std::move(machine->disk.image), machine->disk.writable);
    if (machine) {
        for (int port = 0; port < ports; ++port) {
            if (!machine->attached[port]) continue;
            configure(*fresh, port, deviceAt(*machine, port));
            fresh->drives[port]=std::move(machine->drives[port]);
            fresh->drives[port].sequential=~Addr{};
            auto &card = machine->cards[port];
            if (card.offline) fresh->lineState(port, true);
            fresh->cards[port].printed = std::move(card.printed);
            fresh->cards[port].raster = card.raster;
        }
    }
    if (!machine && !defaultsOnly) restoreSlots(*fresh);
    bool ready = monitor || leftShift || rightShift;
    if (ready || (!libraryDisk && bootOrder.text() != "internal")) bootOrder.apply(*fresh, ready);
    machine = std::move(fresh);
    pointerX = pointerY = 0;
    published[0] = published[1] = 0xffff;
    sendPads();
    audio.clear();
}

// Hand the disk to the saver. With wait, block until it is written and
// report whether everything the guest wrote is now on the card. A failed
// earlier attempt is retried even if the guest has not written since.
bool App::flush(bool wait) {
    driveError.clear();
    for (int k=0;k<ports;++k)
        if (!machine->drives[k].flush()) driveError="furydrive "+std::to_string(k+1)+" flush failed";
    if (mountedPath.empty() || !saver.tracking()) return driveError.empty();
    auto &disk = machine->disk;
    if (disk.dirty || saver.status().failed) {
        saver.submit(disk.image);
        disk.dirty = false;
        dirtySince = 0;
    }
    if (!wait) return true;
    saver.wait();
    return driveError.empty() && saver.status().clean();
}

// Run an action that closes or replaces the mounted disk only once its
// changes are safely on the card. Otherwise ask the user what to do.
void App::whenSaved(const std::string &label, std::function<void()> action) {
    if (flush(true)) {
        action();
        return;
    }
    afterSave = std::move(action);
    afterSaveLabel = label;
    showSaveFailed();
}

void App::showSaveFailed() {
    if (screen == Screen::None) releaseGuest();
    screen = Screen::SaveFailed;
    auto st = saver.status();
    log("save of %s failed before \"%s\": %s", mountedPath.c_str(), afterSaveLabel.c_str(), st.error.c_str());
    menu = Menu{};
    menu.title = "SAVE FAILED";
    auto detail = driveError.empty() ? st.error.substr(0, 56) : driveError;
    menu.message = upper("sd card: " + detail);
    menu.items = {"RETRY SAVE", "GO BACK (CHANGES KEPT IN MEMORY)", upper(afterSaveLabel + " without saving")};
    menu.footer = "ENTER SELECT   ESC BACK";
}

// Retry failed saves in the background, with backoff, and say when they recover.
void App::watchSaves(double t) {
    if (mountedPath.empty()) return;
    auto st = saver.status();
    if (st.failed && !st.busy) {
        if (!saveFailureShown) {
            saveFailureShown = true;
            retryDelay = 2;
            retryAt = t + retryDelay;
            say("sd card write failed; retrying");
        } else if (t >= retryAt && !machine->disk.busy) {
            flush(false);
            retryDelay = std::min(retryDelay * 2, 60.0);
            retryAt = t + retryDelay;
        }
    } else if (saveFailureShown && st.clean() && !machine->disk.dirty) {
        saveFailureShown = false;
        log("save recovered");
        say("saved");
    }
}

// Mount without saving the previous disk: callers go through whenSaved.
bool App::mountDisk(const std::string &path, bool writable) {
    auto image = readFile(path, diskBytes);
    if (image.size() != diskBytes) {
        say("cannot read " + path.substr(path.rfind('/') + 1));
        return false;
    }
    auto baseline = writable ? image : Image{};
    if (!machine->mount(std::move(image), writable)) {
        say("cannot mount " + path.substr(path.rfind('/') + 1));
        return false;
    }
    saver.begin(writable ? path : "", baseline);
    saveFailureShown = false;
    mountedPath = writable ? path : "";
    mountedName = path.substr(path.rfind('/') + 1);
    log("mounted %s %s", path.c_str(), writable ? "writable" : "read-only");
    return true;
}

// Drop the disk without saving: callers go through whenSaved, or mean to discard.
void App::ejectNow() {
    machine->eject();
    mountedPath.clear();
    mountedName.clear();
    saver.begin("", {});
    saveFailureShown = false;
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
    if (path.empty()) ejectNow();
    else if (!mountDisk(target, writable)) return;
    // Picking a library disk overrides the order for this launch only.
    restart(path.empty(), true);
    paused = false;
}

// Save and close the running program, then pick another disk. FuryOS restarts
// with no disk behind the library, so Esc there leaves a clean machine.
void App::quitToLibrary() {
    whenSaved("quit", [this] {
        auto left = mountedName;
        ejectNow();
        restart(true);
        paused = false;
        if (!left.empty()) log("quit %s to library", left.c_str());
        open(Screen::Library);
        // Keep the cursor on the disk just closed.
        for (size_t i = 0; i < libraryPaths.size(); ++i) {
            auto &path = libraryPaths[i];
            if (!left.empty() && path.size() > left.size() &&
                path.compare(path.size() - left.size() - 1, std::string::npos, "/" + left) == 0)
                menu.selected = int(i);
        }
    });
}

void App::blankDisk() {
    whenSaved("new blank disk", [this] {
        for (int n = 1; n < 1000; ++n) {
            auto path = std::string(savesDir) + "/Blank" + std::to_string(n) + ".f32";
            if (exists(path)) continue;
            std::vector<Byte> image(diskBytes);
            std::copy_n(emptyDiskPrefix, sizeof emptyDiskPrefix, image.begin());
            if (publish(path, image, false) && mountDisk(path, true)) say("mounted Blank" + std::to_string(n));
            else say("cannot create Blank" + std::to_string(n));
            return;
        }
    });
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
    if (code == KEY_COMPOSE || code == KEY_MENU) {
        open(Screen::Main);
        return true;
    }
    if (ctrl && alt && code == KEY_DELETE) {
        confirm("restart the raspberry pi?", [this] { whenSaved("restart", [this] { shutdown(Reboot); }); });
        return true;
    }
    if (!ctrl) return false;
    switch (code) {
    case KEY_O: open(Screen::Library); return true;
    case KEY_Q: quitToLibrary(); return true;
    case KEY_R: reboot(); return true;
    case KEY_E: whenSaved("unmount", [this] { ejectNow(); say("disk unmounted"); }); return true;
    case KEY_N: blankDisk(); return true;
    case KEY_P: paused = !paused; say(paused ? "paused" : "running"); return true;
    }
    return false;
}

void App::onKey(int code, bool down) {
    if (logKeys) log("key %d %s", code, down ? "down" : "up");
    if (code == KEY_LEFTSHIFT) leftShift = down;
    if (code == KEY_RIGHTSHIFT) rightShift = down;
    if (code == KEY_LEFTCTRL || code == KEY_RIGHTCTRL) ctrl = down;
    if (code == KEY_LEFTALT || code == KEY_RIGHTALT) alt = down;
    // A shortcut's release belongs to the host even if a menu opened meanwhile.
    if (!down && eaten.erase(code)) return;
    if (down) bootHint = false;
    if (down && code == KEY_POWER) {
        // The power button works from any screen. Pressed again on the save
        // failure screen, it powers off without the unsaved changes.
        if (screen == Screen::SaveFailed) {
            log("power button: shutting down with unsaved changes");
            shutdown(PowerOff);
        } else {
            whenSaved("shut down", [this] { shutdown(PowerOff); });
        }
        eaten[code] = true;
        return;
    }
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
    if (pressed) bootHint = false;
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
                      "bluetooth devices",
                      "settings",
                      "restart raspberry pi",
                      "shut down"};
        menu.footer = "enter select   esc back";
        menu.message = mountedName.empty() ? "no disk"
                       : "disk: " + mountedName + (saveFailed() ? "  (not saved)" : "");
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
            if (card.id==Machine::FuryDrive) {
                auto &d=machine->drives[p];
                label+=!d.type ? " empty" : d.writable ? " rw" : " ro";
                if (d.dirty) label+=" *";
            }
            if (card.offline) label += card.id == Machine::Printer ? "  (no paper)" : "  (offline)";
            auto &saved=setup.slots[p].image;
            if (saved) label+=saved->writable ? " startup rw" : " startup ro";
            menu.items.push_back(label);
        }
        menu.footer = "left right device   r insert/eject   enter startup hd";
        menu.message = "hd saved on insert - enter toggle - w allow writes";
        break;
    case Screen::Bluetooth: {
        auto st = bluetooth.status();
        bluetoothSeen = st.version;
        menu.title = "bluetooth devices";
        bluetoothRows = {""};
        menu.items.push_back(st.searching ? "stop searching" : st.pairing ? "cancel pairing" : "pair a new device");
        // Devices found in pairing mode first: choose one to pair it. A name
        // heard over both kinds of Bluetooth says which is which.
        for (auto &f : st.found) {
            bool twin = std::count_if(st.found.begin(), st.found.end(), [&](auto &o) { return o.name == f.name; }) > 1;
            menu.items.push_back("pair " + f.name + "  (" + f.kind + (twin ? (f.classic ? " classic" : " le") : "") + ")");
            bluetoothRows.push_back("pair:" + f.id);
        }
        for (auto &c : st.controllers) {
            menu.items.push_back(c.name + (c.connected ? "  (connected)" : "  (not connected)"));
            bluetoothRows.push_back("forget:" + c.address);
        }
        menu.footer = st.found.empty() && st.controllers.empty() ? "enter select   esc back"
                      : st.found.empty()                         ? "enter select or forget   esc back"
                                                                 : "enter pair or forget   esc back";
        menu.message = !settings.flag("bluetooth", true) ? "bluetooth is off in fm16/fm16.txt"
                       : st.message.empty()                ? "starting"
                                                           : st.message;
        break;
    }
    case Screen::Settings: {
        menu.title = "settings";
        char volume[32];
        snprintf(volume, sizeof volume, "volume: %d", int(settings.number("volume", 100)));
        menu.items = {volume, std::string("show speed: ") + (showSpeed ? "on" : "off"),
                      std::string("keypad joystick 2: ") + (keypadJoystick ? "on" : "off"),
                      "startup order", "reset saved setup", "audio: " + audio.description, "video: " + display->description};
        menu.footer = "left right change   esc back";
        menu.message = "edit fm16/fm16.txt for more";
        break;
    }
    case Screen::Startup:
        menu.title = "startup order";
        for (int id = 0; id <= ports; ++id) {
            int rank = bootOrder.priority(Byte(id));
            std::string device = id ? "furylink " + std::to_string(id) + " hd-256" : "internal f32";
            menu.items.push_back((rank ? std::to_string(rank) + ". " : "-  ") + device);
        }
        menu.items.push_back("internal only");
        menu.items.push_back("always start at ready");
        menu.items.push_back("restart to ready once");
        menu.message = bootOrder.text() == "ready" ? "monitor only" : "try numbered drives in order";
        menu.footer = "enter toggle   right try first   esc back";
        break;
    case Screen::Confirm:
    case Screen::SaveFailed:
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
    case KEY_W:
        if (screen == Screen::Ports && machine->drives[menu.selected].type==2 &&
            machine->drives[menu.selected].writable && settings.flag("furydrive_writes",false)) {
            confirm("allow startup hd writes?",[this,k=menu.selected] {
                auto &binding=setup.slots[k].image;
                auto previous=binding;
                try {
                    setup.remember(*machine,k,true);
                    if (!savePreferences()) binding=previous;
                } catch (const std::exception &) { say("cannot verify startup hd"); }
                open(Screen::Ports);
                menu.selected=k;
            });
        }
        break;
    case KEY_R:
        if (screen == Screen::Library && menu.selected < int(libraryPaths.size())) {
            auto path = libraryPaths[menu.selected];
            if (path.rfind(disksDir, 0)) break;
            auto save = std::string(savesDir) + path.substr(path.rfind('/'));
            if (!exists(save)) break;
            confirm("erase saved progress for " + path.substr(path.rfind('/') + 1) + "?", [this, save] {
                if (save == mountedPath) ejectNow(); // erasing: nothing to keep
                unlink(save.c_str());
                sync();
                say("save erased");
                open(Screen::Library);
            });
        } else if (screen == Screen::Ports) {
            int k=menu.selected;
            auto &d=machine->drives[k];
            if (machine->cards[k].id==Machine::FuryDrive) {
                bool writable=settings.flag("furydrive_writes",false);
                auto before=d.type;
                if (d.type) {
                    if (!machine->ejectDrive(k)) say("busy or flush failed");
                    else if (usb.port==k && !usb.release()) say("usb unmount failed");
                    else say("ejected");
                } else if (d.model==2 && settings.number("usb_hd_port",0)==k+1) {
                    say(usb.insert(*machine,k,writable));
                } else {
                    auto name="LINK"+std::to_string(k+1)+(d.model==2 ? ".F256" : ".F32");
                    auto path=std::filesystem::path(homeDir)/name;
                    if (!machine->mountDrive(k,path,writable)) say("check FM16/"+name);
                }
                if (!defaultsOnly && before!=d.type) {
                    try {
                        setup.saveAttachment(settingsFile,*machine,k);
                    } catch (const std::exception &e) {
                        log("hd attachment: %s",e.what());
                        say("startup hd unchanged - check image and fm16.txt");
                    }
                }
            } else machine->lineState(k,!machine->cards[k].offline);
            int keep = menu.selected;
            open(Screen::Ports);
            menu.selected = keep;
        }
        break;
    case KEY_ESC: case KEY_BACKSPACE:
        if (screen == Screen::Main || screen == Screen::SaveFailed) {
            afterSave = nullptr;
            open(Screen::None);
        }
        else if (screen == Screen::Startup) open(Screen::Settings);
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
        case 3: reboot(); break;
        case 4:
            open(Screen::None);
            whenSaved("unmount", [this] { ejectNow(); say("disk unmounted"); });
            break;
        case 5: open(Screen::None); blankDisk(); break;
        case 6: paused = !paused; open(Screen::None); break;
        case 7: open(Screen::Ports); break;
        case 8: open(Screen::Bluetooth); break;
        case 9: open(Screen::Settings); break;
        case 10:
            confirm("restart the raspberry pi?", [this] { whenSaved("restart", [this] { shutdown(Reboot); }); });
            break;
        case 11:
            confirm("shut down fm-16?", [this] { whenSaved("shut down", [this] { shutdown(PowerOff); }); });
            break;
        }
        break;
    case Screen::Library:
        if (direction || index >= int(libraryPaths.size())) return;
        whenSaved("load another disk", [this, path = libraryPaths[index]] {
            launch(path);
            open(Screen::None);
            say(path.empty() ? "furyos ready" : "loading " + mountedName);
        });
        break;
    case Screen::Ports: {
        auto &binding=setup.slots[index].image;
        if (!direction && (binding || machine->drives[index].type==2)) {
            auto previous=binding;
            try {
                if (binding) binding.reset();
                else setup.remember(*machine,index,false);
                if (!savePreferences()) binding=previous;
            } catch (const std::exception &) { say("cannot verify startup hd"); }
            open(Screen::Ports);
            menu.selected=index;
            return;
        }
        if (machine->drives[index].type) { say("eject first with r"); return; }
        Word id = deviceAt(*machine, index);
        int count = int(std::size(deviceNames));
        id = Word(((id + (direction ? direction : 1)) % count + count) % count);
        configure(*machine, index, id);
        savePreferences();
        open(Screen::Ports);
        menu.selected = index;
        break;
    }
    case Screen::Bluetooth: {
        if (direction) return;
        auto st = bluetooth.status();
        if (index < 0 || index >= int(bluetoothRows.size())) break;
        const std::string row = bluetoothRows[index];
        if (row.empty()) {
            if (st.pairing) bluetooth.cancel();
            else bluetooth.pair();
        } else if (row.rfind("pair:", 0) == 0) {
            bluetooth.pairWith(row.substr(5));
        } else if (row.rfind("forget:", 0) == 0) {
            auto address = row.substr(7);
            auto c = std::find_if(st.controllers.begin(), st.controllers.end(),
                                  [&](auto &x) { return x.address == address; });
            if (c == st.controllers.end()) break;
            confirm("forget " + c->name + "? pair it again to use it", [this, address] {
                bluetooth.forget(address);
                open(Screen::Bluetooth);
            });
        }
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
        } else if (index == 3) {
            open(Screen::Startup);
            return;
        } else if (index == 4) {
            confirm("reset saved setup for next boot?", [this] {
                try {
                    Setup::reset(settingsFile);
                    setup=Setup{};
                    say("saved setup reset");
                } catch (const std::exception &) { say("reset failed - check fm16.txt"); }
                open(Screen::Settings);
            });
            return;
        } else {
            return;
        }
        savePreferences();
        open(Screen::Settings);
        menu.selected = index;
        break;
    }
    case Screen::Startup:
        if (index <= ports) {
            if (direction > 0) bootOrder.first(Byte(index));
            else if (!direction) bootOrder.toggle(Byte(index));
        } else if (!direction) {
            if (index == 5) bootOrder = BootOrder{};
            if (index == 6) bootOrder = BootOrder::parse("ready");
            if (index == 7) { reboot(true); return; }
        }
        savePreferences();
        open(Screen::Startup);
        menu.selected = index;
        break;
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
    case Screen::SaveFailed: {
        if (direction) return;
        auto action = std::move(afterSave);
        auto label = afterSaveLabel;
        afterSave = nullptr;
        open(Screen::None);
        if (index == 0 && action) {
            whenSaved(label, std::move(action)); // shows this screen again if it fails
            if (screen == Screen::None) say("saved");
        } else if (index == 2 && action) {
            log("user chose to %s without saving %s", label.c_str(), mountedPath.c_str());
            action();
        }
        break;
    }
    case Screen::None:
        break;
    }
}

// Keep the Bluetooth screen live, and say when a device comes or goes.
void App::watchBluetooth() {
    auto st = bluetooth.status();
    if (st.version == bluetoothSeen) return;
    int connected = 0;
    std::string name;
    for (auto &c : st.controllers)
        if (c.connected) {
            ++connected;
            name = c.name;
        }
    if (screen == Screen::Bluetooth) {
        // Rows come and go as devices are found and paired: keep the
        // highlight on the same row, not the same position.
        std::string keep = menu.selected < int(bluetoothRows.size()) ? bluetoothRows[menu.selected] : "";
        int fallback = menu.selected;
        open(Screen::Bluetooth);
        auto it = std::find(bluetoothRows.begin(), bluetoothRows.end(), keep);
        menu.selected = it != bluetoothRows.end() ? int(it - bluetoothRows.begin())
                                                  : std::min(fallback, int(menu.items.size()) - 1);
    } else {
        bluetoothSeen = st.version;
        if (connected > bluetoothConnected) say(name + " connected");
        else if (connected < bluetoothConnected) say("bluetooth device disconnected");
    }
    bluetoothConnected = connected;
}

void App::compose() {
    // At least 1.5 s from the first frame, however long setup took, and 3.5 s
    // from the display opening: a television takes seconds to settle on the
    // mode the display driver sets, and would show black meanwhile.
    if (logo && !logoUntil) logoUntil = std::max(now() + 1.5, logoShown + 3.5);
    if (logo && now() < logoUntil && screen == Screen::None) {
        drawLogo(canvas.data());
        return;
    }
    logo = false;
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
    if (saveFailed()) {
        std::string s = "NOT SAVED";
        int y = showSpeed ? 14 : 0;
        c.fill(screenW - Canvas::width(s) - 8, y, Canvas::width(s) + 8, 14, color::navy);
        c.text(screenW - Canvas::width(s) - 4, y + 4, s, color::amber);
    }
    if (bootHint && screen == Screen::None && now() >= noticeUntil) {
        std::string hint = "PRESS CTRL-O FOR THE DISK LIBRARY"; // the ROM font has no +
        int w = Canvas::width(hint) + 16;
        c.fill((screenW - w) / 2, screenH - 22, w, 16, color::navy);
        c.text((screenW - w) / 2 + 8, screenH - 18, hint, color::sky);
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
    defaultsOnly = !haveBoot || settings.flag("start_with_defaults",false);
    if (!defaultsOnly) {
        setup.keypad=keypadJoystick;
        setup.speed=showSpeed;
        setup.volume=std::clamp(int(settings.number("volume",100)),0,200);
        try {
            setup=Setup::load(settingsFile,setup);
            bootOrder=setup.boot;
            keypadJoystick=setup.keypad;
            showSpeed=setup.speed;
            settings.values["volume"]=std::to_string(setup.volume);
        } catch (const std::exception &e) {
            defaultsOnly=true;
            log("setup: %s",e.what());
            say("invalid setup - using defaults");
        }
    }
    logKeys = settings.flag("log_keys", false);
    storage.failNext = int(settings.number("test_fail_saves", 0));

    rom = readFile(std::string(homeDir) + "/furyos.bin", 32768); // optional override
    if (rom.empty()) rom = readFile("/fm16/furyos.bin", 32768);
    if (rom.empty()) {
        log("cannot load the FuryOS ROM");
        return Failure;
    }
    // Determinism suite (pi/tests/determinism.suite): the same lines as
    // pi/tools/selftest.cpp prints on a desktop. "yes" means quick.
    if (auto tier = settings.text("selftest", "no"); tier == "yes" || tier == "quick" || tier == "full") {
        if (tier == "yes") tier = "quick";
        auto selftestDir = std::string(homeDir) + "/Selftest";
        auto load = [&](const std::string &name) -> std::vector<Byte> {
            if (name == "furyos.bin") return rom;
            auto base = name.substr(name.rfind('/') + 1);
            for (auto dir : {selftestDir, std::string(disksDir)}) {
                auto bytes = readFile(dir + "/" + base, 64 * 1024 * 1024);
                if (!bytes.empty()) return bytes;
            }
            return {};
        };
        try {
            auto text = readFile(selftestDir + "/determinism.suite", 1 << 20);
            auto suite = parseSuite(std::string(text.begin(), text.end()));
            log("selftest: %s tier", tier.c_str());
            for (auto &s : suite) {
                if (tier == "quick" && s.tier != "quick") continue;
                double started = now();
                for (auto &c : runScenario(s, load)) log("%s", selftestLine(s.name, c).c_str());
                log("selftest %s took %.1f s", s.name.c_str(), now() - started);
            }
        } catch (const std::exception &e) {
            log("selftest failed: %s", e.what());
        }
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
    if ((logo = settings.flag("logo", true))) { // at once, while the machine is set up
        drawLogo(canvas.data());
        presenter->submit(canvas.data());
        logoShown = now();
    }
    audio.start(settings.text("audio", "auto"), settings.number("volume", 100));
    inputs.padMouse = settings.flag("pad_mouse", true);
    inputs.start();
    if (settings.flag("bluetooth", true)) bluetooth.start(std::string(homeDir) + "/bluetooth.txt");
    restart(settings.text("autoboot","none")=="library");

    if (!haveBoot) say("no fm16 folder on the sd card");
    // Like the desktop apps, start at the FuryOS READY prompt with no disk.
    auto autoboot = settings.text("autoboot", "none");
    if (autoboot == "library") {
        open(Screen::Library);
    } else if (autoboot != "none" && exists(std::string(disksDir) + "/" + autoboot)) {
        launch(std::string(disksDir) + "/" + autoboot);
    } else {
        if (autoboot != "none") log("autoboot disk %s not found", autoboot.c_str());
        bootHint = haveBoot;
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
        // A controller's right stick moves the pointer for as long as it is held.
        double padX, padY, padNow = now();
        if (inputs.padPointer(padX, padY) && screen == Screen::None) {
            double dt = std::min(padNow - padPointerAt, 0.05);
            padFracX += padX * padPointerSpeed * dt;
            padFracY += padY * padPointerSpeed * dt;
            int mx = int(padFracX), my = int(padFracY);
            padFracX -= mx;
            padFracY -= my;
            if (mx || my) {
                int x = std::clamp(pointerX + motionX + mx, 0, screenW - 1);
                int y = std::clamp(pointerY + motionY + my, 0, screenH - 1);
                motionX = x - pointerX;
                motionY = y - pointerY;
                pointerChanged = true;
            }
        } else {
            padFracX = padFracY = 0;
        }
        padPointerAt = padNow;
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
            auto notice=usb.poll(*machine);
            if (!notice.empty()) say(notice);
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
        watchSaves(t);
        watchBluetooth();
        compose();
        presenter->submit(canvas.data());
    }
    log("shutting down");
    // Interactive shutdowns already saved or chose to discard. A signal from
    // init (or a discard) still gets a few more attempts.
    bool saved = false;
    for (int attempt = 0; attempt < 3 && !(saved = flush(true)); ++attempt) sleep(1);
    if (usb.port>=0 && (!machine->ejectDrive(usb.port) || !usb.release())) saved=false;
    if (usb.lost) saved=false;
    if (!saved) log("shutting down with unsaved changes to %s: %s", mountedPath.c_str(),
                    saver.status().error.c_str());
    presenter.reset();
    audio.stop();
    inputs.release();
    // Leave a goodbye frame up while init powers off. Only claim it is safe
    // when every change reached the card.
    std::fill(canvas.begin(), canvas.end(), color::navy);
    Canvas c{canvas.data()};
    auto center = [&](const std::string &text, int y, std::uint16_t color, int scale) {
        c.text((screenW - Canvas::width(text, scale)) / 2, y, text, color, scale);
    };
    if (saved) {
        center(exitCode == Reboot ? "RESTARTING" : "IT IS NOW SAFE TO UNPLUG", 190, color::amber, 2);
    } else {
        center("PROGRESS NOT SAVED", 170, color::amber, 2);
        center(upper("the sd card could not save " + mountedName), 200, color::paper, 1);
        center("SEE FM16/LOGS/FM16.LOG ON THE CARD", 216, color::paper, 1);
    }
    display->present(canvas.data());
    if (!saved) sleep(10); // leave time to read it before the power goes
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
