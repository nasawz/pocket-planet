/* What xh_core.c needs from the platform. Implemented by xh_port_ws63.c (device) and lua-tools/sim.c (PC). */
#ifndef XH_PORT_H
#define XH_PORT_H
#include <stddef.h>
#include <stdint.h>
#define XH_W 240
#define XH_H 240
#define XH_KEYS 3 /* 0: volume -, 1: M, 2: volume + */
uint32_t xh_millis(void);
uint32_t xh_micros(void); /* only its unpredictable low bits matter */
void xh_sleep(uint32_t ms);
int xh_key_down(int key);
/* w x h block of big-endian RGB565; data must stay valid during the call */
void xh_flush(int x, int y, int w, int h, const uint8_t *data);
void xh_backlight(int percent); /* 0 also puts the panel to sleep; drawing still works and shows on waking */
int xh_battery_mv(void); /* at the cell, 0 when it cannot be read. Takes about 30 ms */
void xh_idle_sleep(int on); /* stop the CPU while nothing runs */
void xh_tx(const char *data, size_t len);
int xh_rx(uint8_t *buf, int max); /* non-blocking, returns bytes read */
/* voice chip */
void xh_voice_tx(const uint8_t *data, size_t len);
int xh_voice_rx(uint8_t *buf, int max); /* non-blocking */
uint32_t xh_lock(void); /* short sections shared by the Lua and sound threads */
void xh_unlock(uint32_t state);
void *xh_realloc(void *ptr, size_t old_size, size_t new_size); /* new_size 0 frees */
void xh_sysmem(uint32_t *free_bytes, uint32_t *largest); /* system heap */
/* Flash area for the pack. Offsets are relative to the area and checked by the port. */
#define XH_FLASH_SIZE (320u * 1024u)
#define XH_SAVE_SIZE  (8u * 1024u) /* at the end: two sectors for save(), kept when a pack is installed */
#define XH_PACK_SIZE  (XH_FLASH_SIZE - XH_SAVE_SIZE)
const uint8_t *xh_flash(void); /* memory mapped */
int xh_flash_erase(uint32_t off); /* one 4 KB sector, 0 on success */
int xh_flash_write(uint32_t off, const uint8_t *data, uint32_t len);
void xh_flash_sync(void); /* make writes visible through xh_flash() */
void xh_main(void); /* never returns */
#endif
