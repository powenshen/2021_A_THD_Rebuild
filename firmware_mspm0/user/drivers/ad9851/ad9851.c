#include "ad9851.h"

#include "ti/driverlib/dl_gpio.h"
#include "ti_msp_dl_config.h"   /* IOMUX_PINCMxx, DL_GPIO_PIN_x */

/* ── Pin mapping (matches J2/J4 BoosterPack header) ─────────────── */

/* AD9851 D7 — serial data (PA12: IOMUX_PINCM23) */
#define AD9851_PORT_DATA       GPIOA
#define AD9851_PIN_DATA        DL_GPIO_PIN_12
#define AD9851_IOMUX_DATA      IOMUX_PINCM23

/* AD9851 W_CLK — write clock (PA13: IOMUX_PINCM24) */
#define AD9851_PORT_CLK        GPIOA
#define AD9851_PIN_CLK         DL_GPIO_PIN_13
#define AD9851_IOMUX_CLK       IOMUX_PINCM24

/* AD9851 FQ_UD — frequency update (PB0: IOMUX_PINCM13) */
#define AD9851_PORT_FQ_UD      GPIOB
#define AD9851_PIN_FQ_UD       DL_GPIO_PIN_0
#define AD9851_IOMUX_FQ_UD     IOMUX_PINCM13

/* AD9851 RESET — master reset (PA15: IOMUX_PINCM26) */
#define AD9851_PORT_RESET      GPIOA
#define AD9851_PIN_RESET       DL_GPIO_PIN_15
#define AD9851_IOMUX_RESET     IOMUX_PINCM26

/* ── 40-bit control word layout (serial mode, LSB-first) ────────── */
/*
 * Bits    Field
 * ─────   ─────────────────────────────
 * W0–W31  32-bit frequency tuning word
 * W32      6× REFCLK multiplier enable (1 = on)
 * W33      0 (factory test, must be 0)
 * W34      Power-down (1 = power-down)
 * W35–W39 5-bit phase offset (0–31)
 */
#define AD9851_FTW_BITS        (32U)
#define AD9851_TOTAL_BITS      (40U)

/* ── Static state ────────────────────────────────────────────────── */

static uint32_t s_freq_word;    /* 32-bit frequency tuning word */
static uint8_t  s_phase;        /* 5-bit phase (0–31) */
static bool     s_mult_6x;      /* 6× REFCLK multiplier enabled */
static bool     s_power_down;   /* power-down flag */

/* ── Low-level helpers ───────────────────────────────────────────── */

/*
 * Write one bit to the DATA line, then pulse W_CLK high-then-low.
 * The AD9851 latches DATA on the rising edge of W_CLK.
 */
static inline void write_bit(bool bit)
{
    if (bit) {
        DL_GPIO_setPins(AD9851_PORT_DATA, AD9851_PIN_DATA);
    } else {
        DL_GPIO_clearPins(AD9851_PORT_DATA, AD9851_PIN_DATA);
    }
    DL_GPIO_setPins(AD9851_PORT_CLK, AD9851_PIN_CLK);
    DL_GPIO_clearPins(AD9851_PORT_CLK, AD9851_PIN_CLK);
}

/*
 * Shift out a 40-bit control word LSB-first through the serial port.
 */
static void shift_out_40bit(uint64_t word)
{
    /* FQ_UD must stay low during the entire serial transfer */
    DL_GPIO_clearPins(AD9851_PORT_FQ_UD, AD9851_PIN_FQ_UD);

    for (uint32_t i = 0U; i < AD9851_TOTAL_BITS; i++) {
        write_bit((word >> i) & 1ULL);
    }

    /* Rising edge on FQ_UD transfers the shift register into the
       DDS core register */
    DL_GPIO_setPins(AD9851_PORT_FQ_UD, AD9851_PIN_FQ_UD);
    DL_GPIO_clearPins(AD9851_PORT_FQ_UD, AD9851_PIN_FQ_UD);
}

/* ── Public API ──────────────────────────────────────────────────── */

