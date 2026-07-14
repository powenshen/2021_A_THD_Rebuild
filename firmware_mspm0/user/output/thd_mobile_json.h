#ifndef THD_MOBILE_JSON_H
#define THD_MOBILE_JSON_H

#include "thd_algorithm.h"

void thd_mobile_json_send_result(const thd_algorithm_result_t *result);
void thd_mobile_json_send_error(const char *code);

#endif
