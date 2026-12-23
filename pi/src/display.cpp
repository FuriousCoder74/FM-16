#include "display.hpp"
#include "host.hpp"
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <drm/drm.h>
#include <drm/drm_fourcc.h>
#include <drm/drm_mode.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/kd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <vector>

namespace pi {
namespace {

int xioctl(int fd, unsigned long request, void *arg) {
    int r;
    do r = ioctl(fd, request, arg);
    while (r == -1 && (errno == EINTR || errno == EAGAIN));
    return r;
}

template <class T> std::uint64_t ptr(std::vector<T> &v) {
    return std::uint64_t(reinterpret_cast<std::uintptr_t>(v.data()));
}

// Center a 16:10 view inside the output.
void place(Display &d, const std::string &scale) {
    double s = std::min(double(d.width) / screenW, double(d.height) / screenH);
    if (scale == "integer" && s >= 1) s = int(s);
    d.viewW = std::max(1, int(screenW * s));
    d.viewH = std::max(1, int(screenH * s));
    d.viewX = (d.width - d.viewW) / 2;
    d.viewY = (d.height - d.viewH) / 2;
}

// Nearest-neighbour scaler for outputs without a hardware scaler.
struct Scaler {
    std::vector<int> xs, ys;
    std::vector<std::uint32_t> lut; // RGB565 -> XRGB8888
    void setup(const Display &d) {
        xs.resize(d.viewW);
        ys.resize(d.viewH);
        for (int x = 0; x < d.viewW; ++x) xs[x] = x * screenW / d.viewW;
        for (int y = 0; y < d.viewH; ++y) ys[y] = y * screenH / d.viewH;
        lut.resize(65536);
        for (unsigned p = 0; p < 65536; ++p) {
            unsigned r = p >> 11, g = p >> 5 & 63, b = p & 31;
            lut[p] = (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2);
        }
    }
    template <class Pixel, class Convert>
    void draw(const Display &d, const std::uint16_t *src, std::uint8_t *base, unsigned pitch,
              Convert convert) {
        int lastY = -1;
        Pixel *lastRow = nullptr;
        for (int y = 0; y < d.viewH; ++y) {
            auto *row = reinterpret_cast<Pixel *>(base + size_t(d.viewY + y) * pitch) + d.viewX;
            if (ys[y] == lastY) {
                std::memcpy(row, lastRow, d.viewW * sizeof(Pixel));
                continue;
            }
            const std::uint16_t *line = src + ys[y] * screenW;
            for (int x = 0; x < d.viewW; ++x) row[x] = convert(line[xs[x]]);
            lastY = ys[y];
            lastRow = row;
        }
    }
};

struct Dumb {
    std::uint32_t handle = 0, fb = 0, pitch = 0;
    std::uint64_t size = 0;
    std::uint8_t *map = nullptr;
};

class Drm final : public Display {
public:
    ~Drm() override {
        for (auto *b : {&primary, &layers[0], &layers[1]}) {
            if (b->map) munmap(b->map, b->size);
            if (b->fb) xioctl(fd, DRM_IOCTL_MODE_RMFB, &b->fb);
            if (b->handle) {
                drm_mode_destroy_dumb destroy{b->handle};
                xioctl(fd, DRM_IOCTL_MODE_DESTROY_DUMB, &destroy);
            }
        }
        if (fd >= 0) close(fd);
    }

    bool open(const char *path, const std::string &scale, const std::string &wanted) {
        fd = ::open(path, O_RDWR | O_CLOEXEC);
        if (fd < 0) return false;
        drm_set_client_cap cap{DRM_CLIENT_CAP_UNIVERSAL_PLANES, 1};
        xioctl(fd, DRM_IOCTL_SET_CLIENT_CAP, &cap);
        drm_mode_card_res res{};
        if (xioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &res)) return false;
        std::vector<std::uint32_t> fbs(res.count_fbs), crtcs(res.count_crtcs),
            connectors(res.count_connectors), encoders(res.count_encoders);
        res.fb_id_ptr = ptr(fbs);
        res.crtc_id_ptr = ptr(crtcs);
        res.connector_id_ptr = ptr(connectors);
        res.encoder_id_ptr = ptr(encoders);
        if (xioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &res)) return false;
        crtcs.resize(std::min<size_t>(crtcs.size(), res.count_crtcs));
        connectors.resize(std::min<size_t>(connectors.size(), res.count_connectors));

