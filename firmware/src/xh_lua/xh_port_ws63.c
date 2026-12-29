/* WS63 side of the Lua runtime: ST7789 panel, keys, console UART. Pins and panel values from application/xiaohong (MIT, AtomGit). */
#include "xh_port.h"
#include "common_def.h"
#include "app_init.h"
#include "pinctrl.h"
#include "gpio.h"
#include "hal_gpio.h"
#include "spi.h"
#include "spi_porting.h"
#include "pwm.h"
#include "tcxo.h"
#include "uart.h"
#include "soc_osal.h"
#include "securec.h"
#include "sfc.h"
#include "arch/cache.h"
#include "los_memory.h"
#include "xh_sound.h"
#include "adc.h"
#include "adc_porting.h"
#include "watchdog.h"
#include "idle_config.h"

#define PIN_FLASH_CS   0 /* external NOR shares this SPI bus: keep it deselected */
#define PIN_MOSI       1
#define PIN_BACKLIGHT  2
#define PIN_MISO       3
#define PIN_DC         4
#define PIN_LCD_CS     5
#define PIN_CLK        6
#define PIN_LCD_RST    9
#define PIN_KEY_M      11
#define PIN_KEY_DOWN   12
#define PIN_KEY_UP     13
#define LCD_SPI        1
#define SPI_PIN_MODE   3
#define SPI_TIMEOUT    0x100000 /* poll-loop iterations for a whole transfer, not ms */
#define PWM_CHANNEL    2
#define PWM_GROUP      1
#define PWM_FREQ_HZ    20000
#define BATTERY_ADC    3    /* GPIO 10, through a divider */
#define BATTERY_RATIO  3    /* the official firmware treats 1000..1380 mV as 5..100 %: a third of the cell */
#define CONSOLE_UART   0
#define VOICE_UART     2
#define VOICE_BAUD     921600
#define PIN_VOICE_RX   7
#define PIN_VOICE_TX   8
#define VOICE_RING     1024 /* power of two */
#define VOICE_STACK    0x1000
#define VOICE_PRIORITY 24 /* above the Lua task, which may draw for 200 ms */
#define RX_RING        1024 /* power of two */
#define RX_TRIGGER     16
#define TASK_STACK     0x8000 /* worst case about 25 KB, see LUAI_MAXCCALLS */
#define TASK_PRIORITY  26

/* Unused tail of the application partition (flash 0x030000 + 0x240000). build.sh checks that the
 * firmware image ends before it. Nothing outside this window is ever erased or written. */
#define PACK_FLASH     0x220000u
#define FLASH_MAPPED   0x200000u
#define FLASH_SECTOR   4096u

static uint8_t g_ring[RX_RING];
static volatile uint32_t g_ring_in;
static volatile uint32_t g_ring_out;

uint32_t xh_millis(void)
{
    return (uint32_t)uapi_tcxo_get_ms();
}

uint32_t xh_micros(void)
{
    return (uint32_t)uapi_tcxo_get_us();
}

void xh_sleep(uint32_t ms)
{
    (void)osal_msleep(ms);
}

void *xh_realloc(void *ptr, size_t old_size, size_t new_size)
{
    void *p = NULL;
    if (new_size > 0) {
        p = osal_kmalloc(new_size, OSAL_GFP_KERNEL);
        if (p == NULL) {
            return NULL;
        }
        if (ptr != NULL) {
            size_t n = old_size < new_size ? old_size : new_size;
            (void)memcpy_s(p, new_size, ptr, n);
        }
    }
    if (ptr != NULL) {
        osal_kfree(ptr);
    }
    return p;
}

void xh_sysmem(uint32_t *free_bytes, uint32_t *largest)
{
    LOS_MEM_POOL_STATUS s = { 0 };
    (void)LOS_MemInfoGet(m_aucSysMem0, &s);
    *free_bytes = s.uwTotalFreeSize;
    *largest = s.uwMaxFreeNodeSize;
}

