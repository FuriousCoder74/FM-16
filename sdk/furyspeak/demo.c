/* Standalone keyboard test of the same producer used in Hostile System. */
#include "fm16.h"
#include "resources.h"
#include "speak.h"
#define W(n, v) fm_write(FM_##n, v)
char text[48];
fm_byte band[2560];
unsigned length;

void fm_worker(void) {
    for (;;) {
        int pitch = fm_recv();
        length = fs_render(text, pitch);
        fm_send(length);
    }
}

void printLine(const char *s, int row, int color) {
    int x = 0;
    while (s[x] && x < 48) {
        for (int j = 0; j < 5; j++) {
            int bits = glyph[(int)s[x] * 5 + j];
            for (int i = 0; i < 8; i++)
                band[i * 320 + x * 6 + j + 12] = (bits >> i) & 1 ? color : 0;
        }
        x++;
    }
    for (int i = 12 + x * 6; i < 300; i++) {
        for (int j = 0; j < 8; j++)
            band[j * 320 + i] = 0;
    }
    fm_blit(band, row * 320u, 2560);
}

int fm_main(void) {
    int n = 0, pitch = 64;
    fm_mode(1);
    W(PAL, 0);
    W(COLOR, 0x0863);
    W(COLOR, 0xffff);
    W(COLOR, 0x07ff);
    for (int y = 0; y < 200; y += 8)
        fm_blit(band, y * 320u, 2560);
    W(MASTER, 215);
    W(V3_RATE, 1486);
    W(V3_PAN, 128);
    W(V3_ATTACK, 30);
    W(V3_RELEASE, 64);
    W(V3_FILTER, 230);
    W(V3_SUSTAIN, 2030);
    printLine("FURYSPEAK / GEMINI-16", 32, 2);
    printLine("TYPE TEXT OR A NUMBER AND PRESS ENTER", 60, 1);
    printLine("UP / DOWN PITCH     ESC EXIT", 150, 2);
    fm_start_worker();
    for (;;) {
        int c = fm_key();
        while (!c) {
            fm_wait(128);
            c = fm_key();
        }
        if (c == 27)
            return 0;
        if (c == 338 && pitch > 44)
            pitch -= 4;
        if (c == 337 && pitch < 80)
            pitch += 4;
        if (c == 8 && n)
            n--;
        if (c >= 32 && c < 127 && n < 47)
            text[n++] = c;
        text[n] = 0;
        if (c == 13 && n) {
            W(V3_GATE, 22);
            fm_send(pitch);
            unsigned bytes = fm_recv();
            if (bytes) {
                W(D3_SRC, 0);
                W(D3_SRC_H, 17);
                W(D3_DST, 0);
                W(D3_DST_H, 48);
                W(D3_LEN, bytes);
                W(D3_LEN_H, 0);
                W(D3_CTRL, 1);
                while (fm_read(FM_D3_STATUS) & 1) {
                }
                if (fm_read(FM_D3_ERR))
                    return 1;
                W(V3_START, 0);
                W(V3_START_H, 0);
                W(V3_END, bytes);
                W(V3_END_H, 0);
                W(V3_GATE, 21);
            }
            printLine(text, 120, 2);
            n = 0;
            text[0] = 0;
        }
        printLine(text, 90, 1);
    }
}
