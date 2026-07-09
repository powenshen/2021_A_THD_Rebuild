#ifndef THD_ALGORITHM_H
#define THD_ALGORITHM_H

#include <stdbool.h>
#include <stdint.h>

#define THD_SAMPLE_SIZE (2048U)
#define THD_HARMONIC_COUNT (4U)

typedef struct {
    float sample_rate_hz;
    bool harmonic_search_enabled;
} thd_algorithm_config_t;

typedef struct {
    float fundamental_hz;
    uint16_t fundamental_bin;
    float fundamental_bin_fraction;
    float fundamental_amp;
    uint16_t raw_min;
    uint16_t raw_max;
    float raw_mean;
    float harmonic_ratio[THD_HARMONIC_COUNT];
    float harmonic_amp[THD_HARMONIC_COUNT];
    float thd_ratio;
    bool valid;
} thd_algorithm_result_t;

void thd_algorithm_init(void);
void thd_algorithm_analyze(const uint16_t *samples,
                           const thd_algorithm_config_t *config,
                           thd_algorithm_result_t *result);

#endif