/* ---------- console ---------- */

static void console_rx(const void *buffer, uint16_t length, bool error)
{
    unused(error);
    const uint8_t *p = buffer;
    for (uint16_t i = 0; p != NULL && i < length; i++) {
        if (g_ring_in - g_ring_out < RX_RING) {
            g_ring[g_ring_in % RX_RING] = p[i];
            g_ring_in++;
        }
    }
}

int xh_rx(uint8_t *buf, int max)
{
    int n = 0;
    while (n < max && g_ring_out != g_ring_in) {
        buf[n++] = g_ring[g_ring_out % RX_RING];
        g_ring_out++;
    }
    return n;
}

void xh_tx(const char *data, size_t len)
{
    (void)uapi_uart_write(CONSOLE_UART, (const uint8_t *)data, (uint32_t)len, 0);
}

/* ---------- voice chip ---------- */

static uint8_t g_voice_ring[VOICE_RING];
static volatile uint32_t g_voice_in;
static volatile uint32_t g_voice_out;

static void voice_rx(const void *buffer, uint16_t length, bool error)
{
    unused(error);
    const uint8_t *p = buffer;
    for (uint16_t i = 0; p != NULL && i < length; i++) {
        if (g_voice_in - g_voice_out < VOICE_RING) {
            g_voice_ring[g_voice_in % VOICE_RING] = p[i];
            g_voice_in++;
        }
    }
}
int xh_voice_rx(uint8_t *buf, int max)
{
    int n = 0;
    while (n < max && g_voice_out != g_voice_in) {
        buf[n++] = g_voice_ring[g_voice_out % VOICE_RING];
        g_voice_out++;
    }
    return n;
}
void xh_voice_tx(const uint8_t *data, size_t len)
{
    (void)uapi_uart_write(VOICE_UART, data, (uint32_t)len, 0);
}
uint32_t xh_lock(void)
{
    return osal_irq_lock();
}
void xh_unlock(uint32_t state)
{
    osal_irq_restore(state);
}
static errcode_t voice_init(void)
{
    static uint8_t rx[96];
    static uart_buffer_config_t buffers = { .rx_buffer = rx, .rx_buffer_size = sizeof(rx) };
    uart_attr_t attr = { .baud_rate = VOICE_BAUD, .data_bits = UART_DATA_BIT_8, .stop_bits = UART_STOP_BIT_1,
        .parity = UART_PARITY_NONE };
    uart_pin_config_t pins = { .tx_pin = PIN_VOICE_TX, .rx_pin = PIN_VOICE_RX, .cts_pin = PIN_NONE, .rts_pin = PIN_NONE };
    uapi_pin_set_mode(PIN_VOICE_TX, 2);
    uapi_pin_set_mode(PIN_VOICE_RX, 2);
    errcode_t ret = uapi_uart_init(VOICE_UART, &pins, &attr, NULL, &buffers);
    if (ret == ERRCODE_SUCC) {
        ret = uapi_uart_register_rx_callback(VOICE_UART, UART_RX_CONDITION_FULL_OR_SUFFICIENT_DATA_OR_IDLE, 1, voice_rx);
    }
    return ret;
}
static void *voice_task(const char *arg)
{
    unused(arg);
    errcode_t ret = voice_init();
    osal_printk("[xh] voice 0x%x\r\n", ret);
    if (ret == ERRCODE_SUCC) {
        sound_task();
    }
    return NULL;
}

/* ---------- flash ---------- */

const uint8_t *xh_flash(void)
{
    return (const uint8_t *)(uintptr_t)(FLASH_MAPPED + PACK_FLASH);
}

int xh_flash_erase(uint32_t off)
{
    if (off % FLASH_SECTOR != 0 || off >= XH_FLASH_SIZE) {
        return -1;
    }
    return uapi_sfc_reg_erase(PACK_FLASH + off, FLASH_SECTOR) == ERRCODE_SUCC ? 0 : -1;
}

