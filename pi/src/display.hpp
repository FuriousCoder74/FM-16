// Display drivers: DRM/KMS (vc4) with hardware scaling, or Linux fbdev.
#pragma once
#include <cstdint>
#include <memory>
#include <string>

namespace pi {

constexpr int screenW = 640, screenH = 400;

struct Display {
    virtual ~Display() = default;
    // Show one 640x400 RGB565 image. May block until the next vertical blank.
    virtual void present(const std::uint16_t *pixels) = 0;
    std::string description;
    int width = 0, height = 0;           // output mode
    int viewX = 0, viewY = 0, viewW = 0, viewH = 0; // where the image lands
};

// scale: "fit" keeps 16:10 at the largest size, "integer" uses whole multiples.
std::unique_ptr<Display> openDisplay(const std::string &scale, const std::string &mode);

// Stop the text console from drawing over the image.
void consoleGraphics(bool on);

} // namespace pi
