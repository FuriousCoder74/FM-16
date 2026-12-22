#include "affine.hpp"
namespace fm {
void Machine::scan() {
    auto &d = video;
    if (ticks % 1000 == 0) {
        int line = ticks / 1000 % 400;
        reg(LINE) = line;
        if (line == reg(SCAN))
            event(4096);
        if (!line && d.pending) {
            d.front = d.flip;
            d.pending = false;
            reg(FLIP) = 0;
            reg(FRONT) = d.front;
            reg(FRONT_H) = d.front >> 16;
        }
        unsigned scale = d.mode < 3 ? 2 : 1, bits = 4u << (d.mode % 3);
        unsigned widthBytes = 640 / scale * bits / 8;
        unsigned pitch = reg(STRIDE) ? reg(STRIDE) : widthBytes;
        d.budget = 0;
        const Byte *matrices[2]{};
        Word *row = d.background.data() + line * 640;
        if (pitch < widthBytes || pitch % 4 ||
            Tick(d.front) + (400 / scale - 1) * pitch + widthBytes > 1048576) {
            reg(VIDEO_ERR) |= 1;
            event(4096);
        } else if (!raster(line, matrices)) {
            reg(VIDEO_ERR) |= 8;
            event(4096);
        } else {
            Addr start = d.front + line / scale * pitch;
            d.budget += (widthBytes + (start & 3) + 3) / 4;
            auto p = &mem[0x200000 + start];
            for (int x = 0; x < 640; x++) {
                int j = x / scale;
                row[x] = bits == 16
                             ? read(p + 2 * j)
                             : d.palette[bits == 8 ? p[j] : (p[j / 2] >> (j % 2 ? 0 : 4)) & 15];
            }
            if (reg(SPRITE_COUNT) || reg(TILE_COUNT))
                layers(line / scale, scale, row, matrices);
        }
        // Keep stale application pixels on a display fault, with live system overlays.
        auto output = d.frame.data() + line * 640;
        std::copy_n(row, 640, output);
        overlay(line, output);
    }
    reserved[2] = d.budget || d.phase || (reg(GPU) == 1 && ticks % 4 != 3);
    if (d.budget)
        --d.budget;
    else if (reserved[2] && reg(GPU) == 1)
        render();
    reserved[4] = reg(GPU) == 1 && d.fetched == 10 && d.cmd[0] == 3;
}
bool Machine::raster(int line, const Byte **matrices) {
    unsigned slots = reg(RASTER_SLOTS);
    if (!slots)
        return true;
    Addr base = pair(reg(RASTER), reg(RASTER_H));
    if (slots > 32 || base % 4 || base > 1048576 - 400 * slots * 4)
        return false;
    const Byte *v = mem.data() + 0x200000;
    const Byte *commands = v + base + line * slots * 4;
    video.budget += slots;
    // Validate the complete row before committing any palette changes.
    for (unsigned i = 0; i < slots; ++i) {
        auto p = commands + i * 4;
        Word op = read(p);
        if (!op || (op >> 8) == 1)
            continue;
        if (op < 0x200 || op >= 0x220)
            return false;
        Addr offset = pair(read(p + 2), op & 15);
        if (offset % 4 || offset > 1048576 - 24)
            return false;
        matrices[(op >> 4) & 1] = v + offset;
    }
    for (unsigned i = 0; i < slots; ++i) {
        auto p = commands + i * 4;
        if ((read(p) >> 8) == 1)
            video.palette[p[0]] = read(p + 2);
    }
    return true;
}

void Machine::overlay(int line, Word *row) {
    auto &d = video;
    int iy = line - int16_t(reg(ICON_Y));
    if (iy >= 0 && iy < 16) {
        int slot = 0;
        const unsigned phase = (ticks / 3000000) % 4;
        auto icon = [&](unsigned id) {
            if (!id || id == 14 || slot >= 4)
                return;
            int left = int16_t(reg(ICON_X)) - 20 * slot++;
            const Byte *image = id == 15 ? d.customIcon.data()
                                         : &mem[ROM + 0x4000 + (id - 1) * 512];
            for (int j = 0; j < 16; ++j) {
                int x = left + j;
                Byte packed = image[phase * 128 + iy * 8 + j / 2];
                if (x >= 0 && x < 640)
                    row[x] = d.iconColors[(packed >> (j % 2 ? 0 : 4)) & 15];
            }
        };
        if (reg(TOKEN))
            icon(1);
        for (auto &ch : dma)
            if (ch.busy())
                icon(ch.control >> 12);
    }
    int y = line - int(reg(CY)) + (reg(HOT) >> 4 & 15);
    if (reg(CURSOR) && y >= 0 && y < 16)
        for (int j = 0; j < 16; j++) {
            int x = int(reg(CX)) + j - (reg(HOT) & 15);
            int color = d.cursor[y * 4 + j / 4] >> (12 - 4 * (j % 4)) & 15;
            if (x >= 0 && x < 640 && color)
                row[x] = d.cursorColors[color];
        }
}

void Machine::render() {
    auto &d = video;
    auto &c = d.cmd;
    auto finish = [&](int status) {
        reg(GPU) = status;
        d.phase = d.fetched = 0;
        event(4096);
    };
    if (d.fetched < 2 || d.fetched < c[1]) {
        if (!d.length || d.list > 1048576 - 2*d.length || d.list % 2)
            return finish(4);
        c[d.fetched++] = read(&mem[0x200000 + d.list]);
        d.list += 2;
        --d.length;
        if (d.fetched == 2) {
            if (c[0] >= std::size(prismWords) ||
                (c[1] != prismWords[c[0]] && !(c[0] == 9 && c[1] == 25)))
                return finish(4);
            if (!c[0])
                return finish(2);
        }
        if (d.fetched < 2 || d.fetched < c[1])
            return;
        d.dst = pair(c[2], c[3]);
        d.src = pair(c[7], c[8]);
        d.pos = 0;
        auto valid = [&](Addr p, unsigned pitch, unsigned w, unsigned h) {
            return w && h && pitch >= w && Tick(p) + Tick(h - 1) * pitch + w <= 1048576;
        };
        if (!valid(d.dst, c[6], c[4], c[5]))
            return finish(4);
        if (c[0] >= 2 && c[0] <= 8 && !valid(d.src, c[9], c[4], c[5]))
            return finish(4);
        if (c[0] == 8 && !valid(pair(c[10], c[11]), c[12], c[4], c[5]))
            return finish(4);
        if (c[0] == 9 && (!valid(d.src, c[9], c[10], c[11]) || (c[1] == 25 && c[24] > 1)))
            return finish(4);
        if (c[0] == 10) {
            d.x = int16_t(c[8]);
            d.y = int16_t(c[9]);
            d.dx = std::abs(int16_t(c[10]) - d.x);
            d.dy = -std::abs(int16_t(c[11]) - d.y);
            d.err = d.dx + d.dy;
        }
        d.reverse = c[0] == 2 && d.dst > d.src;
        return;
    }
    if (c[0] == 10) {
        if (d.x >= 0 && d.x < c[4] && d.y >= 0 && d.y < c[5])
            mem[0x200000 + d.dst + unsigned(d.y) * c[6] + d.x] = c[7];
        int x1 = int16_t(c[10]), y1 = int16_t(c[11]);
        if (d.x == x1 && d.y == y1) {
            d.fetched = 0;
            return;
        }
        int e = 2 * d.err;
        if (e >= d.dy) {
            d.err += d.dy;
            d.x += d.x < x1 ? 1 : -1;
        }
        if (e <= d.dx) {
            d.err += d.dx;
            d.y += d.y < y1 ? 1 : -1;
        }
        return;
    }
    unsigned total = unsigned(c[4]) * c[5], n = d.reverse ? total - 1 - d.pos : d.pos;
    int x = n % c[4], y = n / c[4];
    auto advance = [&]() {
        d.phase = 0;
        if (++d.pos == total)
            d.fetched = 0;
    };
    auto &pixel = mem[0x200000 + d.dst + unsigned(y) * c[6] + x];
    if (c[0] == 12) {
        if (x >= int16_t(c[8]) && y >= int16_t(c[9]) &&
            x < int16_t(c[10]) && y < int16_t(c[11]))
            pixel = c[7];
        return advance();
    }
    if (c[0] == 11) {
        auto edge = [&](int a, int b, int u, int v) {
            std::int64_t ax = int16_t(c[a]), ay = int16_t(c[a + 1]);
            auto dx = int16_t(c[b]) - ax, dy = int16_t(c[b + 1]) - ay;
            return dx * (v - ay) - dy * (u - ax);
        };
        auto area = edge(8, 10, int16_t(c[12]), int16_t(c[13]));
        if (!area)
            return advance();
        for (int j = 0; j < 3; j++) {
            int a = 8 + j * 2, b = 8 + (j + 1) % 3 * 2;
            if (area < 0)
                std::swap(a, b);
            auto dist = edge(a, b, x, y);
            int dy = int16_t(c[b + 1]) - int16_t(c[a + 1]);
            if (dist < 0 || (!dist && (dy > 0 || (!dy && int16_t(c[b]) < int16_t(c[a])))))
                return advance();
        }
        pixel = c[7];
        return advance();
    }
    if (c[0] == 1)
        d.value = c[7];
    else if (c[0] == 8 && !d.phase) {
        if (!mem[0x200000 + pair(c[10], c[11]) + unsigned(y) * c[12] + x])
            return advance();
        d.phase = 3;
        return;
    } else if (!d.phase || d.phase == 3) {
        if (c[0] == 9) {
            Affine matrix;
            matrix.load([&](int i) { return c[12 + i]; });
            matrix.apply(x, y);
            if (c[1] == 25 && c[24]) {
                x = wrap(x, c[10]);
                y = wrap(y, c[11]);
            } else if (x < 0 || y < 0 || x >= c[10] || y >= c[11])
                return advance();
        }
        d.value = mem[0x200000 + d.src + unsigned(y) * c[9] + x];
        if (c[0] == 7 && !d.value)
            return advance();
        d.phase = 1;
        return;
    } else if (c[0] >= 3 && c[0] <= 6 && d.phase == 1) {
        switch (c[0]) {
        case 3:
            d.value = mem[0x320000 + d.value * 256 + pixel];
            break;
        case 4:
            d.value &= pixel;
            break;
        case 5:
            d.value |= pixel;
            break;
        case 6:
            d.value ^= pixel;
            break;
        }
        d.phase = 2;
        return;
    }
    pixel = d.value;
    advance();
}
} // namespace fm
