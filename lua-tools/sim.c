/* PC simulator: same xh_core.c / xh_gfx.c / Lua as the device. The serial port is a pty.
 * stdin commands: "key <0-2> <0|1>", "shot <file.ppm>", "quit". */
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#ifdef __APPLE__
#include <util.h>
#else
#include <pty.h>
#endif
#include "xh_port.h"
#include "xh_sound.h"
static unsigned char shown[XH_W * XH_H * 2];
static volatile int keys[XH_KEYS]; static int pty; static volatile int light;
static size_t heap, peak; static pthread_mutex_t heap_lock = PTHREAD_MUTEX_INITIALIZER, lock = PTHREAD_MUTEX_INITIALIZER;
uint32_t xh_millis(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint32_t)(t.tv_sec * 1000 + t.tv_nsec / 1000000); }
uint32_t xh_micros(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint32_t)(t.tv_nsec / 1000 + t.tv_sec * 1000000); }
void xh_sleep(uint32_t ms) { usleep((ms < 10 ? 10 : ms) * 1000); } /* the device ticks at 10 ms */
int xh_key_down(int k) { return keys[k]; }
static volatile long sent;
void xh_flush(int x, int y, int w, int h, const uint8_t *d) { if (x < 0 || y < 0 || w < 1 || h < 1 || x + w > XH_W || y + h > XH_H) abort();
    for (int j = 0; j < h; j++) memcpy(shown + ((y + j) * XH_W + x) * 2, d + j * w * 2, (size_t)w * 2); sent += w * h * 2; }
/* flash model: writes can only clear bits, like the real chip */
static unsigned char flash[XH_FLASH_SIZE]; static const char *flash_file;
static void save(void) { if (flash_file) { FILE *f = fopen(flash_file, "wb"); fwrite(flash, 1, sizeof flash, f); fclose(f); } }
const uint8_t *xh_flash(void) { return flash; }
int xh_flash_erase(uint32_t o) { if (o % 4096 || o >= XH_FLASH_SIZE) abort(); memset(flash + o, 255, 4096); save(); return 0; }
int xh_flash_write(uint32_t o, const uint8_t *d, uint32_t n) { if (o + n > XH_FLASH_SIZE) abort(); for (uint32_t i = 0; i < n; i++) flash[o + i] &= d[i]; if (o == 0) save(); return 0; }
void xh_flash_sync(void) { save(); }
void xh_backlight(int p) { light = p; }
static volatile int battery = 3990; int xh_battery_mv(void) { return battery; } void xh_idle_sleep(int on) { (void)on; }
void xh_tx(const char *d, size_t n) { while (n) { ssize_t k = write(pty, d, n); if (k <= 0) return; d += k; n -= (size_t)k; } }
int xh_rx(uint8_t *b, int max) { ssize_t n = read(pty, b, (size_t)max); return n > 0 ? (int)n : 0; }
void *xh_realloc(void *p, size_t o, size_t n) {
    pthread_mutex_lock(&heap_lock); void *q = NULL; if (n) { q = malloc(n); if (p) memcpy(q, p, o < n ? o : n); }
    if (p) free(p); heap = heap - (p ? o : 0) + n; if (heap > peak) peak = heap; pthread_mutex_unlock(&heap_lock); return q; }
void xh_sysmem(uint32_t *f, uint32_t *m) { *f = 200000; *m = 200000; }
uint32_t xh_lock(void) { pthread_mutex_lock(&lock); return 0; }
void xh_unlock(uint32_t s) { (void)s; pthread_mutex_unlock(&lock); }
/* Voice chip model. mode 0: normal, 1: deaf until woken, 2: dead, 3: stops asking after two blocks until started again.
 * As measured: asks 50 ms after the start and 25 ms after each block, repeats every 100 ms until fed, reports 020D 160 ms
 * after the end and ignores a start for 350 ms after the end. An empty buffer while streaming counts as a gap. */
