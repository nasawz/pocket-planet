#include "xh_sound.h"
#include "xh_port.h"
#include <math.h>
#include <string.h>

#define RATE       16000
#define PER_MS     (RATE / 1000)
#define BLOCK_MAX  1024
#define PARTIALS   4
#define OSCS       48
#define QUEUE      4
#define HEAD       16
#define STEP_MS    10
#define CHIME_LEAD 200 /* ms: chimes may start late but must not break up */

/* frequency ratio, loudness, seconds to fall to 1/1000 (see game-art/planet/sound.js) */
typedef struct {
    float partial[PARTIALS][3];
    int count;
    float attack; /* samples */
} voice_t;
static const voice_t g_bell = { { { 1, 1, 2.2f }, { 2, 0.45f, 1.5f }, { 2.76f, 0.25f, 0.9f }, { 5.4f, 0.08f, 0.35f } }, 4, 2 * PER_MS };
static const voice_t g_wood = { { { 1, 1, 0.11f }, { 2.72f, 0.4f, 0.05f }, { 5.1f, 0.18f, 0.025f } }, 3, 0.4f * PER_MS };

enum { CMD_VOLUME = 0x0117, CMD_MUTE = 0x0119, CMD_WAKE_TIME = 0x0113, CMD_WAKE = 0x0114,
    CMD_START = 0x0201, CMD_LEAVE = 0x0204, CMD_WANT = 0x020A, CMD_DATA = 0x020B, CMD_END = 0x020C, CMD_PLAYED = 0x020D,
    CMD_MIC = 0x0105, CMD_ACK = 0x0801 };

typedef struct {
    float phase, step, level, fall, attack;
    int start, end, fade; /* in samples of the stream; start == end: free */
} osc_t;
typedef struct {
    float sine[257];
    osc_t osc[OSCS];
    uint8_t frame[HEAD + BLOCK_MAX * 2];
} mixer_t;
typedef struct {
    const voice_t *voice;
    sound_note_t note[SOUND_NOTES];
    int count, length, gain, replace;
    uint32_t asked;
} request_t;

/* shared with the Lua thread, under xh_lock */
static request_t g_queue[QUEUE];
static int g_queued;
static int g_open;
static int g_stop;
static int g_level = 4;
static int g_block = 640;
static int g_lead = 70;
static int g_keep = 6000;
static volatile int g_audible;
static sound_stats_t g_stats;
static struct {
    uint16_t cmd;
    uint8_t len;
    uint8_t data[8];
} g_raw;
static int g_raw_new;
static sound_log_t g_log[SOUND_LOG];
static uint32_t g_logged;

/* only used by the sound thread */
enum { IDLE, WAIT, STREAM, DRAIN, PAUSE };
static mixer_t g_mix; /* a fixed place, so that sounds never split up the heap planets need */
static int g_state;
static uint32_t g_since;      /* when this state began */
static int g_tries;
static int g_wanted;          /* the chip waits for a block */
static uint32_t g_wanted_at;
static int g_at;              /* samples sent in this session */
static uint32_t g_clock;      /* time at which sample 0 left the speaker, as far as we can tell */
static uint32_t g_last_sound; /* last time something was asked for or audible */
static int g_sent_level;
static int g_chime_end;       /* a chime plays until this sample */

static void note_log(int out, uint16_t cmd, uint16_t len, uint8_t first)
{
    if (cmd == CMD_ACK || ((cmd == CMD_WANT || cmd == CMD_DATA) && g_at > 3 * g_block)) {
        return; /* routine: would push everything else out */
    }
    uint32_t s = xh_lock();
    g_log[g_logged % SOUND_LOG] = (sound_log_t){ xh_millis(), cmd, len, (uint8_t)out, first };
    g_logged++;
    xh_unlock(s);
}

static void put_head(uint8_t *h, uint16_t cmd, uint16_t len)
{
    static const uint8_t blank[HEAD] = { 0xA5, 0xA5, 0x5A, 0x5A, 0, 0, 0, 0, 0, 0, 0, 0, 0x78, 0x56, 0x34, 0x12 };
    memcpy(h, blank, HEAD);
    h[6] = (uint8_t)cmd;
    h[7] = (uint8_t)(cmd >> 8);
    h[8] = (uint8_t)len;
    h[9] = (uint8_t)(len >> 8);
}
static void send_cmd(uint16_t cmd, const uint8_t *data, size_t len)
{
    uint8_t buf[HEAD + 8];
    len = len > 8 ? 8 : len;
    put_head(buf, cmd, (uint16_t)len);
    if (len > 0) {
        memcpy(buf + HEAD, data, len);
    }
    note_log(1, cmd, (uint16_t)len, len > 0 ? data[0] : 0);
    xh_voice_tx(buf, HEAD + len);
}
static void send_byte(uint16_t cmd, uint8_t v)
{
    send_cmd(cmd, &v, 1);
}