        for (auto id : connectors) {
            drm_mode_get_connector c{};
            c.connector_id = id;
            if (xioctl(fd, DRM_IOCTL_MODE_GETCONNECTOR, &c)) continue;
            if (c.connection != 1 || !c.count_modes) continue;
            std::vector<drm_mode_modeinfo> modes(c.count_modes);
            std::vector<std::uint32_t> props(c.count_props), encs(c.count_encoders);
            std::vector<std::uint64_t> values(c.count_props);
            c.modes_ptr = ptr(modes);
            c.props_ptr = ptr(props);
            c.prop_values_ptr = ptr(values);
            c.encoders_ptr = ptr(encs);
            if (xioctl(fd, DRM_IOCTL_MODE_GETCONNECTOR, &c)) continue;
            modes.resize(std::min<size_t>(modes.size(), c.count_modes));
            encs.resize(std::min<size_t>(encs.size(), c.count_encoders));
            if (!pickMode(modes, wanted)) continue;
            if (!pickCrtc(c.encoder_id, encs, crtcs)) continue;
            connector = id;
            break;
        }
        if (!connector) {
            log("drm %s: no connected display", path);
            return false;
        }
        width = mode.hdisplay;
        height = mode.vdisplay;
        place(*this, scale);
        if (!create(primary, width, height, 32, DRM_FORMAT_XRGB8888)) return false;
        std::memset(primary.map, 0, primary.size);
        drm_mode_crtc set{};
        set.crtc_id = crtc;
        set.fb_id = primary.fb;
        set.set_connectors_ptr = std::uint64_t(reinterpret_cast<std::uintptr_t>(&connector));
        set.count_connectors = 1;
        set.mode = mode;
        set.mode_valid = 1;
        if (xioctl(fd, DRM_IOCTL_MODE_SETCRTC, &set)) {
            log("drm: cannot set %ux%u: %s", width, height, strerror(errno));
            return false;
        }
        findPlane();
        if (!plane) scaler.setup(*this);
        description = std::string("drm ") + path + " " + std::to_string(width) + "x" +
                      std::to_string(height) + "@" + std::to_string(mode.vrefresh) +
                      (plane ? " hardware scaling" : " software scaling");
        return true;
    }

    void present(const std::uint16_t *pixels) override {
        if (plane) {
            auto &b = layers[next];
            next ^= 1;
            for (int y = 0; y < screenH; ++y)
                std::memcpy(b.map + size_t(y) * b.pitch, pixels + y * screenW, screenW * 2);
            if (!show(b.fb)) {
                // The plane stopped accepting updates. Fall back to the CPU.
                log("drm: overlay update failed (%s); using software scaling", strerror(errno));
                plane = 0;
                scaler.setup(*this);
            }
            return;
        }
        auto &lut = scaler.lut;
        scaler.draw<std::uint32_t>(*this, pixels, primary.map, primary.pitch,
                                   [&](std::uint16_t p) { return lut[p]; });
        drm_mode_fb_dirty_cmd dirty{};
        dirty.fb_id = primary.fb;
        xioctl(fd, DRM_IOCTL_MODE_DIRTYFB, &dirty);
        drm_wait_vblank wait{};
        wait.request.type = _DRM_VBLANK_RELATIVE;
        wait.request.sequence = 1;
        if (xioctl(fd, DRM_IOCTL_WAIT_VBLANK, &wait)) usleep(16000);
    }

private:
    int fd = -1;
    std::uint32_t connector = 0, crtc = 0, crtcIndex = 0, plane = 0;
    drm_mode_modeinfo mode{};
    Dumb primary, layers[2];
    int next = 0;
    Scaler scaler;