int xh_flash_write(uint32_t off, const uint8_t *data, uint32_t len)
{
    if (off > XH_FLASH_SIZE || len > XH_FLASH_SIZE - off) {
        return -1;
    }
    return uapi_sfc_reg_write(PACK_FLASH + off, (uint8_t *)(uintptr_t)data, len) == ERRCODE_SUCC ? 0 : -1;
}

void xh_flash_sync(void)
{
    /* By-address cache maintenance faults here: the PMP makes mapped flash read-only.
     * Clean and invalidate the whole data cache instead, as the DMA driver does. */
    unsigned int irq = osal_irq_lock();
    ArchDCacheFlush();
    osal_irq_restore(irq);
}

/* ---------- keys ---------- */

int xh_key_down(int key)
{
    static const pin_t pins[XH_KEYS] = { PIN_KEY_DOWN, PIN_KEY_M, PIN_KEY_UP };
    return uapi_gpio_get_val(pins[key]) == GPIO_LEVEL_LOW;
}

static void key_pin(pin_t pin)
{
    uapi_pin_set_mode(pin, 0);
    uapi_gpio_set_dir(pin, GPIO_DIRECTION_INPUT);
    uapi_gpio_set_val(pin, GPIO_LEVEL_HIGH);
}

/* ---------- battery, idle ---------- */

static volatile uint32_t g_battery_adc;

static void battery_sample(uint8_t channel, uint32_t *buffer, uint32_t length, bool *next)
{
    unused(next);
    if (channel == BATTERY_ADC && length > 0) {
        g_battery_adc = buffer[length - 1];
    }
}

/* Not adc_port_read(): it stops right after starting and may return the previous sample. */
int xh_battery_mv(void)
{
    adc_scan_config_t config = { 0 };
    g_battery_adc = 0;
    if (uapi_adc_init(ADC_CLOCK_NONE) != ERRCODE_SUCC) {
        return 0;
    }
    uapi_adc_power_en(AFE_GADC_MODE, true);
    if (uapi_adc_auto_scan_ch_enable(BATTERY_ADC, config, battery_sample) == ERRCODE_SUCC) {
        (void)osal_msleep(20); /* let the interrupt collect fresh samples */
        (void)uapi_adc_auto_scan_ch_disable(BATTERY_ADC); /* converts them and calls battery_sample */
    }
    uapi_adc_power_en(AFE_GADC_MODE, false);
    return (int)g_battery_adc * BATTERY_RATIO;
}

/* The SDK idle task only feeds the watchdog in a tight loop. The next tick (or any interrupt) ends the wait. */
static void idle_wait(void)
{
    uapi_watchdog_kick();
    __asm__ __volatile__("wfi");
}

void xh_idle_sleep(int on)
{
    watchdog_port_idle_kick_register(on ? idle_wait : NULL);
}

/* ---------- panel ---------- */

static void out_pin(pin_t pin, pin_mode_t mode, gpio_level_t level)
{
    uapi_pin_set_mode(pin, mode);
    uapi_gpio_set_dir(pin, GPIO_DIRECTION_OUTPUT);
    uapi_gpio_set_val(pin, level);
}

static errcode_t lcd_write(gpio_level_t dc, uint8_t *data, uint32_t len)
{
    spi_xfer_data_t xfer = { 0 };
    xfer.tx_buff = data;
    xfer.tx_bytes = len;
    uapi_gpio_set_val(PIN_LCD_CS, GPIO_LEVEL_LOW);
    uapi_gpio_set_val(PIN_DC, dc);
    errcode_t ret = uapi_spi_master_write(LCD_SPI, &xfer, SPI_TIMEOUT);
    uapi_gpio_set_val(PIN_LCD_CS, GPIO_LEVEL_HIGH);
    return ret;
}