/* ---------- synthesis ---------- */

/* Silence what is playing within 10 ms, without a click. */
static void hush(void)
{
    for (int i = 0; i < OSCS; i++) {
        osc_t *c = &g_mix.osc[i];
        if (c->end > g_at + 10 * PER_MS) {
            c->end = g_at + 10 * PER_MS;
            c->fade = 10 * PER_MS;
            c->start = c->start > c->end ? c->end : c->start;
        }
    }
    g_chime_end = 0;
}
static void strike(const request_t *q)
{
    int fade = q->length * PER_MS / 3;
    fade = fade > 60 * PER_MS ? 60 * PER_MS : fade;
    if (q->replace) {
        hush();
        g_chime_end = g_at + q->length * PER_MS;
    }
    for (int n = 0, i = 0; n < q->count; n++) {
        for (int k = 0; k < q->voice->count; k++) {
            const float *v = q->voice->partial[k];
            float step = (float)q->note[n].hz * v[0] / RATE;
            if (step > 0.47f) {
                continue;
            }
            while (i < OSCS && g_mix.osc[i].end > g_at) {
                i++;
            }
            if (i == OSCS) {
                return; /* far too much at once: leave the rest out */
            }
            g_mix.osc[i] = (osc_t){ 0, step, (float)q->note[n].amp / 100 * v[1] * (float)q->gain, expf(-6.9f / (v[2] * RATE)),
                q->voice->attack, g_at + q->note[n].ms * PER_MS, g_at + q->length * PER_MS, fade };
        }
    }
}
static int audible(void)
{
    for (int i = 0; i < OSCS; i++) {
        if (g_mix.osc[i].end > g_at) {
            return 1;
        }
    }
    return 0;
}
static void mix_block(int count)
{
    float mix[128];
    uint8_t *out = g_mix.frame + HEAD;
    for (int from = 0; from < count; from += 128) {
        int n = count - from < 128 ? count - from : 128;
        int now = g_at + from;
        memset(mix, 0, sizeof(mix));
        for (int o = 0; o < OSCS; o++) {
            osc_t *c = &g_mix.osc[o];
            int i = c->start > now ? c->start - now : 0;
            int stop = c->end - now < n ? c->end - now : n;
            if (i >= stop || c->level < 0.3f) {
                continue;
            }
            float ph = c->phase;
            float e = c->level;
            for (; i < stop; i++) {
                float x = ph * 256;
                int j = (int)x;
                float v = (g_mix.sine[j] + (g_mix.sine[j + 1] - g_mix.sine[j]) * (x - (float)j)) * e;
                float age = (float)(now + i - c->start);
                int left = c->end - now - i;
                v = age < c->attack ? v * age / c->attack : v;
                mix[i] += left < c->fade ? v * (float)left / (float)c->fade : v;
                ph += c->step;
                ph = ph >= 1 ? ph - 1 : ph;
                e *= c->fall;
            }
            c->phase = ph;
            c->level = e;
        }
        for (int i = 0; i < n; i++) {
            int s = (int)(mix[i] > 32767 ? 32767 : mix[i] < -32767 ? -32767 : mix[i]);
            *out++ = (uint8_t)s;
            *out++ = (uint8_t)(s >> 8);
        }
    }
}

/* ---------- talking to the chip ---------- */

static void enter(int state)
{
    g_state = state;
    g_since = xh_millis();
}
/* ms of sound the chip still has */
static int ahead(void)
{
    return g_at == 0 ? 0 : g_at / PER_MS - (int)(xh_millis() - g_clock);
}
static void want(void)
{
    if (g_state == WAIT || g_state == STREAM) {
        g_wanted = 1;
        g_wanted_at = xh_millis();
        if (g_state == WAIT) {
            enter(STREAM);
        }
    }
}

