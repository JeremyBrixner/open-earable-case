#ifndef CASE_PRODUCT_RUNTIME_H
#define CASE_PRODUCT_RUNTIME_H
#include "product_policy.h"
struct device;
extern struct case_retained_state case_retained;
bool case_runtime_boot(void);
bool case_runtime_recovery(void);
int case_runtime_watchdog_start(void);
void case_runtime_healthy(int64_t now_ms);
void case_runtime_fault(uint32_t reason);
void case_runtime_hold_safe(const struct device *i2c);
#endif
