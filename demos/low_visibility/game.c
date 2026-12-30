#include "fm16.h"
#include "resources.h"
typedef unsigned U;
typedef unsigned char B;
#define W(n, v) fm_write(FM_##n, v)
#define GET(n) fm_read(FM_##n)
int asm_file(int, void *, int);
int asm_crc(int *, int);
int asm_stream(int, int, int, int);
void asm_palette(const U *);
void asm_clear(void *, int, int);
int asm_sin(int);
void asm_begin(int);
void asm_retarget(int);
void asm_rect(int, int, int, int);
void asm_weather(int, int, int, int);
void asm_window(int, int, int, int);
void asm_model(int, int, int, int);
void asm_view(int, int);
void asm_solid(int, int, int, int);
void asm_type(int, const char *, int);
void asm_scene_rect(int, int, int, int);
void asm_scene_window(int, int, int, int);
void asm_hud(int);
int asm_submit(void);
int asm_flip(int);
int pendingPage;
int finish_gpu(void) {
    if (!pendingPage)
        return 0;
    int error = asm_flip(pendingPage);
    pendingPage = 0;
    return error;
}
#define box(x, y, w, h, c) asm_rect((y) * 320u + (x), w, h, c)
#define txt(x, y, s, c) asm_type((y) * 320u + (x), s, c)
enum { TITLE, START, PLAY, LOG, BAY, REPAIR, MAP, HELP, PAUSE, DEAD, END, CREDITS, CHOICE };
enum {
    STONE,
    WALL,
    BUNKER,
    STATION,
    GATE,
    OPEN,
    TANK,
    TOWER,
    SHOT,
    HILL,
    WATER,
    MINE,
    FORT,
    PYLON,
    TREE,
    WRECK,
    BARRIER,
    CACHE,
    RADAR,
    BLAST // Five consecutive models, four simulation ticks apiece.
};
B data[2048], held[512];
// Unpack world centers and ridge elevations once per verified sector.
// Keep model IDs live for gates, mines, radar and destructible feeds.
int siteX[90], siteZ[90], siteHeight[90];
// North-up map samples in quarter-world units. A retry starts a new track.
B trailX[32], trailZ[32];
int trailHead, trailCount;
int mode, level, step, logs, hull, ammo, route, endings, age, clock30, speed, px, pz, x, z, sn, cs;
int key, buttons, click, ax, ay, mx, my, back, readlog, sweep, flash, reload, service, notice;
int target, tx, tz, range, side, along, home, locked, radio, signal, calltime, playing, spoken,
    mute;
int blast[6], boom, impactX, impactZ;
int ex[6], ez[6], hp[6], cool[6], bx[7], bz[7], vx[7], vz[7], life[7], alt[7], rise[7];
int sx[100], sz[100], model[100], n, fail, page, slot, generation, savebuf[32], checkpoint[32];
int poweroff, action, choice, damage, supplied, alert, tracking, media, subtitles, volume,
    radioVolume, fxVolume, sy[100], eye;
