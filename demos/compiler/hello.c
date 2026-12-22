#include "fm16.h"

volatile fm_word values[4] = {3, 5, 7, 11};
volatile fm_long total;
__attribute__((noinline))
static fm_word sum(volatile fm_word *p, fm_word n) {
    fm_word s = 0;
    for (fm_word i = 0; i < n; ++i) s += p[i];
    return s;
}
int fm_main(void) {
    fm_puts("C ON GEMINI-16\n");
    if (total != 0 || fm_read(0) != 0x4616) return 1;
    total = 65530UL + sum(values,4);
    if (total != 65556UL) return 2;
    return 0x600d;
}
