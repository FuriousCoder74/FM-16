#include "fm16.h"

/* Indexed8 bars. Upload one row at a time from near RAM. */
static fm_byte line[320];

int fm_main(void) {
    fm_mode(1);
    fm_write(FM_PAL,0);
    for (fm_word i=0;i<32;++i)
        fm_write(FM_COLOR,(i<<11) | ((31-i)<<6) | i);
    for (fm_word y=0;y<200;++y) {
        for (fm_word x=0;x<320;++x)
            line[x] = ((x+y)>>3)&31;
        if (fm_blit(line,y*320,320)) return 1;
    }
    while (!fm_key()) fm_wait(1152);
    return 0x600d;
}
