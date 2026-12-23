#include "affine.hpp"
namespace fm {
void Machine::layers(int line, int scale, Word *row, const Byte *const *matrices) {
    auto &d = video;
    auto fail = [&]() {
        reg(VIDEO_ERR) |= 4;
        event(4096);
    };
    auto charge = [&](unsigned count) {
        if (d.budget + count > 1000) {
            fail();
            return false;
        }
        d.budget += count;
        return true;
    };
    int priority[640]{};
    const auto *v = mem.data() + 0x200000;
    for (bool sprite : {false, true}) {
        Addr table = sprite ? SPRITES : TILES;
        Addr base = pair(reg(table), reg(table + 2));
        unsigned count = reg(table + 4);
        if (!count)
            continue;
        if (count > (sprite ? 64u : 2u) || base % 4 || base > 1048576 - count * 16) {
            fail();
            continue;
        }
        for (unsigned i = 0; i < count; i++) {
            if (!charge(4))
                return;
            auto field = [&](int n) { return read(v + base + i * 16 + 2 * n); };
            Word flags = field(0);
            if (!(flags & 1))
                continue;
            int z = flags >> 8 & 15, x0 = int16_t(field(1)), y0 = int16_t(field(2));
            Addr src = pair(field(3), field(4));
            unsigned format = flags >> 12 & 3;
            unsigned bits = format == 1 ? 4 : format == 2 ? 16 : 8;
            if (format == 3) {
                fail();
                continue;
            }
            Word key = sprite ? field(5) : reg(TILE0_KEY + 2*i);
            if (bits == 4)
                key &= 15;
            // Each layer retains the last aligned art fetch across adjacent samples.
            int prev = -1;
            auto sample = [&](int x, Addr art, unsigned pixel, int bank, int depth) {
                Addr address = art + pixel * bits / 8;
                if (prev != int(address / 4) && !charge(1))
                    return false;
                prev = address / 4;
                Word raw = bits == 16 ? read(v + address) : v[address];
                if (bits == 4)
                    raw = (raw >> (pixel & 1 ? 0 : 4)) & 15;
                if (depth >= priority[x] && (raw != key || (flags & 0x4000))) {
                    priority[x] = depth;
                    Word color = bits == 16 ? raw : d.palette[raw + (bits == 4 ? bank*16 : 0)];
                    row[x * scale] = color;
                    if (scale == 2)
                        row[x * scale + 1] = color;
                }
                return true;
            };
            Affine matrix;
            if (sprite) {
                int width = 8 << (flags >> 3 & 3), height = 8 << (flags >> 5 & 3);
                if (line < y0 || line >= y0 + height)
                    continue;
                if (src > 1048576u - width * height * bits / 8 || (bits == 16 && src % 2)) {
                    fail();
                    continue;
                }
                if (flags & 128) {
                    Addr offset = pair(field(6), field(7));
                    if (offset % 4 || offset > 1048576 - 24) {
                        fail();
                        continue;
                    }
                    if (!charge(6))
                        return;
                    matrix.load([&](int n) { return read(v + offset + 2*n); });
                }
                for (int x = std::max(x0, 0); x < std::min(x0 + width, 640 / scale); x++) {
                    int u = x - x0, y = line - y0;
                    if (flags & 128) {
                        matrix.apply(u, y);
                        if (flags & 0x8000) {
                            u = wrap(u, width);
                            y = wrap(y, height);
                        } else if (u < 0 || y < 0 || u >= width || y >= height)
                            continue;
                    }
                    if (flags & 2)
                        u = width - 1 - u;
                    if (flags & 4)
                        y = height - 1 - y;
                    if (!sample(x, src, y * width + u, field(5) >> 8 & 15, z))
                        return;
                }
            } else {
                int w = field(7) & 255, h = field(7) >> 8, size = flags & 4 ? 16 : 8;
                Addr art = pair(field(5), field(6));
                int stride = reg(TILE0_STRIDE + 2*i);
                if (!stride)
                    stride = w * 4;
                unsigned tileBytes = size * size * bits / 8;
                if (!w || !h || src % 4 || stride % 4 || stride < w * 4 ||
                    Tick(src) + (h-1)*stride + w*4 > 1048576 ||
                    art > 1048576 - tileBytes || (bits == 16 && art % 2)) {
                    fail();
                    continue;
                }
                if (matrices[i]) {
                    if (!charge(6))
                        return;
                    matrix.load([&](int n) { return read(matrices[i] + 2*n); });
                }
                int last = -1;
                Word attr = 0;
                Addr tile = 0;
                // Tiles are 8 or 16 pixels, and u and y are non-negative after
                // the bounds check, so shifts and masks match / and %.
                const int shift = size == 16 ? 4 : 3, mask = size - 1;
                const int wide = w * size, tall = h * size;
                for (int x = 0; x < 640 / scale; x++) {
                    int u = x, y = line;
                    if (matrices[i])
                        matrix.apply(u, y);
                    u += x0;
                    y += y0;
                    if (flags & 2) {
                        u = wrap(u, wide);
                        y = wrap(y, tall);
                    }
                    if (u < 0 || u >= wide || y < 0 || y >= tall)
                        continue;
                    int entry = (y >> shift) * stride + (u >> shift) * 4;
                    if (entry != last) {
                        if (!charge(1))
                            return;
                        last = entry;
                        tile = art + read(v + src + entry) * tileBytes;
                        if (tile > 1048576 - tileBytes) {
                            fail();
                            break;
                        }
                        attr = read(v + src + entry + 2);
                    }
                    int a = u & mask, b = y & mask;
                    if (attr & 2)
                        a = size - 1 - a;
                    if (attr & 4)
                        b = size - 1 - b;
                    if (!sample(x, tile, b * size + a, attr >> 4 & 15, z + (attr >> 8 & 15)))
                        return;
                }
            }
        }
    }
}
} // namespace fm
