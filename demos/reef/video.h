// Budget 380 of 1,000 scanline slots for sprites. The framebuffer
// and two maps including their descriptors need at most 610 slots.
int batch[540], cmd[400], page, ncmd, oldx[8], oldy[8], ripple[5], vfail;
#define table (batch + 12)
#define sprites batch[0]
#define priority batch[1]
void asm_actor(int i, int x, int y, int *data);
#define sprite(i, x, y) asm_actor(i, x, y, batch)
void rect(int op, int x, int y, int rows) {
    int *p = cmd + ncmd;
    p[0] = op;
    p[1] = 10;
    p[2] = (U)y * 640u + x;
    p[3] = 1 + 4 * page + ((5 * y + (x >> 7)) >> 9);
    p[4] = op == 1 ? 72 : 64;
    p[5] = rows;
    p[6] = 640;
    p[7] = 24;
    p[8] = 0;
    p[9] = 0;
    ncmd += 10;
}
void gpu(void) {
    cmd[ncmd++] = 0;
    cmd[ncmd++] = 2;
    upload(cmd, 34304, ncmd * 2);
    W(LIST, 34304);
    W(LIST_H, 0);
    W(WORDS, ncmd);
    W(SUBMIT, 1);
    ncmd = 0;
}
void finish(void) {
    while (GET(GPU) == 1) {
    }
    if (GET(GPU) != 2)
        vfail = 1;
}
void seaFill(void) {
    for (int i = 0; i < 2; i++) {
        page = i;
        rect(1, 0, 0, 400);
        cmd[4] = 640;
        gpu();
        finish();
    }
    asm_clear(oldx, 8, 0);
}
void mirror(int id, int art, int x, int y) {
    int h = 4 * page + id;
    if (oldx[h])
        rect(1, oldx[h], oldy[h], 20);
    oldx[h] = 0;
    if (x < 37 || x > 603 || y < 0 || y > 379 || art < 0)
        return;
    oldx[h] = x - 36;
    oldy[h] = y;
    for (int j = 0; j < 5; j++) {
        rect(3, x - 32 + ripple[j], y + j * 4, 4);
        cmd[ncmd - 3] = 32768u + art * 1280u + j * 256;
        cmd[ncmd - 2] = 11;
        cmd[ncmd - 1] = 64;
    }
}
void maps(int world) {
    int w = meta[256], h = meta[257];
    table[0] = world ? 5 : 0;
    table[1] = camx;
    table[2] = camy;
    table[3] = 0;
    table[4] = 12;
    table[5] = 4 * w * h;
    table[6] = 12;
    table[7] = w + 256 * h;
    if (mode <= NEW) {
        table[0] = 5;
        table[1] = 0;
        table[2] = -206;
        table[3] = 61952u;
        table[4] = 0;
        table[5] = 63872u;
        table[6] = 0;
        table[7] = 3112;
        W(RASTER, 55000u + 4 * (frame & 63));
        W(RASTER_H, 0);
        W(RASTER_SLOTS, 1);
    }
    table[8] = 0xf01;
    table[11] = 2304 + 16000 * page;
    table[13] = 36864u;
    table[15] = 12880;
}
void display(void) {
    int offset = page * 1088;
    upload(table, offset, 32 + sprites * 16);
    upload((void *)16384, 2304 + page * 16000, 16000);
    if (ncmd) {
        gpu();
        finish();
    }
    W(BACK, 0);
    W(BACK_H, mode == CHART ? chartPage : mode <= NEW || mode == ERROR ? 1 : 1 + 4 * page);
    W(FLIP, 1);
    fm_wait(128);
    W(SPRITE_COUNT, 0);
    W(TILES, offset);
    W(SPRITES, offset + 32);
    W(SPRITE_COUNT, sprites);
    W(TILE_COUNT, 2);
    page = 1 - page;
    asm_clear(batch, 11, 0);
}
void present(void);
