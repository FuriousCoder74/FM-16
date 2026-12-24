// The FM-16 logo at boot: drawn by init on the firmware framebuffer the moment
// the kernel starts, again once the display driver has replaced it, and by the
// emulator over its first moments while FuryOS starts behind it.
#pragma once
#include <cstdint>

namespace pi {

// Draws the logo, width pixels wide, centred on black, into a 640x400 RGB565 canvas.
void drawLogo(std::uint16_t *canvas, int width = 480);

// Clears a framebuffer device (such as /dev/fb0) to black and draws the logo
// in its centre. Returns false if there is no usable framebuffer.
bool splashFramebuffer(const char *path);

} // namespace pi
