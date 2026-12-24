// Host menus drawn into the 640x400 frame with the FuryOS ROM font.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace pi {

namespace color {
// FuryOS interface colors (firmware/resources.py palette entries 0-3).
constexpr std::uint16_t navy = 0x0865, paper = 0xe71a, sky = 0x4f9f, amber = 0xfda8;
constexpr std::uint16_t black = 0x0000, grey = 0x8410;
} // namespace color

struct Canvas {
    std::uint16_t *px; // 640x400 RGB565
    void fill(int x, int y, int w, int h, std::uint16_t c);
    void frame(int x, int y, int w, int h, std::uint16_t c);
    void shade(); // darken everything behind a menu
    // Uppercase only. Characters the ROM font lacks draw as blanks.
    void text(int x, int y, const std::string &s, std::uint16_t c, int scale = 1);
    static int width(const std::string &s, int scale = 1) { return int(s.size()) * 8 * scale; }
};

struct Menu {
    std::string title, footer, message;
    std::vector<std::string> items;
    int selected = 0, scroll = 0;
    void move(int delta);
    void draw(Canvas &c);
};

std::string upper(std::string s);
std::vector<std::string> wrap(const std::string &s, size_t columns);

} // namespace pi
