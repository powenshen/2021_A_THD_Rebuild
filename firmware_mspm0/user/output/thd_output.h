#ifndef THD_OUTPUT_H
#define THD_OUTPUT_H

#include <stdint.h>

#include "thd_algorithm.h"

void thd_output_ready(void);
void thd_output_estimate(uint8_t frame, float sample_rate_hz, const thd_algorithm_result_t *result);
void thd_output_final(float sample_rate_hz, const thd_algorithm_result_t *average);
void thd_output_error(const char *reason);

#endif

