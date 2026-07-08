#ifndef ETS_CALC_H
#define ETS_CALC_H

#include "arm_math.h"

#include <stdbool.h>
#include <stdint.h>

#define ETS_HARMONIC_COUNT (5U)
#define ETS_DEFAULT_PHASE_POINTS (128U)
#define ETS_MAX_PHASE_POINTS (256U)

typedef struct {
  float32_t fundamental_magnitude;
  float32_t harmonic_magnitude[ETS_HARMONIC_COUNT - 1U];
  float32_t normalized_harmonic[ETS_HARMONIC_COUNT - 1U];
  float32_t thd;
} EtsThdResult;

bool ets_calc_period_thd(const float32_t *period_samples,
                         uint32_t sample_count,
                         EtsThdResult *result);

bool ets_calc_u16_period_thd(const uint16_t *period_samples,
                             uint32_t sample_count,
                             EtsThdResult *result);

bool ets_calc_phase_thd(const float32_t *samples,
                        uint32_t sample_count,
                        float32_t phase_step_cycles,
                        EtsThdResult *result);

bool ets_calc_u16_phase_thd(const uint16_t *samples,
                            uint32_t sample_count,
                            float32_t phase_step_cycles,
                            EtsThdResult *result);

#endif /* ETS_CALC_H */
