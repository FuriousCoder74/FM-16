#include "fm16.h"
#include "resources.h"

#include "../../sdk/furyspeak/speak.h"
typedef unsigned U;
#define W(n, v) fm_write(FM_##n, v)
#define GET(n) fm_read(FM_##n)
int asm_stream(int, int, int, int);
int asm_poll(void);
int asm_free(void);
void asm_palette(const U *);
void asm_start(int);
void asm_sprite(int, int, int, int);
void asm_maps(int, int, int, int);
void asm_rect(U, int, int, int);
void asm_text(U, const char *, int, int);
int asm_submit(void);
int asm_present(int);
enum { TITLE, PLAY, PAUSED, LOST, WON, OPTIONS, CREDITS };
enum {
    UP = 1,
    DOWN = 2,
    LEFT = 4,
    RIGHT = 8,
    JUMP = 16,
    FIRE = 32,
    USE = 64,
    DASH = 128,
    ESC = 256,
    ENTER = 512
};
int mode, menu, keys, press, room, phase, variant, page, fail, clock60, elapsed, escape, seconds;
U frames, seed;
int px, py, x, y, vx, vy, facing, ground, climb, coyote, buffer, dash, cool, hurt, hp, damage,
    kills;
int fire, cam, shake, flash, blackout, lift, oldlift, arc, gate, nearby, alert, idle, locked, seal;
int shutter, barrier, cacheX, cacheY, bonus, loot, breach, layout[12];
int level, tile, action, nodes, need, visitedNodes, active, lastRoom;
int lockX, beam, vent, pulse, kit, choice, totalHits, totalKills, totalTime, startLevel;
U banked;
enum { CORRIDOR, NODE, DATA, EXIT, BOSS, LINK };
int points(void) {
    return kills * 100 + bonus * 250 + (nodes + (phase == 2)) * 500 + hp * 50 + seconds * 20;
}
// xorshift32(13,17,5), split at the word boundary for FuryCC.
U bridge(U word, U count) {
    return word >> count;
}
void generate(void) {
    U lo = seed ^ 0xf00du ^ (level * 1024), hi = 0x1621;
    for (int i = 0; i <= lastRoom; i++) {
        hi ^= (hi << 13) | bridge(lo, 3);
        lo ^= lo << 13;
        lo ^= hi >> 1;
        hi ^= (hi << 5) | bridge(lo, 11);
        lo ^= lo << 5;
        layout[i] = seed ? 2 - ((hi >> 2) & 1) : 0;
    }
}

int ex[4], ey[4], kind[4], armor[4], dir[4], alarm[4], blink[4], dead[12];
int bx[14], by[14], dx[14], dy[14], life[14], boom, blastX, blastY;
const U *a, *floorData;
int absval(int n) {
    return n < 0 ? -n : n;
}
int clamp(int n, int lo, int hi) {
    return n < lo ? lo : n > hi ? hi : n;
}
int down(int k) {
    W(KEY_INDEX, k);
    return GET(KEY_DOWN);
}
void input(void) {
    int n = GET(JOY), buttons = GET(BUTTONS);
    while (fm_key()) {
    }
    if (down('W') || down(338))
        n |= UP;
    if (down('S') || down(337))
        n |= DOWN;
    if (down('A') || down(336))
        n |= LEFT;
    if (down('D') || down(335))
        n |= RIGHT;
    if (down(32))
        n |= JUMP;
    if ((buttons & 1) || down(480))
        n |= FIRE;
    if (down('E'))
        n |= USE;
    if ((buttons & 2) || down(481))
        n |= DASH;
    if (down(27))
        n |= ESC;
    if (down(13))
        n |= ENTER;
    press = n & ~keys;
    keys = n;
}
char digits[6];
char *number(U n) {
    int i = 5;
    digits[i] = 0;
    do {
        digits[--i] = '0' + n % 10;
        n /= 10;
    } while (n);
    return digits + i;
}

#include "director.h"