static errcode_t lcd_cmd(uint8_t cmd, const uint8_t *args, uint32_t len)
{
    uint8_t buf[16];
    errcode_t ret = lcd_write(GPIO_LEVEL_LOW, &cmd, 1);
    if (ret != ERRCODE_SUCC || len == 0 || len > sizeof(buf)) {
        return ret;
    }
    (void)memcpy_s(buf, sizeof(buf), args, len);
    return lcd_write(GPIO_LEVEL_HIGH, buf, len);
}

/* Interrupts are off during a transfer. Blocks are at most 240 x 8, shorter than the UART FIFO lasts. */
void xh_flush(int x, int y, int w, int h, const uint8_t *data)
{
    uint8_t cols[] = { 0, (uint8_t)x, 0, (uint8_t)(x + w - 1) };
    uint8_t rows[] = { 0, (uint8_t)y, 0, (uint8_t)(y + h - 1) };
    (void)lcd_cmd(0x2A, cols, sizeof(cols));
    (void)lcd_cmd(0x2B, rows, sizeof(rows));
    (void)lcd_cmd(0x2C, NULL, 0);
    (void)lcd_write(GPIO_LEVEL_HIGH, (uint8_t *)(uintptr_t)data, (uint32_t)(w * h * 2));
}

#define PANEL_SLEEP_MS 120
static uint32_t g_panel_slept;

void xh_backlight(int percent)
{
    static int current = -1;
    uint8_t channel = PWM_CHANNEL;
    uint32_t period = uapi_pwm_get_frequency(PWM_CHANNEL) / PWM_FREQ_HZ;
    pwm_config_t cfg = { 0 };
    if (percent == current) {
        return;
    }
    if (percent == 0) {
        uapi_pwm_close(PWM_CHANNEL);
        out_pin(PIN_BACKLIGHT, 0, GPIO_LEVEL_LOW);
        (void)lcd_cmd(0x28, NULL, 0); /* display off */
        (void)lcd_cmd(0x10, NULL, 0); /* sleep in, keeps the picture */
        g_panel_slept = xh_millis();
        current = 0;
        return;
    }
    if (current == 0) {
        uint32_t slept = xh_millis() - g_panel_slept;
        if (slept < PANEL_SLEEP_MS) { /* the panel needs this long before it may wake again */
            xh_sleep(PANEL_SLEEP_MS - slept);
        }
        (void)lcd_cmd(0x11, NULL, 0); /* sleep out */
        xh_sleep(PANEL_SLEEP_MS);
        (void)lcd_cmd(0x29, NULL, 0); /* display on */
        uapi_pin_set_mode(PIN_BACKLIGHT, 1);
    }
    current = percent;
    cfg.high_time = period * (uint32_t)percent / 100;
    cfg.low_time = period - cfg.high_time;
    cfg.repeat = true;
    uapi_pwm_close(PWM_CHANNEL);
    errcode_t ret = uapi_pwm_open(PWM_CHANNEL, &cfg);
    uapi_pwm_clear_group(PWM_GROUP);
    ret |= uapi_pwm_set_group(PWM_GROUP, &channel, 1);
    ret |= uapi_pwm_start(PWM_CHANNEL);
    if (ret != ERRCODE_SUCC) {
        osal_printk("[xh] backlight %d: 0x%x\r\n", percent, ret);
    }
}