/* Incoming frames: 16 byte header, then payload. Payload is skipped: the chip also streams microphone audio. */
static void receive(void)
{
    static const uint8_t mark[4] = { 0xA5, 0xA5, 0x5A, 0x5A };
    static const uint8_t tail[4] = { 0x78, 0x56, 0x34, 0x12 };
    static uint8_t head[HEAD];
    static int got;
    static uint32_t skip;
    uint8_t buf[64];
    int n;
    while ((n = xh_voice_rx(buf, sizeof(buf))) > 0) {
        for (int i = 0; i < n; i++) {
            if (skip > 0) {
                skip--;
                continue;
            }
            head[got++] = buf[i];
            while (got > 0 && got <= 4 && memcmp(head, mark, (size_t)got) != 0) { /* resynchronise */
                got--;
                memmove(head, head + 1, (size_t)got);
            }
            if (got < HEAD) {
                continue;
            }
            got = 0;
            if (memcmp(head + 12, tail, 4) != 0) {
                continue;
            }
            uint16_t cmd = (uint16_t)(head[6] | head[7] << 8);
            uint16_t len = (uint16_t)(head[8] | head[9] << 8);
            skip = len;
            if (cmd != CMD_MIC) {
                note_log(0, cmd, len, 0);
            }
            if (cmd == CMD_WANT || (cmd == CMD_PLAYED && g_state == STREAM)) {
                want();
            } else if (cmd == CMD_PLAYED && g_state == PAUSE && xh_millis() - g_since < 400) {
                g_since = xh_millis() - 400; /* it is done: only a short rest is needed now */
            }
        }
    }
}

static void open_channel(int level)
{
    send_byte(CMD_MUTE, 0);
    send_byte(CMD_VOLUME, (uint8_t)level);
    send_cmd(CMD_START, NULL, 0);
    g_sent_level = level;
    g_tries = 0;
    g_wanted = 0;
    g_at = 0;
    g_chime_end = 0;
    memset(g_mix.osc, 0, sizeof(g_mix.osc));
    g_last_sound = xh_millis();
    enter(WAIT);
}
static void close_channel(void)
{
    send_cmd(CMD_END, NULL, 0);
    send_cmd(CMD_LEAVE, NULL, 0);
    g_wanted = 0;
    memset(g_mix.osc, 0, sizeof(g_mix.osc));
    enter(PAUSE);
}

static void feed(int block, int lead)
{
    lead = g_chime_end > g_at ? CHIME_LEAD : lead;
    while (g_wanted && ahead() <= lead) {
        uint32_t now = xh_millis();
        if (ahead() < 0 || g_at == 0) { /* first block, or the speaker ran dry: the clock starts here */
            g_stats.late += g_at > 0;
            g_clock = now - (uint32_t)(g_at / PER_MS);
        }
        mix_block(block);
        put_head(g_mix.frame, CMD_DATA, (uint16_t)(block * 2));
        note_log(1, CMD_DATA, (uint16_t)(block * 2), 0);
        xh_voice_tx(g_mix.frame, (size_t)(HEAD + block * 2));
        g_at += block;
        g_stats.blocks++;
        g_wanted = 0; /* one block per request */
        enter(STREAM);
    }
}

static void step(void)
{
    static request_t todo[QUEUE];
    receive();
    uint32_t s = xh_lock();
    int n = g_queued;
    int stop = g_stop;
    int open = g_open || n > 0;
    int level = g_level;
    int block = g_block;
    int lead = g_lead;
    uint32_t keep = (uint32_t)g_keep;
    int raw = g_raw_new;
    uint16_t cmd = g_raw.cmd;
    uint8_t len = g_raw.len;
    uint8_t data[8];
    memcpy(data, g_raw.data, sizeof(data));
    g_raw_new = 0;
    g_stop = 0;
    int ready = g_state == STREAM; /* sounds wait in the queue until the channel runs */
    if (ready) {
        memcpy(todo, g_queue, sizeof(request_t) * (size_t)n);
        g_queued = 0;
    }
    if (g_state != PAUSE) {
        g_open = 0;
    }
    xh_unlock(s);

    uint32_t now = xh_millis();
    if (raw) {
        send_cmd(cmd, data, len);
    }
    if (stop) {
        hush();
    }
    if (ready) {
        for (int i = 0; i < n; i++) {
            strike(&todo[i]);
            g_stats.wait_ms = (int)(now - todo[i].asked);
        }
    }
    if (open || audible()) {
        g_last_sound = now;
    }

    uint32_t age = now - g_since;
    switch (g_state) {
        case IDLE:
            if (open && level > 0) {
                g_stats.opens++;
                open_channel(level);
            }
            break;
        case WAIT:
            if (age > 500 && g_tries++ == 0) { /* perhaps asleep: wake it without its greeting and ask again */
                static const uint8_t seconds[2] = { 15, 0 };
                send_cmd(CMD_WAKE_TIME, seconds, 2);
                send_byte(CMD_WAKE, 0);
                xh_sleep(100);
                send_cmd(CMD_START, NULL, 0);
                enter(WAIT);
            } else if (age > 500) { /* no answer: drop what was asked for */
                s = xh_lock();
                g_queued = 0;
                xh_unlock(s);
                close_channel();
            }
            break;
        case STREAM:
            if (level != g_sent_level && level > 0) {
                send_byte(CMD_VOLUME, (uint8_t)level);
                g_sent_level = level;
            }
            feed(block, lead);
            now = xh_millis(); /* sending took a while */
            if (level == 0 || (!audible() && now - g_last_sound > keep)) {
                enter(DRAIN);
            } else if (!g_wanted && now - g_since > 600) { /* it stopped asking: nudge it, then give up */
                if (g_tries++ < 3) {
                    send_cmd(CMD_START, NULL, 0);
                    enter(STREAM);
                } else {
                    close_channel();
                }
            }
            break;
        case DRAIN:
            if (open && level > 0) {
                enter(STREAM);
                g_wanted = 1; /* it has been asking all along */
            } else if (age > 150 && ahead() < -50) {
                close_channel();
            }
            break;
        default:
            if (age > 700) {
                enter(IDLE);
            }
            break;
    }
    s = xh_lock();
    if (level == 0) {
        g_queued = 0;
    }
    g_audible = g_queued > 0 || audible();
    g_stats.state = g_state;
    g_stats.ahead_ms = ahead();
    xh_unlock(s);
}

