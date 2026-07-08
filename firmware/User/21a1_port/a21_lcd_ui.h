#ifndef A21_LCD_UI_H
#define A21_LCD_UI_H

#include <stdbool.h>
#include <stdint.h>

#include "arm_math.h"

void A21_LcdInit(void);
void A21_LcdShowReady(void);
void A21_LcdShowMeasuring(void);
void A21_LcdShowResult(float32_t fundamental_hz,
                       float32_t sample_rate_hz,
                       float32_t fundamental_magnitude,
                       const float32_t normalized_harmonics[4],
                       float32_t thd,
                       const uint16_t *samples,
                       uint32_t sample_count,
                       bool sequential_samples);

#endif /* A21_LCD_UI_H */
