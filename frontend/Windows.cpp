#define NOMINMAX
#define UNICODE
#include "machine.hpp"
#include "setup.hpp"
#include "empty_disk.hpp"
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>

namespace {
using namespace fm;
namespace fs = std::filesystem;
std::unique_ptr<Machine> machine;
std::vector<Byte> rom;
int pointerX, pointerY;
enum Command { Open = 1, Restart, Eject, Pause, Writable, Blank, RestartReady, InternalOnly, MonitorOnly, ResetSetup, ToggleDiskWrites };
constexpr int bootToggle = 20, bootFirst = 30;
BootOrder bootOrder;
HMENU bootMenu;
Setup setup;
fs::path setupFile;
bool defaultsOnly;

void setupError(const std::exception &e) {
    MessageBoxA(nullptr,e.what(),"FM-16 settings",MB_ICONERROR);
}
bool savePreferences() {
    if (setupFile.empty()) return true; // Isolated smoke session.
    if (defaultsOnly) {
        MessageBoxW(nullptr,L"Using defaults. Changes are temporary until reset or normal relaunch.",L"FM-16",MB_ICONINFORMATION);
        return false;
    }
    try {
        setup.capture(*machine);
        setup.boot = bootOrder;
        setup.save(setupFile);
        return true;
    } catch (const std::exception &e) { setupError(e); return false; }
}
fs::path mounted;
bool paused;

// Device choices match FuryLink IDs. Zero is the host's empty slot.
constexpr int ports = 4;
constexpr Word loopback = 1, sampler = 2, hdDrive = Machine::FuryDrive + 1, toggleLine = hdDrive + 1, insertDrive = toggleLine + 1, writeDrive = insertDrive + 1, ejectDrive = writeDrive + 1, rememberHD = ejectDrive + 1, rememberRW = rememberHD + 1, forgetHD = rememberRW + 1, toggleDriveWrites = forgetHD + 1;
constexpr const wchar_t *devices[] = {
    L"Empty", L"Loopback", L"Mono Sampler (440 Hz tone)", L"Serial Modem",
    L"Printer", L"Scanner", L"Camera", L"Ethernet", L"FuryDrive F32", L"FuryDrive HD-256"
};
static_assert(std::size(devices) == toggleLine);
constexpr int hardwareBase = 100, commandsPerPort = toggleDriveWrites + 1;
constexpr int commandFor(int port, Word action) {
    return hardwareBase + port * commandsPerPort + action;
}

Word deviceAt(int port) {
    if (!machine->attached[port]) return 0;
    if (machine->samplers[port].installed) return sampler;
    auto id = machine->cards[port].id;
    if (id==Machine::FuryDrive && machine->drives[port].model==2) return hdDrive;
    return id ? id : loopback;
}

void configure(Machine &m, int port, Word id) {
    if (id <= loopback) m.attach(port, id == loopback);
    else if (id == sampler) m.installSampler(port);
    else if (id==hdDrive) {
        m.installCard(port,Machine::FuryDrive);
        m.drives[port].model=2;
    } else m.installCard(port, id);
}

HMENU hardware;
void refreshPort(int port) {
    auto id = deviceAt(port);
    const auto &card = machine->cards[port];
    auto label = L"FuryLink &" + std::to_wstring(port + 1) + L"  -  " + devices[id];
    const auto &drive=machine->drives[port];
    if (card.id==Machine::FuryDrive) {
        label+=drive.type ? L" - "+drive.path.filename().wstring() : L" (empty)";
        if (drive.type) label+=drive.writable ? L" (writable)" : L" (read only)";
        if (drive.dirty) label+=L" *";
    }
    if (card.offline) label += card.id == Machine::Printer ? L" (no paper)" : L" (offline)";
    MENUITEMINFOW item{sizeof item};
    item.fMask = MIIM_STRING;
    item.dwTypeData = label.data();
    SetMenuItemInfoW(hardware, port, TRUE, &item);
    auto menu = GetSubMenu(hardware, port);
    CheckMenuRadioItem(menu, commandFor(port, 0), commandFor(port, hdDrive),
                       commandFor(port, id), MF_BYCOMMAND);
    auto action = card.id == Machine::Printer ? (card.offline ? L"Load Paper" : L"Remove Paper")
                                             : (card.offline ? L"Reconnect" : L"Disconnect");
    for (auto item:{insertDrive,writeDrive,ejectDrive}) {
        bool enable=card.id==Machine::FuryDrive && (item==ejectDrive ? drive.type && !card.active : !drive.type);
        EnableMenuItem(menu,commandFor(port,item),MF_BYCOMMAND | (enable ? MF_ENABLED : MF_GRAYED));
    }
    auto access = commandFor(port, toggleDriveWrites);
    ModifyMenuW(menu, access, MF_BYCOMMAND | MF_STRING |
                (canChangeWriteAccess(*machine, port + 1) ? MF_ENABLED : MF_GRAYED),
                access, drive.writable ? L"Make Image Read-Only" : L"Make Image Writable");
    for (auto action : {rememberHD,rememberRW}) {
        bool enable = !defaultsOnly && drive.type == 2 && !card.active && (action==rememberHD || drive.writable);
        EnableMenuItem(menu,commandFor(port,action),MF_BYCOMMAND | (enable ? MF_ENABLED : MF_GRAYED));
    }
    auto &saved = setup.slots[port].image;
    auto forget = commandFor(port,forgetHD);
    std::wstring title = L"Forget Startup HD";
    if (saved) title += L" - " + saved->path.filename().wstring() + (saved->writable ? L" (writable)" : L" (read only)");
    ModifyMenuW(menu,forget,MF_BYCOMMAND | MF_STRING | (saved ? MF_ENABLED : MF_GRAYED),forget,title.c_str());
    int line = commandFor(port, toggleLine);
    ModifyMenuW(menu, line, MF_BYCOMMAND | MF_STRING | (card.id && card.id!=Machine::FuryDrive ? MF_ENABLED : MF_GRAYED), line, action);
}

std::wstring bootDevice(int id) {
    return id ? L"FuryLink " + std::to_wstring(id) + L" HD-256" : L"Internal F32";
}

void refreshStartup() {
    for (int id = 0; id <= ports; ++id) {
        int rank = bootOrder.priority(Byte(id));
        auto title = bootDevice(id);
        if (rank) title = std::to_wstring(rank) + L". " + title;
        ModifyMenuW(bootMenu, bootToggle + id, MF_BYCOMMAND | MF_STRING |
                    (rank ? MF_CHECKED : MF_UNCHECKED), bootToggle + id, title.c_str());
    }
    CheckMenuItem(bootMenu, InternalOnly, bootOrder.text() == "internal" ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(bootMenu, MonitorOnly, bootOrder.text() == "ready" ? MF_CHECKED : MF_UNCHECKED);
}

void addHardwareMenu(HMENU bar) {
    hardware = CreatePopupMenu();
    for (int port = 0; port < ports; ++port) {
        auto menu = CreatePopupMenu();
        AppendMenuW(menu, MF_STRING, commandFor(port, 0), L"Uninstall Hardware");
        for (Word id = 1; id <= hdDrive; ++id)
            AppendMenuW(menu, MF_STRING, commandFor(port, id), devices[id]);
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, commandFor(port, toggleLine), L"Disconnect");
        AppendMenuW(menu, MF_STRING, commandFor(port, insertDrive), L"Insert Image (Read Only)...");
        AppendMenuW(menu, MF_STRING, commandFor(port, writeDrive), L"Insert Writable Image...");
        AppendMenuW(menu, MF_STRING, commandFor(port, toggleDriveWrites), L"Make Image Writable");
        AppendMenuW(menu, MF_STRING, commandFor(port, ejectDrive), L"Eject Image");
        AppendMenuW(menu, MF_STRING, commandFor(port, rememberHD), L"Remember HD at Startup (Read Only)");
        AppendMenuW(menu, MF_STRING, commandFor(port, rememberRW), L"Remember HD with Write Access...");
        AppendMenuW(menu, MF_STRING, commandFor(port, forgetHD), L"Forget Startup HD");
        AppendMenuW(hardware, MF_POPUP, UINT_PTR(menu), L"FuryLink");
        refreshPort(port);
    }
    bootMenu = CreatePopupMenu();
    auto first = CreatePopupMenu();
    for (int id = 0; id <= ports; ++id) {
        AppendMenuW(bootMenu, MF_STRING, bootToggle + id, bootDevice(id).c_str());
        AppendMenuW(first, MF_STRING, bootFirst + id, bootDevice(id).c_str());
    }
    AppendMenuW(bootMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(bootMenu, MF_POPUP, UINT_PTR(first), L"Try First");
    AppendMenuW(bootMenu, MF_STRING, InternalOnly, L"Internal Only");
    AppendMenuW(bootMenu, MF_STRING, MonitorOnly, L"Always Start at READY");
    AppendMenuW(bootMenu, MF_STRING, RestartReady, L"Restart to READY Once");
    refreshStartup();
    AppendMenuW(hardware, MF_POPUP, UINT_PTR(bootMenu), L"Startup Order");
    AppendMenuW(hardware, MF_STRING, ResetSetup, L"Reset Saved Setup...");
    AppendMenuW(bar, MF_POPUP, UINT_PTR(hardware), L"&Hardware");
}

void saveAttachment(int port) {
    if (defaultsOnly || setupFile.empty()) return;
    try {
        setup.saveAttachment(setupFile,*machine,port);
    } catch (const std::exception &e) {
        MessageBoxA(nullptr,e.what(),"HD startup settings unchanged",MB_ICONERROR);
    }
}

void hardwareCommand(int index) {
    int port = index / commandsPerPort;
    Word action = Word(index % commandsPerPort);
    auto &d=machine->drives[port];
    if (action==rememberHD || action==rememberRW || action==forgetHD) {
        if (action==rememberRW && MessageBoxW(nullptr,L"Allow the guest to write directly to this HD on future launches?",
            L"Remember working image",MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION)!=IDYES) return;
        auto &image = setup.slots[port].image;
        auto old = image;
        try {
            if (action==forgetHD) image.reset();
            else setup.remember(*machine,port,action==rememberRW);
            if (!savePreferences()) image=old;
        } catch (const std::exception &e) { setupError(e); }
    } else if (action==toggleDriveWrites) {
        if (!setWriteAccess(*machine, port + 1, !d.writable))
            MessageBoxW(nullptr, L"Access unchanged. Check the image and write permissions.", L"FuryDrive", MB_ICONERROR);
    } else if (action==ejectDrive) {
        if (!machine->ejectDrive(port)) MessageBoxW(nullptr,L"Drive empty, busy or flush failed.",L"FuryDrive",MB_ICONERROR);
        else saveAttachment(port);
    } else if (d.type) {
        MessageBoxW(nullptr,L"Eject the mounted image first.",L"FuryDrive",MB_ICONINFORMATION);
    } else if (action==insertDrive || action==writeDrive) {
        if (machine->cards[port].id!=Machine::FuryDrive) return;
        wchar_t name[32768]{};
        OPENFILENAMEW dialog{sizeof dialog};
        dialog.lpstrFile=name;
        dialog.nMaxFile=32768;
        dialog.Flags=OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
        dialog.lpstrFilter=d.model==2 ? L"HD-256\0*.f256\0" : L"F32\0*.f32\0";
        std::error_code ec;
        if (d.model==2 && !defaultsOnly)
            dialog.lpstrTitle=L"Attach HD (reopens read-only unless future writes are approved)";
        if (GetOpenFileNameW(&dialog)) {
            if ((!mounted.empty() && fs::equivalent(mounted,name,ec)) ||
                !machine->mountDrive(port,fs::path(name),action==writeDrive))
                MessageBoxW(nullptr,L"Check image size, access and existing mounts.",L"FuryDrive",MB_ICONERROR);
            else saveAttachment(port);
        }
    } else if (action == toggleLine)
        machine->lineState(port, !machine->cards[port].offline);
    else if (action != deviceAt(port)) {
        configure(*machine, port, action);
        savePreferences();
    }
    refreshPort(port);
}

// Supply one frame of signed 8-bit mono samples without opening a host microphone.
void runFrame() {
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
}

// Keep each buffer alive until the device has finished playing it.
struct Sound {
    HWAVEOUT device{};
    struct Block {
        WAVEHDR header{};
        short data[736]; // alternating 367 and 368 stereo samples per frame
    } blocks[6]{};
    unsigned next{};

    void open() {
        WAVEFORMATEX format{WAVE_FORMAT_PCM, 2, 22050, 88200, 4, 16, 0};
        if (waveOutOpen(&device, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL))
            device = nullptr;
    }
    void play() {
        auto &samples = machine->audio;
        auto &block = blocks[next];
        auto &h = block.header;
        if (device && !(h.dwFlags & WHDR_INQUEUE) && samples.size() <= std::size(block.data)) {
            if (h.dwFlags & WHDR_PREPARED)
                waveOutUnprepareHeader(device, &h, sizeof h);
            std::copy(samples.begin(), samples.end(), block.data);
            h = {};
            h.lpData = reinterpret_cast<char *>(block.data);
            h.dwBufferLength = DWORD(samples.size() * sizeof(short));
            if (!waveOutPrepareHeader(device, &h, sizeof h))
                waveOutWrite(device, &h, sizeof h);
            next = (next + 1) % std::size(blocks);
        }
        samples.clear();
    }
    ~Sound() {
        if (!device) return;
        waveOutReset(device);
        for (auto &b : blocks)
            if (b.header.dwFlags & WHDR_PREPARED)
                waveOutUnprepareHeader(device, &b.header, sizeof b.header);
        waveOutClose(device);
    }
};

std::vector<Byte> readImage(const fs::path &path, size_t limit) {
    std::ifstream stream(path, std::ios::binary | std::ios::ate);
    auto size = stream.tellg();
    if (size <= 0 || size > std::streamoff(limit)) return {};
    std::vector<Byte> bytes(static_cast<size_t>(size));
    stream.seekg(0);
    if (!stream.read(reinterpret_cast<char *>(bytes.data()), size)) return {};
    return bytes;
}

void restart(bool ready = false) {
    auto fresh = std::make_unique<Machine>();
    fresh->load(rom);
    if (machine && !machine->disk.image.empty())
        fresh->mount(std::move(machine->disk.image), machine->disk.writable);
    if (machine) {
        for (int port = 0; port < ports; ++port) {
            if (!machine->attached[port]) continue;
            configure(*fresh, port, deviceAt(port));
            fresh->drives[port]=std::move(machine->drives[port]);
            fresh->drives[port].sequential=~Addr{};
            auto &card = machine->cards[port];
            if (card.offline) fresh->lineState(port, true);
            fresh->cards[port].printed = std::move(card.printed);
            fresh->cards[port].raster = card.raster;
        }
    }
    if (!machine && !defaultsOnly && !setupFile.empty()) {
        auto errors=setup.restoreDesktop(*fresh);
        if (!errors.empty()) MessageBoxA(nullptr,errors.c_str(),"FM-16 startup",MB_ICONWARNING);
    }
    bool shift = GetKeyState(VK_SHIFT) < 0;
    if (ready || shift || bootOrder.text() != "internal") bootOrder.apply(*fresh, ready || shift);
    machine = std::move(fresh);
    pointerX = pointerY = 0;
}

// Publish only complete images. CREATE_NEW also protects a pre-existing
// scratch file, and a new disk never replaces an existing destination.
bool publish(const fs::path &path, const std::vector<Byte> &bytes, bool replace) {
    auto temp = path;
    temp += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
    HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = WriteFile(file, bytes.data(), DWORD(bytes.size()), &written, nullptr) &&
              written == bytes.size() && FlushFileBuffers(file);
    if (CloseHandle(file) && ok &&
        MoveFileExW(temp.c_str(), path.c_str(), replace ? MOVEFILE_REPLACE_EXISTING : 0))
        return true;
    DeleteFileW(temp.c_str());
    return false;
}

bool flushInternal(HWND window) {
    auto &disk = machine->disk;
    if (!disk.dirty) return true;
    if (!publish(mounted, disk.image, true)) {
        if (window)
            MessageBoxW(window, L"Cannot save the disk. It remains mounted. Check free space, "
                                L"permissions and open files, then retry.", L"FM-16", MB_ICONERROR);
        return false;
    }
    disk.dirty = false;
    return true;
}

bool flush(HWND window) {
    for (auto &d:machine->drives)
        if (!d.flush()) {
            if (window) MessageBoxW(window,L"FuryDrive flush failed. Retry before closing.",L"FM-16",MB_ICONERROR);
            return false;
        }
    return flushInternal(window);
}

bool canSaveDisk(const fs::path &path) {
    HANDLE handle = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE | DELETE,
                                FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return false;
    CloseHandle(handle);
    return true;
}

void updateDiskTitle(HWND window) {
    auto title = L"FM-16  |  " + mounted.filename().wstring() +
                 (machine->disk.writable ? L" (writable)" : L" (read-only)");
    SetWindowTextW(window, title.c_str());
}

void toggleDiskAccess(HWND window) {
    if (mounted.empty() || !canChangeWriteAccess(*machine, 0)) return;
    bool writable = !machine->disk.writable;
    if (!writable && !flushInternal(window)) return;
    if ((writable && !canSaveDisk(mounted)) || !setWriteAccess(*machine, 0, writable, mounted)) {
        MessageBoxW(window, L"Access unchanged. Check the image and write permissions.", L"FM-16", MB_ICONERROR);
        return;
    }
    updateDiskTitle(window);
}

bool mountDisk(HWND window, const fs::path &path, Command mode) {
    for (auto &d:machine->drives) {
        std::error_code ec;
        if (d.file && fs::equivalent(d.path,path,ec)) return false;
    }
    // Flush before reading, including when reopening the same file.
    if (!flush(window)) return false;
    std::vector<Byte> image;
    if (mode == Blank) {
        image.resize(diskBytes);
        std::copy_n(emptyDiskPrefix, sizeof emptyDiskPrefix, image.begin());
        if (!publish(path, image, false)) return false;
    } else {
        if (mode == Writable && !canSaveDisk(path)) return false;
        image = readImage(path, diskBytes);
    }
    if (!machine->mount(std::move(image), mode != Open)) return false;
    mounted = path;
    updateDiskTitle(window);
    return true;
}

bool draw(HWND window, HDC dc) {
    struct Bitmap {
        BITMAPINFOHEADER header;
        DWORD masks[3];
    } bitmap{{sizeof(BITMAPINFOHEADER), 640, -400, 1, 16, BI_BITFIELDS}, {0xf800, 0x07e0, 0x001f}};
    RECT r;
    GetClientRect(window, &r);
    return StretchDIBits(dc, 0, 0, r.right, r.bottom, 0, 0, 640, 400, machine->video.frame.data(),
                         reinterpret_cast<BITMAPINFO *>(&bitmap), DIB_RGB_COLORS, SRCCOPY) > 0;
}

Word translate(WPARAM key) {
    if (key >= VK_F1 && key <= VK_F12) return Word(314 + key - VK_F1);
    switch (key) {
    case VK_RIGHT: return 335;
    case VK_LEFT: return 336;
    case VK_DOWN: return 337;
    case VK_UP: return 338;
    case VK_CONTROL: return 480;
    case VK_SHIFT: return 481;
    case VK_BACK: case VK_TAB: case VK_RETURN: case VK_ESCAPE: return Word(key);
    default:
        auto ch = MapVirtualKeyW(UINT(key), MAPVK_VK_TO_CHAR);
        return ch >= 32 && ch < 127 ? Word(ch) : 0;
    }
}

LRESULT CALLBACK procedure(HWND window, UINT msg, WPARAM w, LPARAM l) {
    switch (msg) {
    case WM_INITMENU:
        ModifyMenuW(GetSubMenu(GetMenu(window), 0), ToggleDiskWrites, MF_BYCOMMAND | MF_STRING |
                    (!mounted.empty() && canChangeWriteAccess(*machine, 0) ? MF_ENABLED : MF_GRAYED),
                    ToggleDiskWrites, machine->disk.writable ? L"Make Disk Read-Only" : L"Make Disk Writable");
        refreshStartup();
        for (int k=0;k<ports;k++) refreshPort(k);
        return 0;
    case WM_COMMAND:
        if (LOWORD(w) >= bootToggle && LOWORD(w) <= bootToggle + ports) {
            bootOrder.toggle(Byte(LOWORD(w) - bootToggle));
            savePreferences();
            return 0;
        }
        if (LOWORD(w) >= bootFirst && LOWORD(w) <= bootFirst + ports) {
            bootOrder.first(Byte(LOWORD(w) - bootFirst));
            savePreferences();
            return 0;
        }
        if (LOWORD(w) >= hardwareBase && LOWORD(w) < commandFor(ports, 0)) {
            hardwareCommand(LOWORD(w) - hardwareBase);
            return 0;
        }
        switch (LOWORD(w)) {
        case Open: case Writable: case Blank: {
            auto mode = Command(LOWORD(w));
            wchar_t path[32768]{};
            OPENFILENAMEW dialog{sizeof dialog};
            dialog.hwndOwner = window;
            dialog.lpstrFilter = L"FuryDisk (*.f32)\0*.f32\0";
            dialog.lpstrFile = path;
            dialog.nMaxFile = std::size(path);
            dialog.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
            dialog.lpstrDefExt = L"f32";
            if (mode == Blank) {
                dialog.lpstrTitle = L"Create and mount a blank FuryDisk";
                dialog.Flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
                if (!GetSaveFileNameW(&dialog)) return 0;
            } else {
                dialog.lpstrTitle = mode == Open ? L"Mount Disk (read-only)" : L"Mount Disk (writable, use a trusted copy)";
                if (!GetOpenFileNameW(&dialog)) return 0;
            }
            if (!mountDisk(window, path, mode)) {
                if (machine->disk.dirty) return 0; // flush already reported the failure
                MessageBoxW(window, mode == Blank ? L"Choose an unused filename in a writable folder."
                                                  : L"Choose an accessible 32 MiB FuryDisk with the requested permissions.",
                            L"FM-16", MB_ICONERROR);
                return 0;
            }
            return 0;
        }
        case ToggleDiskWrites:
            toggleDiskAccess(window);
            return 0;
        case Eject:
            if (!flush(window)) return 0;
            machine->eject();
            mounted.clear();
            SetWindowTextW(window, L"FM-16");
            return 0;
        case Pause:
            paused = !paused;
            CheckMenuItem(GetMenu(window), Pause, paused ? MF_CHECKED : MF_UNCHECKED);
            return 0;
        case ResetSetup:
            if (!setupFile.empty() && MessageBoxW(window,L"Use defaults on next launch? Mounted images remain unchanged.",
                L"Reset saved setup",MB_YESNO | MB_DEFBUTTON2)==IDYES) {
                try {
                    Setup::reset(setupFile);
                    setup=Setup{};
                    defaultsOnly=false;
                } catch (const std::exception &e) { setupError(e); }
            }
            return 0;
        case InternalOnly: bootOrder = BootOrder{}; savePreferences(); return 0;
        case MonitorOnly: bootOrder = BootOrder::parse("ready"); savePreferences(); return 0;
        case RestartReady:
        case Restart:
            if (!flush(window)) return 0;
            restart(LOWORD(w) == RestartReady);
            paused = false;
            CheckMenuItem(GetMenu(window), Pause, MF_UNCHECKED);
            return 0;
        default: return 0;
        }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        auto dc = BeginPaint(window, &ps);
        draw(window, dc);
        EndPaint(window, &ps);
        return 0;
    }
    case WM_KEYDOWN: case WM_KEYUP:
        if (auto key = translate(w)) machine->key(key, msg == WM_KEYDOWN);
        return 0;
    case WM_KILLFOCUS:
        for (Word k = 1; k < 512; ++k) machine->key(k, false);
        machine->mouse(0, 0, 0);
        return 0;
    case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONUP:
    case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_MBUTTONDOWN: case WM_MBUTTONUP: {
        RECT r;
        GetClientRect(window, &r);
        if (!r.right || !r.bottom) return 0;
        int x = std::clamp(int(GET_X_LPARAM(l) * 640 / r.right), 0, 639);
        int y = std::clamp(int(GET_Y_LPARAM(l) * 400 / r.bottom), 0, 399);
        Word buttons = Word((w & 3) | ((w & MK_MBUTTON) ? 4 : 0));
        if (buttons) SetCapture(window);
        else if (GetCapture() == window) ReleaseCapture();
        machine->mouse(x - pointerX, y - pointerY, buttons);
        pointerX = x;
        pointerY = y;
        return 0;
    }
    case WM_QUERYENDSESSION:
        return flush(nullptr);
    case WM_CLOSE:
        if (flush(window)) DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, msg, w, l);
}
// Exercise menu commands and read back the identities visible to guest code.
bool hardwareSmoke(HWND window) {
    auto select = [&](int port, Word id) {
        SendMessageW(window, WM_COMMAND, commandFor(port, id), 0);
    };
    auto detected = [&](int port, Word id) {
        Word actual{};
        auto state = GetMenuState(GetSubMenu(hardware, port), commandFor(port, id), MF_BYCOMMAND);
        return state != UINT(-1) && (state & MF_CHECKED) &&
               machine->peripheral(L0_ID + port * 256, false, actual) &&
               actual == (id ? id : 0xffff);
    };
    auto ticks = machine->ticks;
    for (int i = 0; i < ports; ++i) {
        if (!detected(i, 0)) return false;
        select(i, loopback);
    }
    if (ticks != machine->ticks) return false;
    SendMessageW(window, WM_COMMAND, bootToggle + 2, 0);
    SendMessageW(window, WM_COMMAND, bootFirst + 2, 0);
    SendMessageW(window, WM_COMMAND, RestartReady, 0);
    machine->run(45000000);
    if (machine->fetchedProgram || !machine->cpu[0].blocked || bootOrder.text() != "link2,internal")
        return false;
    // Diagnostics probes all four loopbacks after a real reboot.
    SendMessageW(window, WM_COMMAND, Restart, 0);
    machine->run(48000000);
    if (machine->cpu[0].r[6] != 15 || machine->cpu[0].r[7] != 0x600d) return false;
    SendMessageW(window, WM_COMMAND, InternalOnly, 0);
    constexpr Word mixed[] = {Machine::Modem, Machine::Printer, Machine::Scanner, Machine::Camera};
    for (int i = 0; i < ports; ++i) select(i, mixed[i]);
    select(1, toggleLine);
    SendMessageW(window, WM_COMMAND, Restart, 0);
    for (int i = 0; i < ports; ++i)
        if (!detected(i, mixed[i])) return false;
    if (!machine->cards[1].offline) return false;
    select(1, toggleLine);
    select(2, 0);
    if (machine->cards[1].offline || !detected(2, 0) || !detected(3, Machine::Camera)) return false;
    select(2, Machine::Ethernet);
    select(3, sampler);
    if (!detected(2, Machine::Ethernet) || !detected(3, sampler)) return false;
    Word mode = Machine::Sampler::Monitor;
    if (!machine->peripheral(L3_ID + 10, true, mode)) return false;
    runFrame();
    if (!machine->samplers[3].peak || machine->links[3].empty()) return false;
    for (int i = 0; i < ports; ++i) {
        select(i, 0);
        if (!detected(i, 0)) return false;
    }
    return true;
}

// Use the same mount and menu paths as a player, on disposable media.
bool diskSmoke(HWND window, const fs::path &directory) {
    auto folder = fs::temp_directory_path() / (L"FM16-" + std::to_wstring(GetCurrentProcessId()));
    if (!fs::create_directory(folder)) return false;
    auto blank = folder / L"blank disk.f32";
    auto game = folder / L"Orbit.f32";
    auto check = [&] {
        SendMessageW(window, WM_COMMAND, Restart, 0);
        auto ticks = machine->ticks;
        if (!mountDisk(window, blank, Blank) || machine->ticks != ticks || !machine->disk.writable ||
            mountDisk(window, blank, Blank)) return false;
        SendMessageW(window, WM_COMMAND, ToggleDiskWrites, 0);
        if (machine->disk.writable) return false;
        SendMessageW(window, WM_COMMAND, ToggleDiskWrites, 0);
        if (!machine->disk.writable || machine->ticks != ticks) return false;
        std::vector<Byte> expected(diskBytes);
        std::copy_n(emptyDiskPrefix, sizeof emptyDiskPrefix, expected.begin());
        if (readImage(blank, diskBytes) != expected) return false;
        fs::copy_file(directory / L"Orbit.f32", game);
        if (!mountDisk(window, game, Writable) || machine->ticks != ticks) return false;
        SendMessageW(window, WM_COMMAND, Restart, 0);
        machine->schedule({Input::Motion, 46000000, 244, 200, 1});
        machine->run(49500000);
        if (!machine->disk.dirty || machine->cpu[0].fault) return false;
        auto saved = machine->disk.image;
        if (saved == readImage(game, diskBytes)) return false;
        // A sharing violation must leave the guest's changes available for retry.
        HANDLE lock = CreateFileW(game.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (lock == INVALID_HANDLE_VALUE) return false;
        bool blocked = !flush(nullptr) && machine->disk.dirty;
        CloseHandle(lock);
        if (!blocked) return false;
        SendMessageW(window, WM_COMMAND, Restart, 0);
        if (!machine->disk.writable || machine->disk.dirty || saved != readImage(game, diskBytes)) return false;
        SendMessageW(window, WM_COMMAND, Eject, 0);
        if (!machine->disk.image.empty() || !mountDisk(window, game, Open) ||
            machine->disk.writable || machine->disk.image != saved) return false;
        // Exercise each remaining flush path with a marker in the last sector.
        for (int action : {0, int(Eject), int(WM_CLOSE)}) {
            if (!mountDisk(window, blank, Writable)) return false;
            ++expected.back();
            machine->disk.image.back() = expected.back();
            machine->disk.dirty = true;
            if (!action) {
                if (!mountDisk(window, game, Open)) return false;
            } else if (action == Eject) {
                SendMessageW(window, WM_COMMAND, Eject, 0);
            } else {
                SendMessageW(window, WM_CLOSE, 0, 0);
            }
            if (readImage(blank, diskBytes) != expected) return false;
        }
        return !IsWindow(window);
    };
    bool passed = check();
    fs::remove(blank);
    fs::remove(game);
    fs::remove(folder);
    return passed;
}
} // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR args, int show) {
    std::string command(args);
    command.erase(command.find_last_not_of(" \t") + 1);
    bool smoke = command == "--smoke";
    wchar_t path[32768]{};
    GetModuleFileNameW(nullptr, path, std::size(path));
    auto directory = fs::path(path).parent_path();
    rom = readImage(directory / L"furyos.bin", 32768);
    if (rom.empty()) {
        if (!smoke) MessageBoxW(nullptr, L"Cannot load furyos.bin beside FM-16.exe.", L"FM-16", MB_ICONERROR);
        return 1;
    }
    if (!smoke) {
        defaultsOnly = command == "--defaults" || GetKeyState(VK_MENU) < 0;
        try {
            wchar_t base[32768]{};
            DWORD length=GetEnvironmentVariableW(L"LOCALAPPDATA",base,DWORD(std::size(base)));
            if (!length || length>=std::size(base)) throw std::runtime_error("Local application data is unavailable.");
            setupFile=fs::path(base)/"FM-16"/"setup.txt";
            if (!defaultsOnly) setup=Setup::load(setupFile,{});
            bootOrder=setup.boot;
        } catch (const std::exception &e) { defaultsOnly=true; setupError(e); }
    }
    restart();
    WNDCLASSW cls{};
    cls.hInstance = instance;
    cls.lpfnWndProc = procedure;
    cls.lpszClassName = L"FM16";
    cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassW(&cls)) return 2;
    auto menu = CreateMenu();
    auto disk = CreatePopupMenu();
    AppendMenuW(disk, MF_STRING, Open, L"&Mount Disk...\tCtrl+O");
    AppendMenuW(disk, MF_STRING, Writable, L"Mount Disk (&Writable)...\tCtrl+Shift+O");
    AppendMenuW(disk, MF_STRING, ToggleDiskWrites, L"Make Disk Writable");
    AppendMenuW(disk, MF_STRING, Eject, L"&Unmount Disk\tCtrl+E");
    AppendMenuW(disk, MF_STRING, Blank, L"Mount &Blank Disk...\tCtrl+N");
    AppendMenuW(menu, MF_POPUP, UINT_PTR(disk), L"&Disk");
    addHardwareMenu(menu);
    AppendMenuW(menu, MF_STRING, Restart, L"&Reboot");
    AppendMenuW(menu, MF_STRING, Pause, L"&Pause");
    ACCEL keys[] = {{FVIRTKEY | FCONTROL | FSHIFT, 'O', Writable}, {FVIRTKEY | FCONTROL, 'N', Blank},
                    {FVIRTKEY | FCONTROL, 'O', Open}, {FVIRTKEY | FCONTROL, 'E', Eject},
                    {FVIRTKEY | FCONTROL, 'R', Restart}, {FVIRTKEY | FCONTROL, 'P', Pause}};
    auto shortcuts = CreateAcceleratorTableW(keys, std::size(keys));
    RECT size{0, 0, 960, 600};
    AdjustWindowRect(&size, WS_OVERLAPPEDWINDOW, TRUE);
    auto window = CreateWindowW(cls.lpszClassName, L"FM-16", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                                CW_USEDEFAULT, size.right - size.left, size.bottom - size.top,
                                nullptr, menu, instance, nullptr);
    if (!window) return 3;
    if (smoke) {
        // Inserting at READY must leave the monitor idle until DISKLOAD.
        machine->run(48000000);
        auto ticks = machine->ticks;
        if (!mountDisk(window, directory / L"Diagnostics.f32", Open) || machine->ticks != ticks)
            return 4;
        machine->run(8000000);
        auto &cpu = machine->cpu[0];
        if (cpu.pc < ROM || !cpu.blocked || cpu.r[7] == 0x600d || machine->disk.busy)
            return 9;
        for (char key : std::string("DISKLOAD\r")) {
            SendMessageW(window, WM_KEYDOWN, key, 0);
            SendMessageW(window, WM_KEYUP, key, 0);
        }
        machine->run(12000000);
        auto dc = GetDC(window);
        auto buffer = CreateCompatibleDC(dc);
        auto surface = CreateCompatibleBitmap(dc, 960, 600);
        auto old = SelectObject(buffer, surface);
        bool rendered = old && draw(window, buffer);
        SelectObject(buffer, old);
        DeleteObject(surface);
        DeleteDC(buffer);
        ReleaseDC(window, dc);
        if (!rendered || machine->cpu[0].fault || machine->cpu[1].fault ||
            machine->cpu[0].r[7] != 0x600d) return 5;
        SendMessageW(window, WM_KEYDOWN, 'W', 0);
        if (!machine->down['W']) return 6;
        SendMessageW(window, WM_KEYUP, 'W', 0);
        if (machine->down['W']) return 7;
        if (!hardwareSmoke(window)) return 10;
        return diskSmoke(window, directory) ? 0 : 8;
    }
    ShowWindow(window, show);
    Sound sound;
    sound.open();
    using namespace std::chrono;
    auto next = steady_clock::now();
    for (;;) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) return 0;
            if (!TranslateAcceleratorW(window, shortcuts, &msg))
                DispatchMessageW(&msg);
        }
        auto now = steady_clock::now();
        if (now >= next) {
            next = std::max(next + nanoseconds(16666667), now);
            if (!paused) {
                runFrame();
                sound.play();
                InvalidateRect(window, nullptr, FALSE);
            }
        } else {
            MsgWaitForMultipleObjects(0, nullptr, FALSE, DWORD(ceil<milliseconds>(next - now).count()), QS_ALLINPUT);
        }
    }
}
