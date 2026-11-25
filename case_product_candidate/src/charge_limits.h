#ifndef CASE_CHARGE_LIMITS_H
#define CASE_CHARGE_LIMITS_H
/* Battery NTC limits; independent PMIC comparators remain unchanged. */
#define CASE_CHARGE_MIN_NTC_MC 17000
#define CASE_CHARGE_START_MAX_NTC_MC 30000
#define CASE_CHARGE_RUN_MAX_NTC_MC 32000
#define CASE_CHARGE_RECOVERY_MIN_MV 3000U
#endif
