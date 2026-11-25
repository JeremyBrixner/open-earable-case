#ifndef CASE_ECO_RUNTIME_H
#define CASE_ECO_RUNTIME_H
#include <stdbool.h>
#include <stdint.h>
void case_eco_wake(void);
bool case_eco_usb_init(void);
bool case_eco_usb_present(void);
int case_eco_usb_set_idle(bool idle);
void case_eco_wait(uint32_t ms);
#endif
