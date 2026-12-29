#include "xh_store.h"
#include "xh_port.h"
#include <string.h>

/* Flash layout: sector 0 = header, written last. Then the pack:
 * "XHPK", u32 count, count * { char name[16]; u32 offset; u32 length; }, data. */
#define SECTOR 4096u
#define PAGE   256u
#define ENTRY  24u

typedef struct {
    char magic[4];
    uint32_t len;
    uint32_t crc;
} header_t;

static header_t g_new;
static uint32_t g_got;
static uint32_t g_erased;
static uint8_t g_page[PAGE];
static int g_open;
static int g_ok = -1; /* -1: not checked yet */

uint32_t xh_crc32(const uint8_t *p, uint32_t len)
{
    uint32_t c = 0xFFFFFFFFu;
    while (len-- > 0) {
        c ^= *p++;
        for (int k = 0; k < 8; k++) {
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
        }
    }
    return ~c;
}

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static const uint8_t *pack(void)
{
    return xh_flash() + SECTOR;
}

int store_valid(void)
{
    if (g_ok < 0) {
        header_t h;
        memcpy(&h, xh_flash(), sizeof(h));
        g_ok = memcmp(h.magic, "XHST", 4) == 0 && h.len >= 8 && h.len <= XH_PACK_SIZE - SECTOR &&
            xh_crc32(pack(), h.len) == h.crc && memcmp(pack(), "XHPK", 4) == 0;
        if (g_ok) { /* every entry must lie inside the pack */
            uint32_t n = rd32(pack() + 4);
            g_ok = n <= (h.len - 8) / ENTRY;
            for (uint32_t i = 0; g_ok && i < n; i++) {
                uint32_t off = rd32(pack() + 8 + i * ENTRY + 16);
                uint32_t len = rd32(pack() + 8 + i * ENTRY + 20);
                g_ok = off <= h.len && len <= h.len - off;
            }
        }
    }
    return g_ok;
}

const uint8_t *store_find(const char *name, size_t *len)
{
    if (!store_valid() || strlen(name) > 15) {
        return NULL;
    }
    uint32_t n = rd32(pack() + 4);
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t *e = pack() + 8 + i * ENTRY;
        if (strncmp((const char *)e, name, 16) == 0) {
            *len = rd32(e + 20);
            return pack() + rd32(e + 16);
        }
    }
    return NULL;
}

int store_begin(uint32_t len, uint32_t crc)
{
    g_open = 0;
    if (len < 8 || len > XH_PACK_SIZE - SECTOR) {
        return -1;
    }
    g_ok = 0;
    if (xh_flash_erase(0) != 0) {
        return -1;
    }
    memcpy(g_new.magic, "XHST", 4);
    g_new.len = len;
    g_new.crc = crc;
    g_got = 0;
    g_erased = SECTOR;
    g_open = 1;
    return 0;
}

static int flush_page(uint32_t n)
{
    uint32_t at = SECTOR + g_got - n;
    if (at + n > g_erased) {
        if (xh_flash_erase(g_erased) != 0) {
            return -1;
        }
        g_erased += SECTOR;
    }
    return xh_flash_write(at, g_page, n);
}

int store_write(uint32_t off, const uint8_t *data, uint32_t len)
{
    if (!g_open || off != g_got || len > g_new.len - g_got) {
        return -1;
    }
    for (uint32_t i = 0; i < len; i++) {
        g_page[g_got % PAGE] = data[i];
        g_got++;
        if (g_got % PAGE == 0 && flush_page(PAGE) != 0) {
            g_open = 0;
            return -1;
        }
    }
    return 0;
}

uint32_t store_got(void)
{
    return g_open ? g_got : 0;
}

int store_end(void)
{
    if (!g_open || g_got != g_new.len) {
        return -1;
    }
    g_open = 0;
    if (g_got % PAGE != 0 && flush_page(g_got % PAGE) != 0) {
        return -1;
    }
    xh_flash_sync();
    if (xh_crc32(pack(), g_new.len) != g_new.crc || xh_flash_write(0, (const uint8_t *)&g_new, sizeof(g_new)) != 0) {
        return -1;
    }
    xh_flash_sync();
    g_ok = -1;
    return store_valid() ? 0 : -1;
}

/* ---------- save area ----------
 * Two sectors. Each save appends a whole new record; when the sector is full the other one is erased
 * and used. The previous record stays intact until the new one is complete, so a power cut loses
 * at most the save that was in progress. Records start on a page. */