U yaw, frames;
char digits[6];
int absval(int a) { return a < 0 ? -a : a; }
int clamp(int a, int lo, int hi) { return a < lo ? lo : a > hi ? hi : a; }
int dist(int a, int b) {
    int i = absval(a), j = absval(b);
    return i > j ? i + j / 2 : j + i / 2;
}
int center(int t) { return 16 * t + 8; }
int right(int a, int b) { return (a * cs - b * sn) >> 6; }
int front(int a, int b) { return (a * sn + b * cs) >> 6; }
// A low traverse over the cemetery ridge, in half-metre units.
int elevation(int b) {
    if (level != 2)
        return 0;
    return clamp(6 - absval(b - 192) / 8, 0, 6);
}
int passable(int k) { return k == MINE + 1 || k == CACHE + 1 || (k == BARRIER + 1 && poweroff); }
int tile(int a, int b) {
    if (a < 16 || b < 16 || a >= 368 || b >= 368)
        return 2;
    int k = data[512 + (b >> 4) * 24 + (a >> 4)];
    if (passable(k))
        return 0;
    return k;
}
void number(int off, int v, int c) {
    int i = 4;
    do {
        digits[--i] = 48 + v % 10;
        v /= 10;
    } while (v && i);
    asm_type(off, digits + i, c);
}
#define num(a, b, v, c) number((b) * 320u + a, v, c)
int transfer(int s, int op) {
    if (GET(MEDIA_GEN) != media)
        return 0;
    const char *file = s ? "SAVE1.DAT" : "SAVE0.DAT";
    if (asm_file(0, (void *)file, 0))
        return 0;
    int err = asm_file(op, savebuf, 64);
    return !asm_file(4, savebuf, 0) && !err;
}
void copy(int *a, int *b) {
    for (int i = 0; i < 32; i++)
        a[i] = b[i];
}
void journal(void) {
    for (int i = 0; i < 2; i++) {
        if (transfer(i, 1) && savebuf[0] == 0x4c31 && savebuf[1] > generation &&
            savebuf[31] == asm_crc(savebuf, 31) && (U)savebuf[2] < COUNT &&
            (U)savebuf[3] <= goal_count[savebuf[2]] && (savebuf[2] != 7 || savebuf[3] <= 1) &&
            savebuf[4] > 0 && savebuf[4] <= 100 && (U)savebuf[5] <= 24 && (U)savebuf[6] <= 15) {
            copy(checkpoint, savebuf);
            slot = i;
            generation = savebuf[1];
        }
    }
}
void commit(void) {
    savebuf[1] = generation + 1;
    savebuf[7] = endings;
    savebuf[31] = asm_crc(savebuf, 31);
    copy(checkpoint, savebuf);
    notice = -90;
    if (GET(MEDIA) == 3 && generation < 32767 && transfer(1 - slot, 2) && transfer(1 - slot, 1) &&
        savebuf[1] == generation + 1 && savebuf[31] == asm_crc(savebuf, 31)) {
        slot = 1 - slot;
        generation++;
        notice = 90;
    }
}
void save(void) {
    if (route) {
        notice = -90;
        return;
    }
    savebuf[0] = 0x4c31;
    savebuf[1] = generation + 1;
    savebuf[2] = level;
    savebuf[3] = step;
    savebuf[4] = hull;
    savebuf[5] = ammo;
    savebuf[6] = logs;
    savebuf[7] = endings;
    for (int i = 0; i < 6; i++)
        savebuf[8 + i] = hp[i];
    savebuf[14] = poweroff;
    savebuf[15] = alert;
    commit();
}
int revs, echoTime, echoPan, reportTime;
void motor(void) {
    subtitles = 1;
    volume = radioVolume = fxVolume = 4;
    W(MASTER, 220);
    for (int i = 0; i < 4; i++) {
        int r = FM_V0_GATE + 48 * i;
        fm_write(r + 8, 128);
        fm_write(r + 24, 40);
        fm_write(r + 26, 120);
        fm_write(r + 30, 1400);
        fm_write(r + 32, i == 3 ? 0 : 600);
        fm_write(r + 28, i == 0 ? 18 : 4);
        W(X_INDEX, i * 256 + 2);
        W(X_DATA, 0);
        W(X_DATA, 0);
    }
    // Pulse fundamental and a slightly detuned triangle at twice the RPM.
    W(V0_WAVES, 0x13);
    W(V0_MIX, 105);
    W(V0_SUSTAIN, 1320);
    W(X_INDEX, 13);
    W(X_DATA, 1); // triangle modulating pitch by about one percent
    W(X_DATA, 1);
    W(X_DATA, 550);
    W(X_DATA, 6);
    W(V1_WAVES, 4); // broadband noise plus a faint sine in the gale
    W(V1_SUSTAIN, 1580);
    // Clover oscillator gains do not affect PCM. A 0.01 Hz triangle
    // starts at its negative peak on note-on. Modulate its depth to
    // attenuate the running clip without seeking or retriggering it.
    W(X_INDEX, 525);
    W(X_DATA, 1);
    W(X_DATA, 4);
    W(X_DATA, 1);
    W(X_DATA, 255);
    W(V2_SUSTAIN, 1940);
    W(V2_RATE, 2048);
    W(V3_FREQ_A, 950);
    W(V3_FILTER, 58);
    W(V0_GATE, 1);
    W(V1_GATE, 1);
}
void gain(int voice, int v) {
    W(X_INDEX, voice * 256 + 2);
    W(X_DATA, v);
    W(X_DATA, v);
}
void detonate(int i) {
    blast[i] = 20;
    boom = 14;
    // Let the transient cut through the gun report, then roll off the high end.
    W(V3_PAN, 128);
    gain(3, 63 * fxVolume);
    W(V3_WAVES, 4);
    W(V3_FREQ_A, 950);
    W(V3_ATTACK, 8);
    W(V3_DECAY, 10290);
    W(V3_FILTER, 210);
    W(V3_DRIVE, 12);
    W(V3_GATE, 1);
}
void effect(int tone) {
    if (boom)
        return;
    reportTime = 4;
    W(V3_PAN, 128);
    W(V3_ATTACK, 40);
    W(V3_DECAY, 1400);
    W(V3_FILTER, 58);
    W(V3_DRIVE, 0);
    gain(3, 37 * fxVolume);
    W(V3_WAVES, tone ? 1 : 4);
    W(V3_FREQ_A, tone);
    W(V3_GATE, 1);
}
int blocked(int a, int b, int u, int v) {
    int len = dist(u - a, v - b) / 8;
    for (int j = 1; j < len; j++) {
        int q = a + (u - a) * j / len, r = b + (v - b) * j / len;
        if ((q >> 4) == (u >> 4) && (r >> 4) == (v >> 4))
            break;
        if (level == 2 && elevation(r) > elevation(b) + 4)
            return 1;
        int t = tile(q, r);
        if (t && t != WATER + 1)
            return 1;
    }
    return 0;
}
void listen(void) {
    int best = 0, id = 0, rank = 0;
    for (int i = 0; i < data[4]; i++) {
        int p = 320 + 4 * i, a = center(data[p]), b = center(data[p + 1]), r = data[p + 2];
        int s = 255 - dist(a - x, b - z) * 3 / 2;
        if (level == 4 && !poweroff)
            s -= 65;
        if (route == 2 && poweroff && r != 5)
            s = 0;
        if (s > 0 && blocked(x, z, a, b))
            s /= 2;
        int score = s + (r == radio ? 15 : 0);
        if (s > 0 && score > rank) {
            best = s;
            id = r;
            rank = score;
        }
    }
    radio = id;
    signal = clamp(best, 0, 255);
    if (clock30 >= calltime) {
        calltime = clock30 + 180 + (clock30 & 31);
        int i = id + 3;
        if (id && lba[i] && GET(MEDIA_GEN) == media) {
            W(V2_GATE, 22);
            if (!asm_stream(lba[i], (sizes[i] + 511) >> 9, 0, 48)) {
                W(V2_START, 0);
                W(V2_START_H, 0);
                W(V2_END, sizes[i]);
                W(V2_END_H, 0);
                // Overdrive and coarser sample hold on the receiver alone.
                W(V2_DRIVE, 24);
                W(V2_CRUSH, signal < 130 ? 0x0205 : 0x0104);
                W(V2_FILTER, 60 + signal / 2);
                W(V2_GATE, 21);
            }
        }
        playing = id;
        spoken = 115;
    }
}
void sound(void) {
    int running = mode == PLAY;
    int receiving = running && radio && playing == radio && spoken && radioVolume && lba[radio + 3];
    int power = running ? 20 + revs / 2 : mode == START ? age / 2 : mode == REPAIR ? 24 : 0;
    int pitch = 840 + revs * 43;
    W(V0_FREQ_A, pitch);
    W(V0_FREQ_B, pitch * 2 + 47);
    W(V0_FILTER, 24 + revs * 2);
    gain(0, (receiving ? power * 2 / 3 : power) * fxVolume);

    // Two slow gust cycles. Rain opens the filter in short irregular bursts.
    int gust = (128 + asm_sin(clock30 * 317u) + asm_sin(clock30 * 719u)) >> 4;
    int rain = level == 3, snow = level == 5;
    U drops = (clock30 * 40503u) ^ (clock30 * 253u);
    int splash = rain && (drops & 8) ? (drops >> 12) : 0;
    int air = rain ? 22 + splash : (snow ? 30 : 14) + gust + revs / 4;
    int hiss = signal && radioVolume ? (260 - signal) * radioVolume / 24 : 0;
    int wind = running ? air * fxVolume : 0;
    if (receiving)
        wind /= 2;
    W(V1_FILTER, wind ? (rain ? 94 + splash * 7 : 14 + gust) + hiss : 78);
    W(V1_MIX, snow && wind ? 14 : 0);
    W(V1_FREQ_B, 4800 + gust * 70);
    W(V1_PAN, wind ? 104 + gust * 3 : 128);
    gain(1, running ? wind + hiss : 0);
    W(X_INDEX, 528);
    W(X_DATA, 255 - (mode == PLAY && radio == playing && spoken && !(signal < 100 && (clock30 & 8))
                         ? signal * radioVolume / 4
                         : 0));
}
void locate(void) {
    home = dist(x - 200, z - 40);
    target = 32 + step * 24;
    if (level == 7 && step == 1) {
        if (dist(x - 296, z - 168) < dist(x - 104, z - 168))
            target += 24;
    }
    locked = step < data[3] && !(route == 1 && step == 5);
    action = locked ? data[target + 2] : 0;
    tx = locked ? center(data[target]) : 200;
    tz = locked ? center(data[target + 1]) : 344;
    data[512 + 21 * 24 + 12] = locked ? GATE + 1 : 0;
    if (tracking) {
        tx = 200;
        tz = 40;
    }
    range = dist(tx - x, tz - z);
    side = right(tx - x, tz - z);
    along = front(tx - x, tz - z);
}
// Validate the exact record layout before interpreting its counts or labels.
int loadsector(void) {
    // Finish reads of the outgoing skyline before replacing bank 6.
    if (finish_gpu() || GET(MEDIA_GEN) != media || asm_stream(horizon[level], 128, 0, 38) ||
        asm_stream(lba[28 + level], 4, (int)data, 16) ||
        (U)asm_crc((int *)data, 1024) != sector_crc[level] || data[6] > 90)
        return 1;
    for (int i = 0; i < data[6]; i++) {
        siteX[i] = center(data[1088 + i * 3]);
        siteZ[i] = center(data[1089 + i * 3]);
        siteHeight[i] = elevation(siteZ[i]);
    }
    return 0;
}
void enter(int restore) {
    if (restore) {
        level = checkpoint[2];
        step = checkpoint[3];
        hull = checkpoint[4];
        ammo = checkpoint[5];
        logs = checkpoint[6];
        endings = checkpoint[7];
    }
    if (loadsector() || data[0] != 'L' || data[1] != 'V' || data[2] != '1' || data[7] != level ||
        data[3] > 12 || data[4] > 8 || data[5] > 6 || data[6] > 90 || step > data[3]) {
        fail = 20;
        return;
    }
    poweroff = restore ? checkpoint[14] : 0;
    alert = restore ? checkpoint[15] : 0;
    if (level == 7 && step == 1)
        alert = 0;
    revs = echoTime = reportTime = 0;
    tracking = damage = supplied = boom = 0;
    asm_clear(blast, 6, 0);
    trailHead = trailCount = 0;
    px = 3200;
    pz = 640;
    x = 200;
    z = 40;
    cs = 64;
    sn = yaw = speed = age = flash = sweep = clock30 = 0;
    reload = playing = spoken = radio = signal = route = 0;
    calltime = 4;
    ax = 160;
    ay = 76;
    for (int i = 0; i < 7; i++)
        life[i] = 0;
    for (int i = 0; i < data[5]; i++) {
        ex[i] = center(data[352 + i * 4]);
        ez[i] = center(data[353 + i * 4]);
        hp[i] = restore ? checkpoint[8 + i] : (level == 6 && i == 2 ? 4 : 2);
        cool[i] = 65;
    }
    for (int j = 0; j < step; j++) {
        int p = 32 + j * 24;
        if (data[p + 2] == 16)
            data[512 + data[p] + 24 * data[p + 1]] = 0;
    }
    if (level == 6 && poweroff)
        data[512 + 8 * 24 + 14] = 0;
    locate();
    mode = START;
    if (!restore)
        save();
}
void input(void) {
    int k;
    key = 0;
    if (GET(KEY_OVERFLOW)) {
        asm_clear(held, 256, 0);
        W(KEY_OVERFLOW, 0);
    }
    while ((k = fm_key())) {
        int a = k & 511;
        if (k < 0)
            held[a] = 0;
        else {
            if (!held[a])
                key = a;
            held[a] = 1;
        }
    }
    int u = GET(MX) >> 1, v = GET(MY) >> 1;
    k = GET(BUTTONS);
    click = k & ~buttons;
    buttons = k;
    if (mode == PLAY && v < 150 && (mx != u || my != v || click)) {
        ax = clamp(u, 12, 307);
        ay = clamp(v, 12, 137);
    }
    mx = u;
    my = v;
}
void hurt(int d) {
    hull -= d;
    flash = 10;
    effect(0);
    if (hull <= 0) {
        hull = 0;
        mode = DEAD;
    }
}
int shotz;
void fire(int i, int a, int b, int dx) {
    bx[i] = a;
    bz[i] = b;
    vx[i] = dx;
    vz[i] = shotz;
    life[i] = 28;
    alt[i] = 8 * elevation(b);
    rise[i] = i ? 1 : (76 - ay) / 2 + 1;
}
int friendly(int i) { return route == 1 && i < 2; }
int dormant(int i) {
    if (level == 7)
        return !route || poweroff;
    if ((level == 1 || level == 6) && i == data[5] - 1)
        return !alert;
    return 0;
}
// Sweep returns share the gun channel. Never interrupt a report or blast.
void ping(int pan, int returning) {
    if (boom || reportTime)
        return;
    W(V3_PAN, pan);
    W(V3_WAVES, 0);
    W(V3_FREQ_A, returning ? 14080 : 18400);
    W(V3_ATTACK, 65);
    W(V3_DECAY, returning ? 3300 : 5200);
    W(V3_FILTER, 190);
    W(V3_DRIVE, 0);
    gain(3, (returning ? 18 : 26) * fxVolume);
    W(V3_GATE, 1);
}
void scan(void) {
    echoTime = 0;
    sweep = 180;
    ping(128, 0);
    int nearest = 400;
    for (int i = 0; i < data[5]; i++) {
        if (!hp[i] || dormant(i))
            continue;
        int a = ex[i] - x, b = ez[i] - z;
        int u = right(a, b), d = front(a, b), rangeTo = dist(a, b);
        if (absval(u) < 168 && absval(d) < 160 && rangeTo < nearest) {
            nearest = rangeTo;
            echoTime = 8 + nearest / 8;
            echoPan = 128 + u / 2;
        }
    }
}
void combat(void) {
    if (level == 1 && dist(x - 296, z - 232) < 115)
        alert = 1;
    if (level == 6 && !poweroff && dist(x - 200, z - 200) < 100)
        alert = 1;
    if (!reload && ammo && (held[480] || held['F'] || ((buttons & 1) && my < 150))) {
        ammo--;
        reload = 24;
        effect(0);
        int u = ax - 160;
        shotz = (cs * 8 - sn * u / 16) / 64;
        fire(0, x, z, (sn * 8 + cs * u / 16) / 64);
    }
    for (int i = 0; i < data[5]; i++) {
        if (!hp[i] || friendly(i) || dormant(i))
            continue;
        int a = ex[i], b = ez[i], d = dist(x - a, z - b);
        if (clock30 % 4 == 0) {
            int u = a + ((clock30 & 128) ? 1 : -1);
            if (!tile(u, b))
                ex[i] = u;
        }
        if (cool[i])
            cool[i]--;
        if (!cool[i] && d < ((level == 4 && !poweroff) || sweep > 155 ? 145 : 105) && d > 0 &&
            home > 32 && !blocked(a, b, x, z)) {
            shotz = (z - b) * 6 / d;
            fire(i + 1, a, b, (x - a) * 6 / d);
            cool[i] = 88;
        }
    }
    for (int i = 0; i <= data[5]; i++) {
        if (!life[i])
            continue;
        life[i]--;
        bx[i] += vx[i];
        bz[i] += vz[i];
        alt[i] += rise[i];
        if (!i && !(life[i] & 3))
            rise[i]--;
        int a = bx[i], b = bz[i];
        int obstacle = tile(a, b);
        if (obstacle == WATER + 1)
            obstacle = 0;
        if (obstacle || alt[i] < 8 * elevation(b) - 32) {
            if (!i && obstacle == PYLON + 1 && alt[i] >= -32 && alt[i] < 130) {
                int hit = 512 + (b >> 4) * 24 + (a >> 4);
                if (level == 6 ||
                    (action == 16 && !tracking && hit == 512 + (tz >> 4) * 24 + (tx >> 4))) {
                    data[hit] = 0;
                    effect(4400);
                    if (level == 6) {
                        poweroff = 1;
                        alert = 0;
                    } else {
                        step++;
                        locate();
                        if (action != 16 && level != 7)
                            poweroff = 1;
                    }
                }
            }
            life[i] = 0;
            continue;
        }
        if (i) {
            if (home > 32 && dist(a - x, b - z) < 9) {
                life[i] = 0;
                impactX = -vx[i];
                impactZ = -vz[i];
                hurt(level == 6 && i == 3 ? 20 : 12);
            }
        } else
            for (int j = 0; j < data[5]; j++) {
                if (!friendly(j) && !dormant(j) && hp[j] &&
                    absval(alt[i] - 8 * elevation(b)) < 40 && dist(a - ex[j], b - ez[j]) < 10) {
                    hp[j]--;
                    life[i] = 0;
                    if (hp[j])
                        effect(1200);
                    else
                        detonate(j);
                    break;
                }
            }
    }
}
void drive(void) {
    yaw += ((held['D'] || held[335]) - (held['A'] || held[336])) * 512;
    sn = asm_sin(yaw);
    cs = asm_sin(yaw + 16384);
    int want = (held['W'] || held[338]) * 20 - (held['S'] || held[337]) * 12;
    speed += clamp(want - speed, -2, 2);
    if (held[32])
        speed = 0;
    if (level == 2 && elevation(z) > 0)
        speed = clamp(speed, -10, 16);
    int a = px + sn * speed / 64, b = pz + cs * speed / 64;
    if (!tile(a >> 4, z))
        px = a;
    x = px >> 4;
    if (!tile(x, b >> 4))
        pz = b;
    z = pz >> 4;
    int last = (trailHead + 31) & 31;
    if (!trailCount || dist(x/4 - trailX[last], z/4 - trailZ[last]) >= 3) {
        trailX[trailHead] = x/4;
        trailZ[trailHead] = z/4;
        trailHead = (trailHead + 1) & 31;
        if (trailCount < 32)
            trailCount++;
    }
    ax = clamp(ax + (held['K'] - held['J']) * 4, 12, 307);
    ay = clamp(ay + (held['U'] - held['I']) * 3, 12, 137);
    locate();
}
void tick(void) {
    // Clover envelopes keep running when the cockpit is paused.
    if (reportTime)
        reportTime--;
    if (boom) {
        boom--;
        W(V3_FILTER, 26 + boom * boom);
    }
    if (age < 30000)
        age++;
    int load = mode == START ? age / 3 : mode == REPAIR ? 10 : mode == PLAY ? absval(speed) : 0;
    if (mode == PLAY && (held['A'] || held['D'] || held[335] || held[336]))
        load += 4;
    revs += clamp(load - revs, -1, 2);
    if (mode == START) {
        if (age == 44) {
            mode = PLAY;
            age = 0;
        }
        return;
    }
    if (mode == REPAIR) {
        hull = service + (100 - service) * age / 75;
        if (age == 75)
            mode = BAY;
        return;
    }
    if (mode != PLAY)
        return;
    for (int i = 0; i < data[5]; i++)
        if (blast[i])
            blast[i]--;
    clock30++;
    if (clock30 >= 30000) {
        clock30 = 0;
        calltime = 0;
    }
    if (reload)
        reload--;
    if (flash)
        flash--;
    if (sweep)
        sweep--;
    if (echoTime && !--echoTime)
        ping(echoPan, 1);
    if (spoken)
        spoken--;
    if (notice)
        notice += notice > 0 ? -1 : 1;
    if (damage)
        damage--;
    if (supplied)
        supplied--;
    drive();
    int ground = data[512 + (z >> 4) * 24 + (x >> 4)];
    if (ground == CACHE + 1) {
        ammo = 24;
        supplied = 40;
    }
    if (ground == MINE + 1 && !damage) {
        impactX = impactZ = 0;
        hurt(12);
        damage = 50;
    }
    if (mode == PLAY)
        combat();
    if (!(clock30 & 3))
        listen();
    if (mode == PLAY && !locked && dist(x - 200, z - 344) < 11) {
        if (level < 7) {
            level++;
            step = 0;
            if (ammo < 12)
                ammo = 12;
            enter(0);
        } else {
            endings |= route;
            copy(savebuf, checkpoint);
            commit();
            mode = END;
            effect(route == 1 ? 9900 : 2000);
        }
    }
}
// Newly recovered field records print once. Archive browsing is immediate.
char printLine[RECORD_BYTES];
int printing, printed, strike;
void printRecord(void) {
    if (!printing || boom)
        return;
    const char *message = record(readlog);
    int c = message[printed];
    printLine[printed++] = c;
    printLine[printed] = 0;
    strike = c > 32;
    if (!message[printed])
        printing = 0;
}
void keyClick(void) {
    // A short filtered noise burst fits between two 60 Hz page flips.
    W(V3_PAN, 128);
    W(V3_WAVES, 4);
    W(V3_FILTER, 135);
    W(V3_DRIVE, 0);
    W(V3_ATTACK, 5);
    W(V3_DECAY, 128);
    gain(3, 24 * fxVolume);
    W(V3_GATE, 1);
}
void control(void) {
    int ok = key == 13 || key == 32;
    if (mode == TITLE) {
        if (key == '1' || ok) {
            level = step = logs = 0;
            hull = 100;
            ammo = 24;
            enter(0);
        } else if (key == '2' && generation)
            enter(1);
        else if (key == '3') {
            mode = HELP;
            back = TITLE;
        } else if (key == '4' && logs) {
            mode = LOG;
            back = TITLE;
            readlog = logs;
        } else if (key == '5')
            mode = CREDITS;
    } else if (mode == PLAY) {
        back = PLAY;
        if (key == 'M')
            mode = MAP;
        if (key == 'T') {
            tracking = !tracking;
            locate();
        }
        if (key == 27)
            mode = PAUSE;
        if (key == 'L' && logs) {
            mode = LOG;
            readlog = logs;
        }
        if (key == 'R' && !sweep)
            scan();
        if (key == 'E' || (click & 2)) {
            if (home < 26) {
                mode = BAY;
                speed = 0;
                notice = 0;
            } else if (!tracking && locked && range < 29 && action != 16) {
                if (action == 18 || action == 19) {
                    mode = CHOICE;
                    choice = action - 17;
                    return;
                }
                if (action == 20)
                    poweroff = 1;
                if (action < 16) {
                    logs = action;
                    readlog = logs;
                    mode = LOG;
                    printed = 0;
                    printLine[0] = 0;
                    printing = 1;
                }
                step++;
                speed = 0;
                if (mode != LOG)
                    effect(9000);
                locate();
                if (logs == 15 && !route)
                    save();
            }
        }
    } else if (mode == CHOICE) {
        if (key == 27)
            mode = PLAY;
        if (key == 'Y') {
            route = choice;
            step = route == 1 ? 3 : 5;
            mode = PLAY;
            locate();
            effect(7700);
        }
    } else if (mode == BAY) {
        if (key == '1') {
            service = hull;
            age = 0;
            mode = REPAIR;
            effect(3400);
        }
        if (key == '2')
            save();
        if (key == '3')
            ammo = 24;
        if (key == 27 || key == '4' || ok) {
            mode = PLAY;
            tracking = 0;
            locate();
        }
    } else if (mode == LOG) {
        if (key == 32 && printing) {
            printing = 0;
        } else if (key == 'A' && readlog > 1) {
            printing = 0;
            readlog--;
        } else if (key == 'D' && readlog < logs) {
            printing = 0;
            readlog++;
        } else if (key == 27 || key == 'L' || ok) {
            printing = 0;
            mode = back;
        }
    } else if (mode == HELP) {
        if (key == 'M')
            mute = !mute;
        if (key == '1')
            volume = (volume + 1) % 5;
        if (key == '2')
            radioVolume = (radioVolume + 1) % 5;
        if (key == '3')
            fxVolume = (fxVolume + 1) % 5;
        if (key == '4')
            subtitles = !subtitles;
        W(MASTER, mute ? 0 : 55 * volume);
        if (key == 27 || ok)
            mode = back;
    } else if (mode == PAUSE) {
        if (key == '1') {
            back = PAUSE;
            mode = HELP;
        }
        if (key == '2')
            enter(1);
        if (key == 27 || ok)
            mode = PLAY;
    } else if (mode == DEAD) {
        if (ok)
            enter(1);
    } else if (mode == MAP) {
        if (ok || key == 'M' || key == 27)
            mode = PLAY;
    } else if (mode == END || mode == CREDITS) {
        if (key == 13 || key == 27) {
            if (mode == END) {
                enter(1);
                level = step = route = poweroff = tracking = 0;
                if (loadsector())
                    fail = 20;
                locate();
            }
            mode = TITLE;
        }
    }
}
#include "render.h"
int fm_main(void) {
    W(CURSOR, 0);
    W(STRIDE, 0);
    W(MODE, 1);
    asm_palette(palette);
    media = GET(MEDIA_GEN);
    journal();
    hull = 100;
    ammo = 24;
    if (loadsector())
        return 22;
    x = 200;
    z = 40;
    cs = 64;
    ax = 160;
    ay = 76;
    logs = checkpoint[6];
    endings = checkpoint[7];
    locate();
    motor();
    fm_start_worker();
    U last = GET(SAMPLES);
    while (!fail) {
        input();
        control();
        if (fail)
            return fail;
        // With no input action or simulation step, only the HUD can
        // change (e.g. mouse aim). The last scene is still in near RAM.
        int reuse = frames && !key && !click;
        U now = GET(SAMPLES);
        while ((U)(now - last) >= 735) {
            if (mode == PLAY)
                reuse = 0;
            tick();
            if (fail)
                return fail;
            last += 735;
        }
        page = 1 + (frames & 1);
        if (!reuse)
            camera();
        fm_send(reuse ? page + 2 : page);
        sound();
        asm_hud(page);
        hud();
        fail = finish_gpu();
        if (fm_recv() != page)
            return 23;
        if (fail)
            return fail;
        fail = asm_submit();
        if (strike) {
            keyClick();
            strike = 0;
        }
        pendingPage = page;
        frames++;
    }
    return fail;
}
