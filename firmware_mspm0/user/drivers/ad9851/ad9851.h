#ifndef AD9851_H
#define AD9851_H

#include <stdbool.h>
#include <stdint.h>

/*
 * AD9851 DDS Driver — serial loading mode
 *
 * Pin assignments (LP-MSPM0G3507 BoosterPack J2/J4):
 *   AD9851 D7     → PA12  (J2/J4 Pin 13, IOMUX_PINCM23)
 *   AD9851 W_CLK   → PA13  (J2/J4 Pin 12, IOMUX_PINCM24)
 *   AD9851 FQ_UD   → PB0   (J2/J4 Pin 33, IOMUX_PINCM13)
 *   AD9851 RESET   → PA15  (J2/J4 Pin 11, IOMUX_PINCM26)
 *
 * AD9851 D0-D6 hardwiring for serial mode:
 *   D0 → +5V, D1 → +5V, D2 → GND, D3–D6 → GND
 */

/* ── Public API ─────────────────────────────────────────────────── */

/*
 * Initialise AD9851 GPIOs, assert RESET, and place the chip in a
 * known-idle state (power-down, 6× multiplier enabled, zero phase).
 * Returns true on success.
 */
bool ad9851_init(void);

/*
 * Master-reset the AD9851.  After the reset pulse the internal 40-bit
 * register is undefined — call ad9851_commit() (or set + commit a
 * frequency) before expecting valid RF output.
 */
void ad9851_reset(void);

/*
 * Configure the DDS output frequency.
 *
 *   freq_hz    desired output frequency in Hz
 *   refclk_hz  reference clock into the AD9851 CLKIN pin, in Hz
 *              (typically 30 MHz for a 30 MHz crystal, or the
 *              external clock frequency if driven externally)
 *
 * The 6× REFCLK multiplier is enabled by default; the effective
 * system clock is refclk_hz * 6.  Call ad9851_commit() afterwards
 * to latch the new value.
 */
void ad9851_set_frequency(float freq_hz, float refclk_hz);

/*
 * Set the 5-bit phase-offset word (0 – 31).  Each step is 11.25°.
 * Call ad9851_commit() afterwards.
 */
void ad9851_set_phase(uint8_t phase);

/*
 * Enable or disable the on-chip 6× REFCLK multiplier.
 * Call ad9851_commit() afterwards.
 */
void ad9851_enable_6x_multiplier(bool enable);

/*
 * Put the AD9851 into (or out of) power-down mode.
 * Call ad9851_commit() afterwards.
 */
void ad9851_power_down(bool down);

/*
 * Pulse FQ_UD to transfer the internal 40-bit shift register into
 * the DDS core.  All frequency / phase / control changes take
 * effect only after this call.
 */
void ad9851_commit(void);

/*
 * Convenience: set frequency, phase, and control flags, then commit
 * in one call.  refclk_hz is the CLKIN frequency.
 */
void ad9851_set_output(float freq_hz, float refclk_hz,
                       uint8_t phase, bool mult_6x, bool power_down);

#endif /* AD9851_H */