// Commit a room at its connector. Only destroyed units and pickups persist.
void enter(int r, int fromLeft) {
    room = r;
    epoch = (epoch + 1) & 255;
    senseDue = 0;
    variant = layout[r];
    tile = routes[level * 12 + r];
    if (level && variant == 2)
        tile = alternate[tile];
    action = actions[tile];
    barrier = shutters[tile];
    shutter = active = nearby = vent = pulse = beam = 0;
    a = objects + (variant * 15 + tile) * 28;
    floorData = plats + tile * 20;
    int side = (tile == 1 || tile == 0 || tile == 4 || tile == 11) ? 12 : 4;
    cacheX = floorData[side] + 24;
    cacheY = floorData[side + 2] - 16;
    x = fromLeft ? 32 : 606;
    y = 144;
    px = x * 16;
    py = y * 16;
    cam = fromLeft ? 0 : 320;
    vx = vy = climb = dash = boom = gate = 0;
    ground = fromLeft ? 1 : 5;
    lift = 144;
    for (int i = 0; i < 14; i++)
        life[i] = 0;
    for (int i = 0; i < 4; i++) {
        const U *g = a + 8 + i * 5;
        wanted[i] = rise[i] = 0;
        kind[i] = g[0];
        ex[i] = g[1];
        ey[i] = g[2] - 12;
        armor[i] = (!kind[i] || (dead[r] & (1 << i))) ? 0 : kind[i] + 1;
        if (armor[i] && kind[i] == 4)
            armor[i] = level == 4 ? 30 : 18;
        alarm[i] = kind[i] == 4 ? 36 : 64 + i * 13 - level * 5;
        dir[i] = -1;
        blink[i] = 0;
    }
    if (action == BOSS && armor[2])
        say("WARDEN ACTIVE.", 3);
    if (r && !alert)
        alert = 1;
}
void restart(void) {
    lastRoom = lengths[level] - 1;
    need = required[level];
    visitedNodes = nodes = active = 0;
    generate();
    for (int i = 0; i <= lastRoom; i++)
        dead[i] = 0;
    mode = PLAY;
    hp = 5;
    bonus = loot = breach = 0;
    facing = 1;
    frames = clock60 = elapsed = escape = seconds = phase = damage = kills = 0;
    coyote = buffer = cool = hurt = shake = flash = fire = blackout = idle = locked = alert = seal =
        0;
    enter(0, 1);
    cancel();
    sectorMusic();
    if (level == 4)
        say("CORE ACTIVE.", 2);
    else if (level == 3)
        say("TARGET ACQUIRED.", 2);
    else if (level == 1)
        say("COOLANT RISING.", 2);
    else if (level) {
        say("SECTOR 0 LOCKED.", 2);
        line[7] = '1' + level;
    } else
        say("INTRUDER DETECTED.", 2);
}
void end(int win) {
    mode = win ? WON : LOST;
    if (win && level == 4)
        frames = 32;
    cancel();
    say(win ? (level == 4 ? "SYSTEM OFFLINE." : "YOU ESCAPED.") : "TEST OVER.", 4);
    choice = 0;
    sound(4);
}
void hit(int side) {
    if (hurt || dash || seal || mode != PLAY)
        return;
    hp--;
    damage++;
    hurt = 45;
    shake = 9;
    flash = 4;
    vx = side * 38;
    vy = -34;
    climb = ground = 0;
    sound(4);
    if (!hp)
        end(0);
    else if (hp == 2)
        say("SHIELD FAILING.", 2);
    else if (damage == 1)
        say("YOU ARE LATE.", 1);
}
// World positions are signed Q12.4. Test the entire downward step against
// each one-way surface, retaining the highest crossing, including the lift.
void land(int id, int left, int right, int top) {
    if (x >= left - 3 && x < right + 3 && y <= (id == 6 ? oldlift : top) && py >= top * 16) {
        py = top * 16;
        vy = 0;
        ground = id;
    }
}
void move(void) {
    int axis = !!(keys & RIGHT) - !!(keys & LEFT);
    int vertical = !!(keys & DOWN) - !!(keys & UP);
    int belt = ground && ground <= 5 && floorData[ground * 4 - 1];
    if (ground || climb)
        coyote = 5;
    else if (coyote)
        coyote--;
    if (press & JUMP)
        buffer = 5;
    else if (buffer)
        buffer--;
    if (cool)
        cool--;
    if (hurt)
        hurt--;
    if (axis && !dash)
        facing = axis;
    if ((press & DASH) && !cool) {
        dash = 9;
        cool = kit == 2 ? 26 : 45;
        climb = 0;
        sound(2);
    }
    if (!dash && vertical && absval(x - a[0]) < 9 && y >= a[1] &&
        (vertical < 0 ? y > a[1] : y < 176))
        climb = 1;
    if (buffer && coyote && !dash) {
        vy = -88;
        ground = climb = buffer = coyote = 0;
    }
    if (climb && axis)
        climb = 0;
    if (climb) {
        px = a[0] * 16;
        py = clamp(y + vertical * 2, a[1], 176) * 16;
        vx = vy = ground = 0;
        if (py == 176 * 16 || py == a[1] * 16)
            climb = 0;
    } else if (dash) {
        dash--;
        vx = facing * 88;
        vy = 0;
        px += vx;
    } else {
        if (hurt < 40)
            vx += clamp(axis * 44 - vx, axis ? -9 : -11, axis ? 9 : 11);
        px += vx;
        if (belt)
            px += phase ? -14 : 14;
        if (ground == 6)
            py += (lift - oldlift) * 16;
        vy = clamp(vy + 4, -88, 112);
        py += vy;
    }
    if (shutter && py > 124 * 16) {
        if (x <= barrier - 13 && px > (barrier - 13) * 16)
            px = (barrier - 13) * 16;
        if (x >= barrier + 13 && px < (barrier + 13) * 16)
            px = (barrier + 13) * 16;
    }
    if (gate && px > 554 * 16)
        px = 554 * 16;
    if (room == 0 || phase == 2)
        px = px < 96 ? 96 : px;
    if (room == lastRoom && px > 630 * 16)
        px = 630 * 16;
    x = px >> 4;
    if (py < 40 * 16) {
        py = 40 * 16;
        vy = 0;
    }
    ground = 0;
    if (!climb && vy >= 0) {
        for (int j = 0; j < 5; j++) {
            const U *p = floorData + 4 * j;
            land(j + 1, p[0], p[1], p[2]);
        }
        land(6, a[2] - 16, a[2] + 16, lift);
        land(7, 0, 640, 176);
        if (shutter)
            land(9, barrier - 8, barrier + 8, 124);
        if (variant)
            land(8, variant * 128 - 16, variant * 128 + 16, 80);
    }
    y = py >> 4;
    if (x > 635 && y > 148) {
        x = 635;
        px = x * 16;
    }
    if (x > 635)
        enter(room + 1, 1);
    else if (x < 4) {
        enter(room - 1, 0);
        facing = -1;
    }
    cam = clamp(cam, x - 184, x - 128);
    cam = clamp(cam, 0, 320);
}
void shoot(int first, int u, int v, int offset) {
    int last = first ? 14 : 6;
    for (int i = first; i < last; i++)
        if (!life[i]) {
            bx[i] = u * 16;
            by[i] = v * 16;
            life[i] = first ? 100 : 44;
            if (first) {
                int h = x - u, k = y - 13 - v;
                int dist = clamp(absval(h) + absval(k) / 2, 16, 360);
                int speed = 40 + level * 3;
                dx[i] = clamp(h * speed / dist, -speed, speed);
                dy[i] = clamp(k * speed / dist + offset, -speed, speed);
            } else {
                dx[i] = facing * 104;
                dy[i] = 0;
                int best = 220;
                for (int j = 0; j < 4; j++) {
                    int d = (ex[j] - x) * facing;
                    if (armor[j] && d > 0 && d < best &&
                        absval(ey[j] - v) < (kind[j] == 3 ? 20 : 32)) {
                        best = d;
                        dy[i] = clamp((ey[j] - v) * 104 / clamp(d, 16, 220), -48, 48);
                    }
                }
            }
            sound(first ? 2 : 1);
            return;
        }
}
void combat(void) {
    if (fire)
        fire--;
    if ((keys & FIRE) && !fire) {
        shoot(0, x + facing * 10, y - 15, 0);
        fire = kit == 1 ? 6 : 8;
    }
    for (int i = 0; i < 4; i++) {
        int t = kind[i], u = ex[i], dist = absval(u - x);
        if (blink[i])
            blink[i]--;
        if (!armor[i] || u < cam - 32 || u > cam + 352)
            continue;
        const U *g = a + 8 + i * 5;
        if (!room && elapsed < 4 && x < 74)
            continue;
        if (t == 1) {
            if (wanted[i])
                dir[i] = wanted[i];
            if (!(frames & 1) || dist < 108)
                u += dir[i];
            if (u <= g[3])
                dir[i] = 1;
            if (u >= g[4])
                dir[i] = -1;
            ex[i] = clamp(u, g[3], g[4]);
        }
        if (t == 2) {
            int wave = (frames + i * 24) & 127;
            ey[i] = clamp(g[2] - 50 + absval(wave - 64) / 3 + rise[i], 44, 140);
            ex[i] = g[1] + absval(wave - 64) - 32;
        }
        if (t == 4 && x > 210 && u > 402) {
            ex[i] = --u;
            dist = absval(u - x);
        }
        if (dist < 16 && absval(y - 13 - ey[i]) < 15)
            hit(x > u ? 1 : -1);
        if (t == 3 && phase == 1)
            continue;
        if (dash && dist < 26 && !breach) {
            breach = 1;
            say("FAST.", 1);
        }
        if (u < cam + 8 || u > cam + 312 || dist > 205 || (t == 3 && x > u)) {
            if (alarm[i] < 40)
                alarm[i] = 40;
        } else if (!(--alarm[i])) {
            shoot(6, u, ey[i], 0);
            alarm[i] = 96 - alert * 9 + i * 5 - level * 6;
            if (t == 4) {
                shoot(6, u, ey[i], -18);
                shoot(6, u, ey[i], 18);
                alarm[i] = armor[i] > 10 ? 64 : 42;
            }
        } else if (alarm[i] == 25)
            sound(2);
        else if (t == 1 && alarm[i] == 10)
            shoot(6, u, ey[i], 0);
    }
    for (int i = 0; i < 14; i++)
        if (life[i]) {
            bx[i] += dx[i];
            by[i] += dy[i];
            life[i]--;
            int u = bx[i] >> 4, v = by[i] >> 4;
            if ((shutter && absval(u - barrier) < 9 && v >= 124) || u < cam - 6 || u > cam + 326 ||
                v < 17 || v > 182 || (gate && u >= 565)) {
                life[i] = 0;
                continue;
            }
            if (i >= 6) {
                if (absval(x - u) < 10 && absval(y - 13 - v) < 12) {
                    life[i] = 0;
                    hit(dx[i] > 0 ? 1 : -1);
                }
            } else
                for (int j = 0; j < 4; j++)
                    if (armor[j] && absval(ex[j] - u) < 15 && absval(ey[j] - v) < 13) {
                        life[i] = 0;
                        blink[j] = 5;
                        if (!--armor[j]) {
                            dead[room] |= 1 << j;
                            blastX = u;
                            blastY = v;
                            boom = 18;
                            shake = 6;
                            kills++;
                            sound(3);
                            if (kind[j] == 4) {
                                gate = 0;
                                shake = 16;
                                say("SECURITY OFFLINE.", 3);
                            } else if (kills == 1)
                                say("UNIT LOST.", 2);
                        }
                        break;
                    }
        }
}
void update(void) {
    if (seal) {
        if (x < 604)
            x++;
        if (y < 144)
            y++;
        else
            y = 144;
        facing = 1;
        climb = dash = hurt = 0;
        ground = 5;
        vx = 24;
        if (!--seal) {
            vx = 0;
            end(1);
        }
        return;
    }
    if (++clock60 == 60) {
        clock60 = 0;
        if (elapsed < 999)
            elapsed++;
    }
    if (shake)
        shake--;
    if (flash)
        flash--;
    if (boom)
        boom--;
    if (blackout)
        blackout--;
    if (escape) {
        escape--;
        seconds = (escape + 59) / 60;
        if (!escape) {
            end(0);
            return;
        }
        if ((!level && escape == 1559) || (level < 4 && escape == 1199) || escape == 599 ||
            escape == 299)
            countdown(seconds);
    }
    if (keys)
        idle = 0;
    else if (idle < 300 && ++idle == 300)
        say("WAITING FOR ME?", 1);
    oldlift = lift;
    lift = 76 + absval((frames & 255) - 128) * 3 / 4;
    arc = (frames + room * 29) % (150 - level * 5);
    active = (action == NODE && !(visitedNodes & (1 << room))) || (action == DATA && phase == 1);
    gate = active || (action == BOSS && armor[2]);
    // Hold the shutter down while a runner occupies the closing volume.
    shutter = arc >= 64 && arc < 136 && (absval(x - barrier) >= 13 || y <= 124);
    move();
    sense();
    // A second hazard clock leaves time to read the jets before they fire.
    if (level && action != EXIT && action != BOSS) {
        pulse = (frames + room * 47) % 180;
        vent = 310 + (level >= 3 ? absval((frames & 255) - 128) * 2 - 128 : 0);
        if (pulse >= 128 && absval(x - vent) < 48 && y > 162)
            hit(x < vent ? -1 : 1);
    }
    // The relay locks onto a fixed floor coordinate. Move out of its
    // sights during the warning, or dash through the short live pulse.
    if (level >= 3 && room && action != EXIT && action != BOSS && phase != 1) {
        if (beam)
            beam--;
        else if ((frames & 255) == 180 && x > 48 && x < 540) {
            beam = 60;
            lockX = x;
            sound(2);
        }
        if (beam && beam <= 8 && absval(x - lockX) < 10)
            hit(x < lockX ? -1 : 1);
    }
    if (hp && !(loot & (1 << room)) && absval(x - cacheX) < 14 && absval(y - 13 - cacheY) < 15) {
        bonus++;
        loot |= 1 << room;
        hp = clamp(hp + (kit == 3 ? 2 : 1), 1, 5);
        sound(3);
    }
    if ((room || level) && arc >= 96 && absval(x - a[3]) < 10 && y > a[4] - 63 && y < a[4] + 22)
        hit(x > a[3] ? 1 : -1);
    if (mode != PLAY)
        return;
    nearby = a[6] && absval(x - a[6]) <= 24 && absval(y - a[7]) <= 12;
    if ((press & USE) || ((press & UP) && (GET(JOY) & UP) && nearby)) {
        if (nearby && action == NODE && active) {
            visitedNodes |= 1 << room;
            nodes++;
            active = 0;
            if (nodes == need)
                phase = 1;
            alert = 2;
            blackout = 36;
            gate = 0;
            shake = 12;
            if (phase) {
                say("SECTOR 0 OFFLINE.", 3);
                line[7] = '1' + level;
                beam = 0;
                if (level >= 2)
                    hp = clamp(hp + 1, 1, 5);
            } else
                say("NODE OFFLINE.", 3);
            sound(4);
        } else if (nearby && action == LINK && room + 2 <= lastRoom) {
            enter(room + 2, 1);
            say("BREACH.", 2);
            sound(3);
            return;
        } else if (nearby && action == DATA && active) {
            phase = 2;
            W(SEQ_TEMPO, 280);
            active = 0;
            alert = 3;
            if (level)
                hp = clamp(hp + 2, 1, 5);
            escape = seconds = 28 - level * 2;
            escape *= 60;
            gate = 0;
            shake = 9;
            say(level == 4 ? "ESCAPE NOW." : "DATA THEFT.", 3);
            sound(4);
        } else if (nearby && action == EXIT && phase == 2) {
            for (int i = 0; i < 14; i++)
                life[i] = 0;
            boom = 0;
            shake = 0;
            seal = 44;
            sound(4);
            return;
        } else if (gate && ++locked == 2)
            say("STILL LOCKED.", 1);
    }
    combat();
}

#include "screen.h"
int fm_main(void) {
    for (int i = 0; i < ASSET_WORDS; i += 3)
        if (asm_stream(resources[i], resources[i + 1], 0, resources[i + 2]))
            return 1;
    fm_mode(1);
    W(CURSOR, 0);
    W(TILES_H, 5);
    W(SPRITES_H, 5);
    W(RASTER_H, 15);
    initSound();
    enter(0, 1);
    for (;;) {
        input();
        if (control()) {
            music(0);
            return 0;
        }
        music(!musicOff && (mode == TITLE || mode == OPTIONS || mode == CREDITS));
        if (mode != PAUSED) {
            frames++;
            if (mode == PLAY)
                update();
            audio();
        }
        if (draw()) {
            fail = 1;
            return 2;
        }
    }
}
