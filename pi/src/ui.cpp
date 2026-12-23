#include "ui.hpp"
#include "display.hpp"
#include "font.hpp"
#include <algorithm>
#include <cctype>

namespace pi {

std::string upper(std::string s) {
    for (auto &c : s) c = char(std::toupper((unsigned char)c));
    return s;
}

void Canvas::fill(int x, int y, int w, int h, std::uint16_t c) {
    int x0 = std::max(0, x), y0 = std::max(0, y);
    int x1 = std::min(screenW, x + w), y1 = std::min(screenH, y + h);
    for (int j = y0; j < y1; ++j) std::fill(px + j * screenW + x0, px + j * screenW + x1, c);
}

void Canvas::frame(int x, int y, int w, int h, std::uint16_t c) {
    fill(x, y, w, 2, c);
    fill(x, y + h - 2, w, 2, c);
    fill(x, y, 2, h, c);
    fill(x + w - 2, y, 2, h, c);
}

void Canvas::shade() {
    for (int i = 0; i < screenW * screenH; ++i) px[i] = (px[i] >> 2) & 0x39e7; // quarter brightness
}

void Canvas::text(int x, int y, const std::string &s, std::uint16_t c, int scale) {
    for (size_t i = 0; i < s.size(); ++i) {
        int ch = std::toupper((unsigned char)s[i]);
        if (ch < 32 || ch >= 96) continue;
        const auto &g = romFont[ch - 32];
        int left = x + int(i) * 8 * scale + scale; // the ROM leaves one blank column
        for (int row = 0; row < 7; ++row)
            for (int col = 0; col < 5; ++col)
                if (g[row] >> (4 - col) & 1) fill(left + col * scale, y + row * scale, scale, scale, c);
    }
}

void Menu::move(int delta) {
    if (items.empty()) return;
    int n = int(items.size());
    selected = ((selected + delta) % n + n) % n;
}

void Menu::draw(Canvas &c) {
    constexpr int x = 64, y = 36, w = 512, h = 328, rowH = 14, visible = 16;
    c.shade();
    c.fill(x, y, w, h, color::navy);
    c.frame(x, y, w, h, color::sky);
    c.text(x + 20, y + 16, title, color::amber, 2);
    c.fill(x + 20, y + 38, w - 40, 2, color::sky);
    if (selected < scroll) scroll = selected;
    if (selected >= scroll + visible) scroll = selected - visible + 1;
    int top = y + 50;
    for (int i = scroll; i < int(items.size()) && i < scroll + visible; ++i) {
        int ry = top + (i - scroll) * rowH;
        bool on = i == selected;
        if (on) c.fill(x + 16, ry - 3, w - 32, rowH, color::sky);
        c.text(x + 24, ry, (on ? "> " : "  ") + items[i], on ? color::navy : color::paper);
    }
    if (scroll > 0) c.text(x + w - 40, top - 2, "-", color::grey);
    if (scroll + visible < int(items.size())) c.text(x + w - 40, top + visible * rowH - 8, "-", color::grey);
    if (!message.empty()) c.text(x + 20, y + h - 40, message, color::amber);
    c.fill(x + 20, y + h - 26, w - 40, 2, color::sky);
    c.text(x + 20, y + h - 18, footer, color::grey);
}

} // namespace pi