static errcode_t panel_init(void)
{
    static const uint8_t porch[] = { 0x0C, 0x0C, 0x00, 0x33, 0x33 };
    static const uint8_t power[] = { 0xA6, 0xA1 };
    static const uint8_t gamma[] = {
        0xD0, 0x0D, 0x14, 0x0B, 0x0B, 0x07, 0x3A, 0x44, 0x50, 0x08, 0x13, 0x13, 0x2D, 0x32
    };
    static const uint8_t regs[][2] = {
        { 0xB7, 0x56 }, { 0xBB, 0x18 }, { 0xC0, 0x2C }, { 0xC2, 0x01 }, { 0xC3, 0x1F }, { 0xC4, 0x20 },
        { 0xC6, 0x0F }, { 0x36, 0x00 }, { 0x3A, 0x55 }, { 0xE7, 0x00 }
    };
    out_pin(PIN_FLASH_CS, 0, GPIO_LEVEL_HIGH);
    out_pin(PIN_LCD_CS, 4, GPIO_LEVEL_HIGH);
    out_pin(PIN_LCD_RST, 0, GPIO_LEVEL_LOW);
    out_pin(PIN_DC, 2, GPIO_LEVEL_LOW);
    uapi_pin_set_mode(PIN_CLK, SPI_PIN_MODE);
    uapi_pin_set_ds(PIN_CLK, PIN_DS_7);
    uapi_pin_set_mode(PIN_MOSI, SPI_PIN_MODE);
    uapi_pin_set_mode(PIN_MISO, SPI_PIN_MODE);
    uapi_pin_set_mode(PIN_BACKLIGHT, 1);
    uapi_pwm_init();

    spi_attr_t attr = { 0 };
    spi_extra_attr_t extra = { 0 };
    attr.slave_num = 1;
    attr.bus_clk = SPI_CLK_FREQ;
    attr.freq_mhz = 40;
    attr.spi_frame_format = HAL_SPI_FRAME_FORMAT_STANDARD;
    attr.frame_size = HAL_SPI_FRAME_SIZE_8;
    /* Transmit only: in TXRX mode the driver also drains the RX FIFO and long writes time out. */
    attr.tmod = HAL_SPI_TRANS_MODE_TX;
    extra.qspi_param.wait_cycles = 0x10;
    errcode_t ret = uapi_spi_init(LCD_SPI, &attr, &extra);

    osal_msleep(20);
    uapi_gpio_set_val(PIN_LCD_RST, GPIO_LEVEL_HIGH);
    osal_msleep(120);
    ret |= lcd_cmd(0x11, NULL, 0); /* sleep out */
    osal_msleep(120);
    ret |= lcd_cmd(0xB2, porch, sizeof(porch));
    for (uint32_t i = 0; i < sizeof(regs) / sizeof(regs[0]); i++) {
        ret |= lcd_cmd(regs[i][0], &regs[i][1], 1);
    }
    ret |= lcd_cmd(0xD0, power, sizeof(power));
    ret |= lcd_cmd(0xE0, gamma, sizeof(gamma));
    ret |= lcd_cmd(0xE1, gamma, sizeof(gamma));
    ret |= lcd_cmd(0x21, NULL, 0); /* inversion on */
    ret |= lcd_cmd(0x29, NULL, 0); /* display on */
    return ret;
}

static void *xh_task(const char *arg)
{
    unused(arg);
    key_pin(PIN_KEY_M);
    key_pin(PIN_KEY_DOWN);
    key_pin(PIN_KEY_UP);
    errcode_t panel = panel_init();
    /* Takes over console input from the AT command handler; console output is shared. */
    errcode_t rx = uapi_uart_register_rx_callback(CONSOLE_UART, UART_RX_CONDITION_FULL_OR_SUFFICIENT_DATA_OR_IDLE,
                                                  RX_TRIGGER, console_rx);
    osal_printk("[xh] panel 0x%x rx 0x%x\r\n", panel, rx);
    xh_idle_sleep(1);
    xh_main();
    return NULL;
}

static void xh_entry(void)
{
    osal_kthread_lock();
    osal_task *task = osal_kthread_create((osal_kthread_handler)xh_task, 0, "xh_lua", TASK_STACK);
    if (task != NULL) {
        osal_kthread_set_priority(task, TASK_PRIORITY);
    }
    task = osal_kthread_create((osal_kthread_handler)voice_task, 0, "xh_voice", VOICE_STACK);
    if (task != NULL) {
        osal_kthread_set_priority(task, VOICE_PRIORITY);
    }
    osal_kthread_unlock();
}
app_run(xh_entry);