    bool pickMode(const std::vector<drm_mode_modeinfo> &modes, const std::string &wanted) {
        // An explicit "WxH" or "WxH@R" setting wins when the display offers it.
        int ww = 0, wh = 0, wr = 0;
        if (sscanf(wanted.c_str(), "%dx%d@%d", &ww, &wh, &wr) >= 2) {
            for (auto &m : modes)
                if (m.hdisplay == ww && m.vdisplay == wh && (!wr || int(m.vrefresh) == wr)) {
                    mode = m;
                    return true;
                }
        }
        // Prefer the display's own mode up to 1920x1200, else the largest such mode near 60 Hz.
        for (auto &m : modes)
            if ((m.type & DRM_MODE_TYPE_PREFERRED) && m.hdisplay <= 1920 && m.vdisplay <= 1200) {
                mode = m;
                return true;
            }
        const drm_mode_modeinfo *best = nullptr;
        auto score = [](const drm_mode_modeinfo &m) {
            return std::uint64_t(m.hdisplay) * m.vdisplay * 1000 -
                   std::uint64_t(std::abs(int(m.vrefresh) - 60)) * 100000000;
        };
        for (auto &m : modes)
            if (m.hdisplay <= 1920 && m.vdisplay <= 1200 && !(m.flags & DRM_MODE_FLAG_INTERLACE) &&
                (!best || score(m) > score(*best)))
                best = &m;
        if (!best) best = &modes[0];
        mode = *best;
        return true;
    }

    bool pickCrtc(std::uint32_t current, const std::vector<std::uint32_t> &encs,
                  const std::vector<std::uint32_t> &crtcs) {
        auto useEncoder = [&](std::uint32_t id) {
            drm_mode_get_encoder e{};
            e.encoder_id = id;
            if (xioctl(fd, DRM_IOCTL_MODE_GETENCODER, &e)) return false;
            for (std::uint32_t i = 0; i < crtcs.size(); ++i)
                if ((e.crtc_id && crtcs[i] == e.crtc_id) ||
                    (!e.crtc_id && (e.possible_crtcs & (1u << i)))) {
                    crtc = crtcs[i];
                    crtcIndex = i;
                    return true;
                }
            return false;
        };
        if (current && useEncoder(current)) return true;
        for (auto id : encs)
            if (useEncoder(id)) return true;
        return false;
    }

    bool create(Dumb &b, std::uint32_t w, std::uint32_t h, std::uint32_t bpp, std::uint32_t format) {
        drm_mode_create_dumb c{};
        c.width = w;
        c.height = h;
        c.bpp = bpp;
        if (xioctl(fd, DRM_IOCTL_MODE_CREATE_DUMB, &c)) return false;
        b.handle = c.handle;
        b.pitch = c.pitch;
        b.size = c.size;
        drm_mode_fb_cmd2 f{};
        f.width = w;
        f.height = h;
        f.pixel_format = format;
        f.handles[0] = c.handle;
        f.pitches[0] = c.pitch;
        if (xioctl(fd, DRM_IOCTL_MODE_ADDFB2, &f)) return false;
        b.fb = f.fb_id;
        drm_mode_map_dumb m{};
        m.handle = c.handle;
        if (xioctl(fd, DRM_IOCTL_MODE_MAP_DUMB, &m)) return false;
        void *p = mmap(nullptr, b.size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, off_t(m.offset));
        if (p == MAP_FAILED) return false;
        b.map = static_cast<std::uint8_t *>(p);
        return true;
    }

    bool show(std::uint32_t fb) {
        drm_mode_set_plane s{};
        s.plane_id = plane;
        s.crtc_id = crtc;
        s.fb_id = fb;
        s.crtc_x = viewX;
        s.crtc_y = viewY;
        s.crtc_w = viewW;
        s.crtc_h = viewH;
        s.src_w = screenW << 16;
        s.src_h = screenH << 16;
        return !xioctl(fd, DRM_IOCTL_MODE_SETPLANE, &s);
    }

    // Use a scaling plane above the black primary, so the display controller resizes.
    void findPlane() {
        drm_mode_get_plane_res pr{};
        if (xioctl(fd, DRM_IOCTL_MODE_GETPLANERESOURCES, &pr)) return;
        std::vector<std::uint32_t> ids(pr.count_planes);
        pr.plane_id_ptr = ptr(ids);
        if (xioctl(fd, DRM_IOCTL_MODE_GETPLANERESOURCES, &pr)) return;
        ids.resize(std::min<size_t>(ids.size(), pr.count_planes));
        if (!create(layers[0], screenW, screenH, 16, DRM_FORMAT_RGB565) ||
            !create(layers[1], screenW, screenH, 16, DRM_FORMAT_RGB565))
            return;
        std::memset(layers[0].map, 0, layers[0].size);
        for (auto id : ids) {
            drm_mode_get_plane p{};
            p.plane_id = id;
            if (xioctl(fd, DRM_IOCTL_MODE_GETPLANE, &p)) continue;
            std::vector<std::uint32_t> formats(p.count_format_types);
            p.format_type_ptr = ptr(formats);
            if (xioctl(fd, DRM_IOCTL_MODE_GETPLANE, &p)) continue;
            if (!(p.possible_crtcs & (1u << crtcIndex)) || p.fb_id == primary.fb) continue;
            if (std::find(formats.begin(), formats.end(), DRM_FORMAT_RGB565) == formats.end())
                continue;
            plane = id;
            if (show(layers[0].fb)) return;
            plane = 0;
        }
    }
};

