#ifndef FURY_FM16_H
#define FURY_FM16_H
#ifdef __cplusplus
extern "C" {
#endif
typedef unsigned char fm_byte;
typedef unsigned short fm_word;
typedef unsigned long fm_long;
#include <fm_registers.h>
int fm_main(void);
void fm_wait(fm_word event_mask);
fm_word fm_key(void);
fm_word fm_mode(fm_word mode);
fm_word fm_blit(const fm_byte *source, fm_word offset, fm_word bytes);
void fm_worker(void);
void fm_start_worker(void);
void fm_send(fm_word value);
fm_word fm_recv(void);
fm_word fm_core(void);
void fm_puts(const char *literal);
fm_word fm_read(fm_word offset);
void fm_write(fm_word offset, fm_word value);
#ifdef __cplusplus
}
#endif
#endif
