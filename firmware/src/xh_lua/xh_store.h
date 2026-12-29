/* One read-only pack of files (images, main.lua) kept in flash and replaced as a whole over USB. */
#ifndef XH_STORE_H
#define XH_STORE_H
#include <stddef.h>
#include <stdint.h>
int store_valid(void);
const uint8_t *store_find(const char *name, size_t *len); /* NULL when missing; points into mapped flash */
int store_begin(uint32_t len, uint32_t crc);              /* 0 on success; the old pack is gone afterwards */
int store_write(uint32_t off, const uint8_t *data, uint32_t len); /* sequential */
uint32_t store_got(void);
int store_end(void);
/* One saved block, survives power-off and pack installs. */
#define SAVE_MAX 4080u
const uint8_t *save_read(uint32_t *len); /* NULL when nothing was saved; valid until the next save */
int save_write(const uint8_t *data, uint32_t len); /* 0 on success */
uint32_t xh_crc32(const uint8_t *p, uint32_t len);
#endif
