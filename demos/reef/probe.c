#include "fm16.h"
int asm_file(int op, void *buf, int size);
int data[8];
void fm_worker(void) { fm_send(fm_recv() + fm_core()); }
int fm_main(void) {
    int *p = data;
    fm_start_worker();
    fm_send(41);
    *p = fm_recv();
    fm_key();
    fm_write(FM_CURSOR, 1);
    p[1] = fm_read(FM_MX);
    fm_write(FM_V1_FREQ_A, 7040);
    fm_write(FM_V1_GATE, 1);
    if (fm_blit((fm_byte *)p, 0, 4) || asm_file(0, "SAV0.DAT", 0) || asm_file(2, p, 4) ||
        asm_file(4, p, 0) || asm_file(0, "SAV0.DAT", 0) || asm_file(1, p + 2, 4) || p[2] != 42)
        return 1;
    return 0x600d;
}