static int chip_gap_block, chip_gap_ms; static int chip_mode, chip_awake, chip_on, chip_blocks, chip_gaps, chip_volume = -1, chip_greeted, chip_plays; static double chip_ask, chip_until, chip_deaf, chip_done, chip_stall; static short pcm[16000 * 60]; static int pcm_n; static unsigned char chip_out[4096]; static int chip_in_n, chip_out_at, chip_out_n;
static double now_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + t.tv_nsec / 1e9; }
static void chip_say(int cmd, int len) { unsigned char h[16] = { 0xA5, 0xA5, 0x5A, 0x5A, 0, 0, (unsigned char)cmd, (unsigned char)(cmd >> 8), (unsigned char)len, (unsigned char)(len >> 8), 0, 0, 0x78, 0x56, 0x34, 0x12 }; if (chip_out_n + 16 + len > (int)sizeof chip_out) return; memcpy(chip_out + chip_out_n, h, 16); memset(chip_out + chip_out_n + 16, 0xA5, (size_t)len); chip_out_n += 16 + len; }
void xh_voice_tx(const uint8_t *d, size_t n) {
    static uint8_t f[4200]; if (chip_mode == 2) return; memcpy(f + chip_in_n, d, n); chip_in_n += (int)n; if (chip_in_n < 16) return;
    if (f[0] != 0xA5 || f[12] != 0x78 || f[15] != 0x12) abort(); int cmd = f[6] | f[7] << 8, len = f[8] | f[9] << 8; if (len > 4096 || len % 2 && cmd == 0x020B) abort(); if (chip_in_n < 16 + len) return; if (chip_in_n != 16 + len) abort(); chip_in_n = 0; double t = now_s();
    if (cmd == 0x0114) { chip_awake = 1; if (f[16]) chip_greeted++; } if (cmd == 0x0117) chip_volume = f[16]; if (cmd == 0x0119 && f[16]) chip_volume = 0;
    if (chip_mode == 1 && !chip_awake) return;
    if (cmd == 0x0201 && t < chip_deaf) return;
    if (cmd == 0x0201) { if (!chip_on) { chip_on = 1; chip_blocks = 0; chip_until = 0; chip_plays++; } chip_ask = t + .05; }
    if (cmd == 0x020B && chip_on) { int loud = 0; for (int i = 0; i < len / 2; i++) { short v; memcpy(&v, f + 16 + i * 2, 2); loud |= v > 60 || v < -60; } static int was_loud; if (chip_blocks && t > chip_until && (loud || was_loud)) { chip_gaps++; chip_gap_block = chip_blocks + 1; chip_gap_ms = (int)((t - chip_until) * 1000); } was_loud = loud; if (pcm_n + len / 2 < (int)(sizeof pcm / 2)) { memcpy(pcm + pcm_n, f + 16, (size_t)len); pcm_n += len / 2; } double s = len / 32000.; chip_until = (chip_until > t ? chip_until : t) + s; chip_blocks++; chip_ask = chip_mode == 3 && chip_blocks == 2 ? 0 : t + .025; }
    if (cmd == 0x020C && chip_on) { chip_on = 0; chip_ask = 0; chip_deaf = t + .35; chip_done = t + .16; } }
int xh_voice_rx(uint8_t *b, int max) {
    static double noise, before; double t = now_s(); if (before > 0 && t - before > chip_stall) chip_stall = t - before; before = t; /* the PC kept the sound thread waiting */ if (chip_mode == 2) return 0; if (chip_on && chip_ask > 0 && t >= chip_ask) { chip_ask = t + .1; chip_say(0x020A, 4); } if (chip_done > 0 && t >= chip_done) { chip_done = 0; chip_say(0x020D, 0); } if (t - noise > .3) { noise = t; chip_say(0x0105, 37); }
    int n = 0; while (n < max && chip_out_at < chip_out_n) b[n++] = chip_out[chip_out_at++]; if (chip_out_at == chip_out_n) chip_out_at = chip_out_n = 0; return n; }
static void *voice(void *a) { (void)a; sound_task(); return NULL; }
static void *run(void *a) { (void)a; xh_main(); return NULL; }
int main(int argc, char **argv) {
    memset(flash, 255, sizeof flash); if (argc > 1) { flash_file = argv[1]; FILE *f = fopen(flash_file, "rb"); if (f) { fread(flash, 1, sizeof flash, f); fclose(f); } }
    if (argc > 2) keys[1] = 1;
    int slave; char name[128]; struct termios t; openpty(&pty, &slave, name, NULL, NULL);
    tcgetattr(slave, &t); cfmakeraw(&t); tcsetattr(slave, TCSANOW, &t);
    fcntl(pty, F_SETFL, O_NONBLOCK);
    printf("%s\n", name); fflush(stdout);
    pthread_attr_t at; pthread_t th; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 1 << 20); pthread_create(&th, &at, run, NULL); pthread_t tv; pthread_create(&tv, &at, voice, NULL);
    char line[512], f[400]; int k, d;
    while (fgets(line, sizeof line, stdin)) {
        if (sscanf(line, "key %d %d", &k, &d) == 2) keys[k] = d;
        else if (sscanf(line, "shot %399[^\n]", f) == 1) { FILE *o = fopen(f, "wb"); fprintf(o, "P6 240 240 255\n");
            for (int i = 0; i < XH_W * XH_H; i++) { int v = shown[2*i] << 8 | shown[2*i+1]; fputc((v >> 11) * 255 / 31, o); fputc(((v >> 5) & 63) * 255 / 63, o); fputc((v & 31) * 255 / 31, o); } fclose(o); }
        else if (sscanf(line, "chip %d", &k) == 1) { chip_mode = k; chip_awake = chip_on = 0; }
        else if (sscanf(line, "pcm %399[^\n]", f) == 1) { FILE *o = fopen(f, "wb"); fwrite(pcm, 2, (size_t)pcm_n, o); fclose(o); printf("ok samples=%d plays=%d gaps=%d volume=%d greeted=%d stall=%d gap_block=%d gap_ms=%d\n", pcm_n, chip_plays, chip_gaps, chip_volume, chip_greeted, (int)(chip_stall * 1000), chip_gap_block, chip_gap_ms); chip_stall = 0; chip_gap_block = chip_gap_ms = 0; fflush(stdout); pcm_n = chip_plays = chip_gaps = 0; continue; }
        else if (sscanf(line, "battery %d", &k) == 1) battery = k;
        else if (!strncmp(line, "stat", 4)) { }
        else if (!strncmp(line, "quit", 4)) break;
        printf("ok light=%d heap=%zu peak=%zu sent=%ld\n", light, heap, peak, sent); fflush(stdout); }
    _exit(0); }
