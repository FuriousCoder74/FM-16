int validmedia(void) { return GET(MEDIA) && GET(MEDIA_GEN) == media; }
int transfer(const char *name, int *p, int n, int op) {
    if (!validmedia() || asm_file(0, (void *)name, 0))
        return 0;
    int err = asm_file(op, p, n);
    return !asm_file(4, p, 0) && !err && validmedia();
}
const char *savefile(int s) { return s ? "SAV1.DAT" : "SAV0.DAT"; }
int check(int *p) {
    return p[0] == 0x5246 && p[1] == 1 && p[2] > 0 && p[2] == p[5] && p[3] == 768 &&
           p[4] == asm_crc(p + 5, 379) && p[6] >= 1 && p[6] <= 9 && p[8] > 0 && p[8] <= 5;
}
void copy(int *to, int *from, int n) {
    for (int i = 0; i < n; i++)
        to[i] = from[i];
}
void journal(void) {
    generation = 0;
    for (int s = 0; s < 2; s++) {
        if (transfer(savefile(s), backup, 768, 1) && check(backup) && backup[2] > generation) {
            generation = backup[2];
            slot = s;
            copy(g, backup, 384);
        }
    }
}
void save(void) {
    const char *f = savefile(1 - slot);
    notice = -180;
    if (GET(MEDIA) != 3 || generation == 32767)
        return;
    g[0] = 0;
    g[1] = 1;
    g[2] = generation + 1;
    g[3] = 768;
    g[5] = g[2];
    g[4] = asm_crc(g + 5, 379);
    if (!transfer(f, g, 768, 2) || !transfer(f, backup, 768, 1))
        return;
    for (int i = 0; i < 384; i++)
        if (g[i] != backup[i])
            return;
    g[0] = 0x5246;
    if (transfer(f, g, 2, 2) && transfer(f, backup, 768, 1) && check(backup)) {
        generation++;
        slot = 1 - slot;
        notice = 140;
    }
}
void scorefile(int read) {
    if (read) {
        if (!transfer("SCORE.DAT", scores, 32, 1) || scores[0] != 1 ||
            scores[1] != asm_crc(scores + 2, 14))
            asm_clear(scores, 16, 0);
    } else {
        int v = G(POINTS), l = level;
        for (int j = 2; j < 12; j += 2)
            if (scores[j] < v) {
                int a = scores[j], b = scores[j + 1];
                scores[j] = v;
                scores[j + 1] = l;
                v = a;
                l = b;
            }
        scores[0] = 1;
        scores[1] = asm_crc(scores + 2, 14);
        transfer("SCORE.DAT", scores, 32, 2);
    }
}
int asm_verify(int bank, int *expected);
int intact(int l) {
    for (int i = 0; i < (l ? 10 : 6); i++)
        if (asm_verify(i < 2 ? 48 + i : l ? (i == 2 ? 50 : 38 + i) : 31 + i, meta + 700 + i * 2))
            return 0;
    return 1;
}
void load(int l) {
    if (GET(TILE_COUNT)) {
        asm_wipe();
        panel(23, 20, 34, 8);
        gold(27, 23, "LOADING");
        text(35, 23, l ? name(l) : "REEF");
        maps(0);
        display();
    }
    stopmusic();
    W(V0_FX, 0);
    W(V3_GATE, 2);
    W(SPRITE_COUNT, 0);
    W(RASTER_SLOTS, 0);
    W(CURSOR, 0);
    int start = PACK_START + (l ? 772 + 1284 * (l - 1) : 0);
    if (!validmedia() || asm_stream(start, 4, (int)meta, 16) || asm_crc(meta, 1023) != meta[1023] ||
        meta[270] != 0x5246 || meta[271] != 1 || meta[272] != l ||
        asm_stream(start + 4, 256, 0, 48) || (l && asm_stream(start + 260, 128, 0, 50)) ||
        asm_stream(start + (l ? 388 : 260), l ? 896 : 512, 0, l ? 41 : 33) || !validmedia() ||
        !intact(l)) {
        go(ERROR);
        return;
    }
    asm_palette(meta);
    W(CUR_INDEX, 0);
    for (int j = 0; j < 64; j++)
        W(CUR_DATA, meta[600 + j]);
    W(CUR_PAL, 1);
    W(CUR_COLOR, 65535);
    W(CUR_COLOR, 0);
    W(HOT, 119);
    W(CURSOR, 1);
    W(FRONT, 0);
    W(FRONT_H, 1);
    W(TILES_H, 0);
    W(SPRITES_H, 0);
    instruments();
    soundtime = cue = 0;
    W(TILE_COUNT, 0);
    markedSchool = 0;
    routing = 0;
    camx = camy = 0;
    shot = burst = flash = port = spot = ending = 0;
    if (l) {
        seaFill();
        go(INTRO);
        cue = 1;
    } else {
        hover = -1;
        go(TITLE);
    }
    input();
}
void start(int l) {
    if (l == 1) {
        asm_clear(g, 384, 0);
        G(SEED) = 711;
        G(AMMO) = 2;
    }
    asm_clear(g + 24, 360, 0);
    level = l;
    G(HULL) = 5;
    px = 355;
    py = 363;
    G(GRACE) = 120;
    G(SEED) = 311 + l * 79 + frame;
    load(l);
    if (mode != ERROR)
        save();
}
