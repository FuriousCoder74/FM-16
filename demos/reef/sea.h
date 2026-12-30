// The pipe transfers exclusive ownership of transient combat and audio state.
int surfX, surfY, surfLost, head, warn, active, wx, wy, phase;
int water(int x, int y) {
    if (x < 25 || y < 26 || x > width - 25 || y > height - 26)
        return 0;
    for (int i = 0; i < meta[259]; i++) {
        int *p = meta + 280 + 4 * i;
        int a = absval(x - p[0]), b = absval(y - p[1]);
        if (a < p[2] && b < p[3]) {
            int u = (a << 6) / p[2], v = (b << 6) / p[3];
            if (u * u + v * v < 4096)
                return 0;
        }
    }
    return 1;
}
int haven(int x, int y) {
    for (int i = 0; i < meta[258]; i++) {
        int *p = meta + 280 + i * 4;
        if (dist(x - p[0], y - p[1] - 115) < 64)
            return i + 1;
    }
    return 0;
}
int openSea(int x, int y) { return water(x, y) && !haven(x, y); }
int heading(int x, int y) {
    int a = absval(x), b = absval(y);
    int i = b * 5 < a ? 0 : a * 5 < b ? 4 : b * 3 < a * 2 ? 1 : a * 3 < b * 2 ? 3 : 2;
    if (x < 0)
        i = 8 - i;
    return y < 0 ? (16 - i) & 15 : i;
}
void splash(int x, int y) {
    ex = x;
    ey = y;
    burst = 14;
    sfx = 1;
}
void drop(void) {
    int a = G(DIR) * 4, x = px - cs(a) * 3 / 4, y = py - sn(a) * 3 / 4;
    if (!G(AMMO) || port || !openSea(x, y))
        return;
    int free = 0;
    for (int i = MINES; i < MINES + 72; i += 3) {
        if (!g[i])
            free = i;
        else if (dist(x - g[i], y - g[i + 1]) < 44)
            return;
    }
    if (free) {
        g[free] = x;
        g[free + 1] = y;
        g[free + 2] = 80;
        G(AMMO)--;
        sfx = 2;
    }
}
void fire(void) {
    int x = mx + camx - px, y = my + camy - py;
    int n = dist(x, y);
    if (!n || G(RELOAD) || shot)
        return;
    dx = x * 32 / n;
    dy = y * 32 / n;
    sx = px * 8;
    sy = py * 8;
    shot = 52;
    G(RELOAD) = 62 - G(GUN) * 13;
    sfx = 1;
}
int exposed(void) {
    if (!ai || ai == 5 || hp <= 0 || haven(bx, by))
        return 0;
    if (level == 9)
        return ai == 2 || ai == 4;
    if (level == 7 && ai == 3)
        return 0;
    if (level == 5)
        return ai == 4;
    if (level == 4)
        return ai >= 3;
    return 1;
}
void arms(void) {
    int can = exposed();
    if (shot) {
        for (int j = 0; j < 2 && shot; j++) {
            sx += dx;
            sy += dy;
            int x = sx >> 3, y = sy >> 3;
            if (!water(x, y) || !--shot) {
                splash(x, y);
                shot = 0;
            } else if (can && dist(x - bx, y - by) < 31) {
                strike = 1 + G(GUN);
                shot = 0;
                splash(x, y);
            }
        }
    }
    for (int i = MINES; i < MINES + 72; i += 3) {
        int x = g[i], y = g[i + 1];
        if (!x)
            continue;
        if (g[i + 2]) {
            g[i + 2]--;
            continue;
        }
        int hit = ai && ai != 5 && hp > 0 && dist(bx - x, by - y) < 43;
        int self = dist(px - x, py - y) < 28;
        if (hit || self) {
            if (hit)
                strike += 4;
            if (self)
                blow = 1;
            g[i] = 0;
            splash(x, y);
        }
    }
}
// Keep the selection loop separate from the state transition. A rejected
// bearing must leave the hunter pending until a legal position is found.
int surface(int a, int flank) {
    for (int i = 0; i < 16; i++) {
        int x = px + cs(a) * 6, y = py + sn(a) * 5;
        int diff = ((a / 4 - G(BEARING) + 8) & 15) - 8;
        if ((!flank || absval(diff) >= 4) && openSea(x, y) &&
            (ai != 5 || dist(x - bx, y - by) > 280)) {
            bx = x;
            by = y;
            return 1;
        }
        a = (a + 20) & 63;
    }
    return 0;
}
void spawn(void) {
    int a = rng(16) * 4;
    // Prefer a quarter turn or more from the last charge. In a tight
    // cove a second pass allows any safe bearing.
    int found = surface(a, ai == 5);
    if (!found && ai == 5)
        found = surface(a, 0);
    if (found) {
        routing = 0;
        ai = 1;
        G(COUNT) = 0;
        cue = 9;
    } else if (ai == 5)
        G(COUNT) = -15;
    else
        G(TIMER) = 30;
}
void moveEnemy(int x, int y, int speed) {
    int a = x - bx, b = y - by, n = dist(a, b);
    if (!n)
        return;
    head = (heading(a, b) + 1) / 2 & 7;
    int u = a * speed / n, v = b * speed / n;
    if (!u && !v) {
        if (absval(a) > absval(b))
            u = a < 0 ? -1 : 1;
        else
            v = b < 0 ? -1 : 1;
    }
    if (openSea(bx + u, by + v)) {
        bx += u;
        by += v;
    } else if (openSea(bx - v, by + u)) {
        bx -= v;
        by += u;
    } else if (openSea(bx + v, by - u)) {
        bx += v;
        by -= u;
    }
}
#include "pursuit.h"
void enemy(void) {
    if (port || hp <= 0 || G(GRACE))
        return;
    if (!ai) {
        if (!G(TIMER) || !--G(TIMER))
            spawn();
        return;
    }
    int n = dist(px - bx, py - by), t = ++G(COUNT), fast = level == 5 && hp <= meta[260] / 2;
    if (ai == 5) {
        if (t >= 0)
            spawn();
        return;
    }
    if (ai == 1) {
        // Recheck the moving target every eight steps during pursuit. Only
        // lock an attack once the whole run to the boat is unobstructed.
        if (t > 720) {
            ai = 5;
            G(COUNT) = -65;
            return;
        }
        // The short lookahead can see clear water again while backing up
        // toward the first waypoint. Commit until we close to attack range.
        if (n > 152 && (routing || (t & 7) != 1)) {
            if (routing)
                follow();
            else
                moveEnemy(px, py, level == 1 ? 2 : 3);
            return;
        }
        if (!clearRun(n)) {
            if (!routing)
                plan();
            if (routing)
                follow();
            else
                moveEnemy(px, py, 2);
            return;
        }
        routing = 0;
        if (n > 152)
            moveEnemy(px, py, level == 1 ? 2 : 3);
        else {
            int side = G(TURN) & 1 ? 1 : -1;
            if (t < 96 && level < 4)
                moveEnemy(bx + (py - by) * side, by - (px - bx) * side, level == 2 ? 4 : 2);
            else {
                G(BEARING) = heading(bx - px, by - py);
                ai = 2;
                G(COUNT) = 0;
                G(TURN)++;
                G(TX) = px;
                G(TY) = py;
                if (level == 2)
                    G(TURN) += rng(2);
                if (!soundtime)
                    cue = 7;
            }
        }
    } else if (ai == 2) {
        if (level == 8 && t <= 36 && !(t & 3)) {
            G(TX) = px - cs(G(DIR)*4)/3;
            G(TY) = py - sn(G(DIR)*4)/3;
        }
        if (level == 3 && t == 29) {
            G(TX) = px;
            G(TY) = py;
            sfx = 2;
        }
        int lead = level == 1 ? 74 : level == 2 ? 43 : level == 3 ? 68 :
                   level == 6 ? 40 : level == 7 ? 54 : level == 8 ? 70 : 65 - fast * 21;
        if (t >= lead) {
            ai = 3;
            G(COUNT) = 0;
            sfx = 1;
            if (level == 4 && openSea(G(TX), G(TY))) {
                bx = G(TX);
                by = G(TY);
                cue = 10;
            }
        }
    } else if (ai == 3) {
        if (level < 4 || (level >= 6 && level <= 8)) {
            moveEnemy(G(TX), G(TY), level == 6 ? 9 : level == 7 ? 5 : level == 8 ? 7 : level + 3);
            if (n < 36)
                blow = 1;
        } else if (level == 4) {
            if (n < 59)
                blow = 1;
        } else {
            if (level == 9 && (G(TURN) & 1)) {
                wx = G(TX);
                wy = G(TY) + (t - 22) * 6;
            } else {
                wx = G(TX) + (t - 22) * (G(TURN) & 1 ? 5 : -5);
                wy = G(TY);
            }
            if (dist(px - wx, py - wy) < 46 || n < 43)
                blow = 1;
        }
        if (t >= (level == 4 ? 21 : 46)) {
            ai = 4;
            G(COUNT) = 0;
        }
    } else {
        if ((level < 4 || level == 6 || level == 8) && n < 172)
            moveEnemy(2 * bx - px, 2 * by - py, 2);
        if (t > (level == 5 ? 180 - fast * 42 : level == 1 ? 116 : level == 6 ? 132 : level == 7 ? 42 : 76)) {
            ai = 1;
            G(COUNT) = 0;
        }
    }
}
void fm_worker(void) {
    for (;;) {
        int token = fm_recv();
        audio();
        for (int j = 0; j < 5; j++)
            ripple[j] = sn(frame / 2 + j * 9) / 23;
        if (active) {
            blow = strike = 0;
            enemy();
            int contact = blow;
            arms();
            // A successful attack ends in a dive. Mines causing self-damage
            // do not dismiss the hunter, and simultaneous kills still count.
            if (contact && !G(COOL) && !ending && hp > strike && G(HULL) > 1) {
                ai = 5;
                G(COUNT) = -105 - rng(51);
                splash(bx, by);
            }
            int x = 295 + sn(age / 7) * 2, y = 491 + cs(age / 8) / 2;
            if (ai && ai != 5 && dist(bx - x, by - y) < 87)
                surfLost = 170;
            if (surfLost)
                surfLost--;
            surfX = x;
            surfY = y;
            steps = (steps + 1) & 32767;
        }
        fm_send(token);
    }
}
int axis(int v, int target) { return v + clamp(target - v, -3, 3); }
void steer(void) {
    int a = (held[68] | held[335]) - (held[65] | held[336]);
    int b = (held[83] | held[337]) - (held[87] | held[338]);
    int v = 32 + G(ENGINE) * 9;
    if (a && b)
        v = v * 23 / 32;
    if ((a || b) && !(age & 1)) {
        int turn = (heading(a, b) - G(DIR)) & 15;
        if (turn)
            G(DIR) = (G(DIR) + (turn > 8 ? -1 : 1)) & 15;
    }
    G(VX) = axis(G(VX), a * v);
    G(VY) = axis(G(VY), b * v);
    int x = px + G(VX) / 16, y = py + G(VY) / 16;
    if (px < 48)
        x++;
    if (py < 48)
        y++;
    if (px > width - 48)
        x--;
    if (py > height - 48)
        y--;
    if (water(x, py))
        px = x;
    if (water(px, y))
        py = y;
}
void locate(void) {
    port = haven(px, py);
    spot = -1;

    for (int i = 0; i < meta[261]; i++) {
        if (g[SPOTS + i])
            continue;
        int n = dist(px - meta[400 + 3 * i], py - meta[401 + 3 * i]);

        if (n < 68)
            spot = i;
    }
    if (absval(G(VX)) + absval(G(VY)) > 12)
        spot = -1;
}
void inventory(int f);
void reel(void);
void play(void) {
    if (key == 27) {
        if (mode == REEL)
            go(SEA);
        else
            go(PAUSE);
        return;
    }
    if (ending)
        return;
    if (mode == SEA) {
        if (key == 77) {
            chartPage = 1 + 4 * page;
            int sector = PACK_START + 772 + 9 * 1284 + (level - 1) * 500;
            if (!validmedia() || asm_stream(sector, 500, 0, 32 + chartPage) || !validmedia())
                go(ERROR);
            else
                go(CHART);
            return;
        }
        if (key == 9) {
            inventory(-1);
            return;
        }
        if (key == 32 && port) {
            go(PORT);
            shot = 0;
            cue = 1;
            return;
        }
        if (key == 32 && spot >= 0 && (!ai || hp <= 0)) {
            G(VX) = G(VY) = 0;
            progress = miss = angle = 0;
            targetArc = 8 + 4 * rng(5);
            fish = meta[402 + spot * 3];
            go(REEL);
            cue = 2;
        } else if (key == 13 && hp == 0 && ai) {
            go(WIN);
            return;
        } else
            steer();
    } else {
        reel();
        if (mode != REEL)
            return;
    }
    age = (age + 1) & 16383;
    if (G(COOL))
        G(COOL)--;
    if (G(RELOAD))
        G(RELOAD)--;
    if (G(GRACE))
        G(GRACE)--;
    if (flash)
        flash--;
    if (burst)
        burst--;
    for (int i = 0; i < meta[261]; i++)
        if (g[SPOTS + i])
            g[SPOTS + i]--;
    if (level == 7 && mode == SEA) {
        for (int i = 0; i < 3; i++) {
            int j = 400 + 3 * (3 + i * 5);
            if (!(G(SALVAGE) & (1 << i)) && dist(px - meta[j], py - meta[j+1]) < 34) {
                G(SALVAGE) |= 1 << i;
                G(CASH) = clamp(G(CASH) + 60, 0, 30000);
                cue = 3;
            }
        }
    }
    locate();
    if (port)
        G(GRACE) = 105;
    if (mode == SEA && !locked && !ending) {
        if (buttons & 1)
            fire();
        if (click & 2)
            drop();
    }
}
void resolve(void) {
    if (ai && hp && mode == REEL)
        go(SEA);
    if (strike && hp > 0) {
        hp = clamp(hp - strike, 0, 30);
        flash = 9;
        if (!hp) {
            int reward = chapter(level) * 500;
            G(POINTS) = clamp(G(POINTS), 0, 30000 - reward) + reward;
            ending = level == 5 ? 210 : 90;
            cue = 10;
            shot = 0;
        } else if (strike > 2 && !soundtime)
            cue = 8;
    }
    if (blow && !port && !G(GRACE) && !G(COOL) && !ending) {
        G(COOL) = 115;
        G(HULL)--;
        G(DAMAGE)++;
        splash(px, py);
        cue = G(HULL) <= 2 ? 6 : 5;
        if (!G(HULL)) {
            ending = 170;
            go(SINK);
            scorefile(0);
        }
    }
    if (ending && mode == SEA && !--ending) {
        go(WIN);
        scorefile(0);
    }
}
