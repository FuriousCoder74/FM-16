#define NOMINMAX
#define UNICODE
#include "machine.hpp"
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>

namespace {
using namespace fm;
namespace fs = std::filesystem;
std::unique_ptr<Machine> machine;
std::vector<Byte> rom;
int pointerX, pointerY;
enum Command { Open = 1, Restart, Eject, Pause };
bool paused;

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

void restart() {
    auto fresh = std::make_unique<Machine>();
    fresh->load(rom);
    if (machine && !machine->disk.image.empty())
        fresh->mount(std::move(machine->disk.image), false);
    machine = std::move(fresh);
    pointerX = pointerY = 0;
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
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case Open: {
            wchar_t path[32768]{};
            OPENFILENAMEW dialog{sizeof dialog};
            dialog.hwndOwner = window;
            dialog.lpstrFilter = L"FuryDisk (*.f32)\0*.f32\0";
            dialog.lpstrFile = path;
            dialog.nMaxFile = std::size(path);
            dialog.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
            if (!GetOpenFileNameW(&dialog)) return 0;
            if (!machine->mount(readImage(path, 33554432), false)) {
                MessageBoxW(window, L"Choose a readable 32 MiB FuryDisk.", L"FM-16", MB_ICONERROR);
                return 0;
            }
            auto title = L"FM-16  |  " + fs::path(path).filename().wstring() + L" (read-only)";
            SetWindowTextW(window, title.c_str());
            break;
        }
        case Eject:
            machine->eject();
            SetWindowTextW(window, L"FM-16");
            return 0;
        case Pause:
            paused = !paused;
            CheckMenuItem(GetMenu(window), Pause, paused ? MF_CHECKED : MF_UNCHECKED);
            return 0;
        case Restart: break;
        default: return 0;
        }
        restart();
        paused = false;
        CheckMenuItem(GetMenu(window), Pause, MF_UNCHECKED);
        return 0;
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
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, msg, w, l);
}
} // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR args, int show) {
    bool smoke = std::string(args) == "--smoke";
    wchar_t path[32768]{};
    GetModuleFileNameW(nullptr, path, std::size(path));
    auto directory = fs::path(path).parent_path();
    rom = readImage(directory / L"furyos.bin", 32768);
    if (rom.empty()) {
        if (!smoke) MessageBoxW(nullptr, L"Cannot load furyos.bin beside FM-16.exe.", L"FM-16", MB_ICONERROR);
        return 1;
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
    AppendMenuW(disk, MF_STRING, Open, L"&Open and boot (read-only)...\tCtrl+O");
    AppendMenuW(disk, MF_STRING, Eject, L"&Eject\tCtrl+E");
    AppendMenuW(menu, MF_POPUP, UINT_PTR(disk), L"&Disk");
    AppendMenuW(menu, MF_STRING, Restart, L"&Restart");
    AppendMenuW(menu, MF_STRING, Pause, L"&Pause");
    ACCEL keys[] = {{FVIRTKEY | FCONTROL, 'O', Open}, {FVIRTKEY | FCONTROL, 'E', Eject},
                    {FVIRTKEY | FCONTROL, 'R', Restart}, {FVIRTKEY | FCONTROL, 'P', Pause}};
    auto shortcuts = CreateAcceleratorTableW(keys, std::size(keys));
    RECT size{0, 0, 960, 600};
    AdjustWindowRect(&size, WS_OVERLAPPEDWINDOW, TRUE);
    auto window = CreateWindowW(cls.lpszClassName, L"FM-16", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                                CW_USEDEFAULT, size.right - size.left, size.bottom - size.top,
                                nullptr, menu, instance, nullptr);
    if (!window) return 3;
    if (smoke) {
        if (!machine->mount(readImage(directory / L"Diagnostics.f32", 33554432), false)) return 4;
        SendMessageW(window, WM_COMMAND, Restart, 0);
        machine->run(48000000);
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
        return machine->down['W'] ? 7 : 0;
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
                machine->run(400000);
                sound.play();
                InvalidateRect(window, nullptr, FALSE);
            }
        } else {
            MsgWaitForMultipleObjects(0, nullptr, FALSE, DWORD(ceil<milliseconds>(next - now).count()), QS_ALLINPUT);
        }
    }
}