void sound_task(void)
{
    for (int i = 0; i <= 256; i++) {
        g_mix.sine[i] = sinf((float)i * (6.2831853f / 256));
    }
    for (;;) {
        step();
        xh_sleep(STEP_MS);
    }
}

/* ---------- called from the Lua thread ---------- */

static void ask(const voice_t *voice, int replace, const sound_note_t *notes, int count, int length_ms, int gain)
{
    uint32_t s = xh_lock();
    if (g_level > 0) {
        if (replace) {
            g_queued = 0;
        }
        int i = g_queued < QUEUE ? g_queued++ : QUEUE - 1; /* full: the newest replaces the one before it */
        request_t *q = &g_queue[i];
        q->voice = voice;
        q->replace = replace;
        q->count = count > SOUND_NOTES ? SOUND_NOTES : count;
        memcpy(q->note, notes, sizeof(*notes) * (size_t)q->count);
        q->length = length_ms;
        q->gain = gain;
        q->asked = xh_millis();
        g_audible = 1;
    }
    xh_unlock(s);
}
void sound_play(const sound_note_t *notes, int count, int length_ms, int gain)
{
    ask(&g_bell, 1, notes, count, length_ms, gain);
}
void sound_key(const sound_note_t *notes, int count, int length_ms, int gain)
{
    ask(&g_wood, 0, notes, count, length_ms, gain);
}
void sound_open(void)
{
    uint32_t s = xh_lock();
    g_open = 1;
    xh_unlock(s);
}
void sound_stop(void)
{
    uint32_t s = xh_lock();
    g_queued = 0;
    g_stop = 1;
    xh_unlock(s);
}
void sound_volume(int level)
{
    uint32_t s = xh_lock();
    g_level = level < 0 ? 0 : level > 7 ? 7 : level;
    xh_unlock(s);
}
void sound_tune(int block, int lead_ms, int keep_ms)
{
    uint32_t s = xh_lock();
    g_block = block < 160 ? 160 : block > BLOCK_MAX ? BLOCK_MAX : block;
    g_lead = lead_ms < 0 ? 0 : lead_ms > 1000 ? 1000 : lead_ms;
    g_keep = keep_ms < 0 ? 0 : keep_ms > 60000 ? 60000 : keep_ms;
    xh_unlock(s);
}
void sound_stats(sound_stats_t *out)
{
    uint32_t s = xh_lock();
    *out = g_stats;
    xh_unlock(s);
}
int sound_busy(void)
{
    return g_audible;
}
int sound_command(uint16_t cmd, const uint8_t *data, size_t len)
{
    uint32_t s = xh_lock();
    int busy = g_raw_new || len > sizeof(g_raw.data);
    if (!busy) {
        g_raw.cmd = cmd;
        g_raw.len = (uint8_t)len;
        memcpy(g_raw.data, data, len);
        g_raw_new = 1;
    }
    xh_unlock(s);
    return busy ? -1 : 0;
}
int sound_log(sound_log_t *out, int max)
{
    uint32_t s = xh_lock();
    int n = g_logged < SOUND_LOG ? (int)g_logged : SOUND_LOG;
    n = n > max ? max : n;
    for (int i = 0; i < n; i++) {
        out[i] = g_log[(g_logged - (uint32_t)n + (uint32_t)i) % SOUND_LOG];
    }
    xh_unlock(s);
    return n;
}