class FrameBuffer final : public Display {
public:
    ~FrameBuffer() override {
        if (map) munmap(map, length);
        if (fd >= 0) close(fd);
    }
    bool open(const char *path, const std::string &scale) {
        fd = ::open(path, O_RDWR | O_CLOEXEC);
        if (fd < 0) return false;
        if (xioctl(fd, FBIOGET_VSCREENINFO, &var) || xioctl(fd, FBIOGET_FSCREENINFO, &fix))
            return false;
        if (var.bits_per_pixel != 16 && var.bits_per_pixel != 32) {
            log("fbdev: unsupported %u bpp", var.bits_per_pixel);
            return false;
        }
        width = int(var.xres);
        height = int(var.yres);
        length = fix.smem_len;
        void *p = mmap(nullptr, length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (p == MAP_FAILED) return false;
        map = static_cast<std::uint8_t *>(p);
        std::memset(map, 0, length);
        place(*this, scale);
        scaler.setup(*this);
        description = std::string("fbdev ") + path + " " + std::to_string(width) + "x" +
                      std::to_string(height) + "x" + std::to_string(var.bits_per_pixel);
        return true;
    }
    void present(const std::uint16_t *pixels) override {
        auto base = map + size_t(var.yoffset) * fix.line_length;
        if (var.bits_per_pixel == 16) {
            scaler.draw<std::uint16_t>(*this, pixels, base, fix.line_length,
                                       [](std::uint16_t p) { return p; });
        } else {
            auto &lut = scaler.lut;
            unsigned r = var.red.offset, g = var.green.offset, b = var.blue.offset;
            bool standard = r == 16 && g == 8 && b == 0;
            scaler.draw<std::uint32_t>(*this, pixels, base, fix.line_length, [&](std::uint16_t p) {
                auto c = lut[p];
                return standard ? c : (c >> 16 & 255) << r | (c >> 8 & 255) << g | (c & 255) << b;
            });
        }
        int zero = 0;
        if (xioctl(fd, FBIO_WAITFORVSYNC, &zero)) {
            // Pace like a 60 Hz display when the driver has no vsync.
            static double last;
            double wait = last + 1.0 / 60 - now();
            if (wait > 0) usleep(useconds_t(wait * 1e6));
            last = now();
        }
    }

private:
    int fd = -1;
    fb_var_screeninfo var{};
    fb_fix_screeninfo fix{};
    std::uint8_t *map = nullptr;
    size_t length = 0;
    Scaler scaler;
};

} // namespace

std::unique_ptr<Display> openDisplay(const std::string &scale, const std::string &mode) {
    // vc4 can take a few seconds to bind and probe HDMI after its module loads.
    // It replaces the firmware framebuffer, so don't settle for /dev/fb0 early.
    int attempts = exists("/sys/module/vc4") ? 50 : 5;
    for (int attempt = 0; attempt < attempts; ++attempt) {
        for (int i = 0; i < 4; ++i) {
            auto path = "/dev/dri/card" + std::to_string(i);
            if (!exists(path)) continue;
            auto d = std::make_unique<Drm>();
            if (d->open(path.c_str(), scale, mode)) return d;
        }
        usleep(100000);
    }
    auto fb = std::make_unique<FrameBuffer>();
    if (fb->open("/dev/fb0", scale)) return fb;
    return nullptr;
}

void consoleGraphics(bool on) {
    for (const char *tty : {"/dev/tty0", "/dev/tty1"}) {
        int fd = open(tty, O_RDWR | O_CLOEXEC);
        if (fd < 0) continue;
        ioctl(fd, KDSETMODE, on ? KD_GRAPHICS : KD_TEXT);
        close(fd);
    }
}

} // namespace pi
