#include "fm16.h"
#include "layout.h"
typedef unsigned U;
#define W(n, v) fm_write(FM_##n, v)
#define GET(n) fm_read(FM_##n)
int asm_file(int op, void *p, int n);
void asm_clear(void *p, int n, int v);
void asm_box(int x, int y, int w, int ht);
void asm_text(int x, int y, const char *s, int color);
void asm_icon(int x, int y, int k);
void asm_wipe(void);
int asm_stream(int lba, int count, int lo, int hi);
void asm_palette(int *p);
int asm_crc(int *p, int n);
#define text(x, y, s) asm_text(x, y, s, 0)
#define gold(x, y, s) asm_text(x, y, s, 128)
#define box(x, y, w, h, c) asm_box(x, y, w, 256 * (h) + (c))
#define upload(p, d, n) fm_blit((fm_byte *)(p), d, n)
enum {
    TITLE,
    OPTIONS,
    CREDITS,
    SCORES,
    NEW,
    INTRO,
    SEA,
    REEL,
    HOLD,
    PORT,
    PAUSE,
    RESTORE,
    WIN,
    END,
    SINK,
    CHART,
    ERROR
};
enum {
    LEVEL = 6,
    CASH,
    HULL,
    AMMO,
    ROD,
    ENGINE,
    GUN,
    CAP,
    RACK,
    CAUGHT,
    EARNED,
    POINTS,
    SERIAL,
    PX = 24,
    PY,
    VX,
    VY,
    DIR,
    SEED,
    TIMER,
    HP,
    BX,
    BY,
    AI,
    COUNT,
    TX,
    TY,
    TURN,
    GRACE,
    COOL,
    RELOAD,
    AGE,
    DAMAGE,
    BEARING,
    SALVAGE,
    SPOTS = 60,
    MINES = 110,
    CARGO = 200
};
int g[384], backup[384], meta[1024], scores[16];
#define G(i) g[i]
#define level G(LEVEL)
#define px G(PX)
#define py G(PY)
#define hp G(HP)
#define ai G(AI)
#define age G(AGE)
#define bx G(BX)
#define by G(BY)
#define width (meta[256] * 16)
#define height (meta[257] * 16)
int routing, chartPage, markedSchool;
int hover, mode, prev, frame, camx, camy, port, spot, mx, my, buttons, click, up, key, locked;
int slot, generation, media, notice, selected, muted, quiet, track, cue, sfx, soundtime;
int held[340], numstr[4], work, ack, steps, blow, strike, flash, burst, ex, ey, shot, sx, sy, dx,
    dy;
int fish, drag, rotation, origin, progress, miss, angle, targetArc, holdfrom, ending;
int sint[64] = {0,   6,   12,  19,  24,  30,  36,  41,  45,  49,  53,  56,  59,  61,  63,  64,
                64,  64,  63,  61,  59,  56,  53,  49,  45,  41,  36,  30,  24,  19,  12,  6,
                0,   -6,  -12, -19, -24, -30, -36, -41, -45, -49, -53, -56, -59, -61, -63, -64,
                -64, -64, -63, -61, -59, -56, -53, -49, -45, -41, -36, -30, -24, -19, -12, -6};
int sn(int a) { return sint[a & 63]; }
int cs(int a) { return sn(a + 16); }
int absval(int x) { return x < 0 ? -x : x; }
int clamp(int x, int a, int b) {
    if (x < a)
        return a;
    if (x > b)
        return b;
    return x;
}
int dist(int x, int y) {
    x = absval(x);
    y = absval(y);
    return x > y ? x + y / 2 : y + x / 2;
}
int rng(int n) {
    U a = (U)G(SEED) * 25173u + 13849u;
    G(SEED) = a;
    return (a >> 2) % (U)n;
}
void number(int x, int y, U n) {
    char *p = (char *)numstr + 7;
    *p = 0;
    do {
        *--p = 48 + n % 10;
        n /= 10;
    } while (n);
    gold(x, y, p);
}
void panel(int x, int y, int w, int h) {
    box(x, y, w, h, 1);
    box(x, y, w, 1, 9);
    box(x, y + h - 1, w, 1, 3);
}
// Map IDs are persistent. Chapter numbers are presentation order.
int voyage[10] = {0,1,2,6,3,7,8,4,9,5};
int chapter(int id) {
    for (int i = 1; i <= 9; i++)
        if (voyage[i] == id)
            return i;
    return 0;
}
const char *name(int l) {
    if (l == 6) return "TRADE WINDS";
    if (l == 7) return "WRECKWATER";
    if (l == 8) return "THE RAINLINE";
    if (l == 9) return "THE DROWNED CROWN";
    if (l == 1)
        return "SUNSPUN LAGOON";
    if (l == 2)
        return "CORAL MAZE";
    if (l == 3)
        return "EMBER ISLES";
    if (l == 4)
        return "SERPENT'S REACH";
    return "THE HOLLOW ATOLL";
}
const char *beast(void) {
    if (level == 6) return "MAKO";
    if (level == 7) return "IRONJAW";
    if (level == 8) return "WAKE HUNTER";
    if (level == 9) return "CROWN RAY";
    if (level == 1)
        return "REEF SHARK";
    if (level == 2)
        return "HAMMERHEAD";
    if (level == 3)
        return "GREAT WHITE";
    if (level == 4)
        return "SEA SERPENT";
    return "KRAKEN";
}
void input(void) {
    int k;
    key = 0;
    if (GET(KEY_OVERFLOW)) {
        asm_clear(held, 340, 0);
        W(KEY_OVERFLOW, 0);
    }
    while ((k = fm_key())) {
        int a = k & 511;
        if (a < 340) {
            if (k < 0)
                held[a] = 0;
            else {
                if (!held[a])
                    key = a;
                held[a] = 1;
            }
        }
    }
    mx = GET(MX);
    my = GET(MY);
    k = GET(BUTTONS);
    click = k & ~buttons;
    up = buttons & ~k;
    buttons = k;
    if (!buttons)
        locked = 0;
}
void go(int m) {
    prev = mode;
    mode = m;
    selected = 0;
    locked = 1;
    key = click = up = 0;
}
int confirm(void) { return key == 32 || key == 13; }
int hit(int x, int y, int w, int h) {
    return mx >= x * 8 && mx < (x + w) * 8 && my >= y * 8 && my < (y + h) * 8;
}
#include "sound.h"
#include "video.h"
#include "files.h"
#include "sea.h"
#include "market.h"
#include "scene.h"
#include "menus.h"
int fm_main(void) {
    media = GET(MEDIA_GEN);
    fm_start_worker();
    W(CURSOR, 0);
    fm_mode(4);
    journal();
    scorefile(1);
    load(0);
    for (;;) {
        input();
        frame = (frame + 1) & 16383;
        if (notice > 0)
            notice--;
        if (notice < 0)
            notice++;
        if (mode == SEA || mode == REEL)
            play();
        else if (mode == HOLD || mode == PORT)
            market();
        else
            menu();
        present();
    }
    return 0;
}
