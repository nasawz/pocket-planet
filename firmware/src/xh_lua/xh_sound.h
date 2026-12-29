/* Chimes and key sounds through the CI1302 voice chip. The chip asks for sound block by block; each block is
 * computed on demand. Opening the channel takes a moment, so it stays open for some seconds after the last sound
 * and new sounds are mixed into the running stream. */
#ifndef XH_SOUND_H
#define XH_SOUND_H
#include <stddef.h>
#include <stdint.h>
#define SOUND_NOTES 12
#define SOUND_LOG   24
typedef struct {
    uint16_t ms;    /* start */
    uint16_t hz;
    uint8_t amp;    /* percent */
} sound_note_t;
typedef struct {
    uint32_t ms;
    uint16_t cmd;
    uint16_t len;
    uint8_t out; /* 1: sent, 0: received */
    uint8_t first; /* first payload byte of short commands */
} sound_log_t;
void sound_task(void); /* never returns; runs in its own thread */
/* The rest is called from the Lua thread and returns at once. */
void sound_play(const sound_note_t *notes, int count, int length_ms, int gain); /* bell; replaces what is playing */
void sound_key(const sound_note_t *notes, int count, int length_ms, int gain);  /* wood; mixed in */
void sound_open(void); /* a key went down, a sound may follow: get the channel ready */
void sound_stop(void);
/* samples per block 160..1024, how far to stay ahead of the speaker, how long to stay open after the last sound */
void sound_tune(int block, int lead_ms, int keep_ms);
typedef struct {
    int state, opens, blocks, late, ahead_ms, wait_ms; /* wait: from the last request to its first sample being sent */
} sound_stats_t;
void sound_stats(sound_stats_t *out);
void sound_volume(int level); /* chip level 0..7, 0: silent */
int sound_busy(void); /* something audible is playing or waiting */
int sound_command(uint16_t cmd, const uint8_t *data, size_t len); /* raw command for tests, 0 on success */
int sound_log(sound_log_t *out, int max); /* newest last */
#endif