bool ad9851_init(void)
{
    /* ── Configure all four pins as digital outputs ─────────────── */
    DL_GPIO_initDigitalOutput(AD9851_IOMUX_DATA);
    DL_GPIO_initDigitalOutput(AD9851_IOMUX_CLK);
    DL_GPIO_initDigitalOutput(AD9851_IOMUX_FQ_UD);
    DL_GPIO_initDigitalOutput(AD9851_IOMUX_RESET);

    DL_GPIO_enableOutput(AD9851_PORT_DATA,  AD9851_PIN_DATA);
    DL_GPIO_enableOutput(AD9851_PORT_CLK,   AD9851_PIN_CLK);
    DL_GPIO_enableOutput(AD9851_PORT_FQ_UD, AD9851_PIN_FQ_UD);
    DL_GPIO_enableOutput(AD9851_PORT_RESET, AD9851_PIN_RESET);

    /* ── Set initial idle levels ────────────────────────────────── */
    DL_GPIO_clearPins(AD9851_PORT_DATA,  AD9851_PIN_DATA);
    DL_GPIO_clearPins(AD9851_PORT_CLK,   AD9851_PIN_CLK);
    DL_GPIO_clearPins(AD9851_PORT_FQ_UD, AD9851_PIN_FQ_UD);
    DL_GPIO_setPins(AD9851_PORT_RESET,   AD9851_PIN_RESET);  /* high = inactive */

    /* ── Reset the chip ─────────────────────────────────────────── */
    ad9851_reset();

    /* ── Set default state ──────────────────────────────────────── */
    s_freq_word  = 0U;
    s_phase      = 0U;
    s_mult_6x    = true;      /* 6× REFCLK multiplier enabled */
    s_power_down = true;      /* start in power-down (safe) */

    /* Commit power-down state (no output until explicitly set) */
    ad9851_commit();

    return true;
}

void ad9851_reset(void)
{
    /* RESET is active-high.  Minimum pulse width = 5 × CLKIN period.
       For a 30 MHz CLKIN this is ~167 ns; we pulse for ~1 µs. */
    DL_GPIO_clearPins(AD9851_PORT_RESET, AD9851_PIN_RESET);
    delay_cycles(32);   /* ~1 µs at 32 MHz CPUCLK */
    DL_GPIO_setPins(AD9851_PORT_RESET, AD9851_PIN_RESET);

    /* After reset the 40-bit register is undefined — the caller
       should load a valid word before asserting FQ_UD. */
}

void ad9851_set_frequency(float freq_hz, float refclk_hz)
{
    /* Effective system clock = refclk * 6 (when 6× multiplier is on) */
    float sysclk = refclk_hz;
    if (s_mult_6x) {
        sysclk *= 6.0f;
    }

    /*
     * 32-bit frequency tuning word:
     *   FTW = (freq_hz / sysclk) * 2^32
     *
     * Use double for the intermediate calculation to preserve
     * precision across the full 32-bit range.
     */
    double ratio = (double) freq_hz / (double) sysclk;
    if (ratio < 0.0) {
        ratio = 0.0;
    }
    if (ratio >= 1.0) {
        ratio = 0.999999999;  /* clamp to just under Nyquist */
    }

    s_freq_word = (uint32_t) ((ratio * 4294967296.0) + 0.5);
}

void ad9851_set_phase(uint8_t phase)
{
    s_phase = phase & 0x1FU;  /* only 5 bits */
}

void ad9851_enable_6x_multiplier(bool enable)
{
    s_mult_6x = enable;
}

void ad9851_power_down(bool down)
{
    s_power_down = down;
}

void ad9851_commit(void)
{
    uint64_t word = 0ULL;

    /* W0 – W31: 32-bit frequency tuning word */
    word |= ((uint64_t) s_freq_word) & 0xFFFFFFFFULL;

    /* W32: 6× REFCLK multiplier enable */
    if (s_mult_6x) {
        word |= (1ULL << 32);
    }

    /* W33: always 0 (factory test) — already 0 */

    /* W34: power-down */
    if (s_power_down) {
        word |= (1ULL << 34);
    }

    /* W35 – W39: 5-bit phase offset */
    word |= ((uint64_t) (s_phase & 0x1FU)) << 35;

    shift_out_40bit(word);
}

void ad9851_set_output(float freq_hz, float refclk_hz,
                       uint8_t phase, bool mult_6x, bool power_down)
{
    ad9851_enable_6x_multiplier(mult_6x);
    ad9851_power_down(power_down);
    ad9851_set_phase(phase);
    ad9851_set_frequency(freq_hz, refclk_hz);
    ad9851_commit();
}