#define REC_HEAD 16u
typedef struct {
    char magic[4];
    uint32_t seq;
    uint16_t len;
    uint16_t len_inv;
    uint32_t crc; /* of the data, continued with seq */
} record_t;

static int g_save_known;
static uint32_t g_save_at; /* newest record, XH_SAVE_SIZE: none */
static uint32_t g_save_seq;

static const uint8_t *save_area(void)
{
    return xh_flash() + XH_PACK_SIZE;
}
static uint32_t record_size(uint32_t len)
{
    return (REC_HEAD + len + PAGE - 1) / PAGE * PAGE;
}
/* data length, or -1 when there is no good record at this offset */
static int record_check(uint32_t at, uint32_t *seq)
{
    record_t r;
    memcpy(&r, save_area() + at, sizeof(r));
    if (memcmp(r.magic, "XHSV", 4) != 0 || (r.len ^ r.len_inv) != 0xFFFF || at % SECTOR + REC_HEAD + r.len > SECTOR ||
        (xh_crc32(save_area() + at + REC_HEAD, r.len) ^ r.seq) != r.crc) {
        return -1;
    }
    *seq = r.seq;
    return r.len;
}
static void save_scan(void)
{
    g_save_at = XH_SAVE_SIZE;
    g_save_seq = 0;
    for (uint32_t s = 0; s < XH_SAVE_SIZE; s += SECTOR) {
        for (uint32_t at = s; at < s + SECTOR;) {
            uint32_t seq = 0;
            int len = record_check(at, &seq);
            if (len < 0) {
                break;
            }
            if (g_save_at == XH_SAVE_SIZE || (int32_t)(seq - g_save_seq) > 0) {
                g_save_at = at;
                g_save_seq = seq;
            }
            at += record_size((uint32_t)len);
        }
    }
    g_save_known = 1;
}
const uint8_t *save_read(uint32_t *len)
{
    if (!g_save_known) {
        save_scan();
    }
    uint32_t seq;
    int n = g_save_at < XH_SAVE_SIZE ? record_check(g_save_at, &seq) : -1;
    if (n < 0) {
        return NULL;
    }
    *len = (uint32_t)n;
    return save_area() + g_save_at + REC_HEAD;
}
static int save_put(uint32_t at, const record_t *r, const uint8_t *data)
{
    uint32_t total = REC_HEAD + r->len;
    for (uint32_t done = 0; done < total; done += PAGE) {
        uint8_t page[PAGE];
        uint32_t n = total - done < PAGE ? total - done : PAGE;
        if (done == 0) {
            memcpy(page, r, REC_HEAD);
            memcpy(page + REC_HEAD, data, n - REC_HEAD);
        } else {
            memcpy(page, data + done - REC_HEAD, n);
        }
        if (xh_flash_write(XH_PACK_SIZE + at + done, page, n) != 0) {
            return -1;
        }
    }
    xh_flash_sync();
    uint32_t seq = 0;
    return record_check(at, &seq) == (int)r->len && seq == r->seq ? 0 : -1;
}
int save_write(const uint8_t *data, uint32_t len)
{
    if (len == 0 || len > SAVE_MAX) {
        return -1;
    }
    if (!g_save_known) {
        save_scan();
    }
    record_t r = { { 'X', 'H', 'S', 'V' }, g_save_seq + 1, (uint16_t)len, (uint16_t)~len, 0 };
    r.crc = xh_crc32(data, len) ^ r.seq;
    uint32_t need = record_size(len);
    uint32_t sector = SECTOR; /* where the newest record is; with none, the first try goes to sector 0 */
    if (g_save_at < XH_SAVE_SIZE) {
        uint32_t seq;
        uint32_t at = g_save_at + record_size((uint32_t)record_check(g_save_at, &seq));
        sector = g_save_at / SECTOR * SECTOR;
        uint32_t end = at + need;
        while (end > at && end <= sector + SECTOR && save_area()[end - 1] == 0xFF) { /* free space really blank? */
            end--;
        }
        if (end == at && save_put(at, &r, data) == 0) {
            g_save_at = at;
            g_save_seq = r.seq;
            return 0;
        }
    }
    uint32_t other = SECTOR - sector;
    if (xh_flash_erase(XH_PACK_SIZE + other) != 0) {
        return -1;
    }
    xh_flash_sync();
    if (save_put(other, &r, data) != 0) {
        return -1; /* the old record is still there */
    }
    g_save_at = other;
    g_save_seq = r.seq;
    return 0;
}
