#ifndef CASE_FUEL_GAUGE_H
#define CASE_FUEL_GAUGE_H

#include <stdbool.h>
#include <stdint.h>

/* Diagnostic only: never use the estimated SoC for power safety decisions. */
struct case_fuel_gauge {
	bool initialized;
	bool valid;
	bool external_state_valid;
	bool last_vbus_present;
	uint8_t last_charge_state;
	uint16_t last_charge_limit_ma;
	uint16_t raw_soc_deci_percent;
	uint16_t soc_deci_percent;
	uint16_t full_anchor_raw_soc_deci_percent;
	bool full_anchor_valid;
	int64_t last_sample_ms;
};

void case_fuel_gauge_update(struct case_fuel_gauge *gauge, int64_t now_ms,
			    uint16_t vbat_mv, uint16_t current_ma,
			    int32_t ntc_millicelsius, bool charging);
void case_fuel_gauge_invalidate(struct case_fuel_gauge *gauge);
/* Software-reset resume only; caller validates retained-record integrity. */
bool case_fuel_gauge_restore(struct case_fuel_gauge *gauge, const void *state,
			     unsigned int size, uint16_t anchor, uint16_t vbat_mv);
int case_fuel_gauge_save(void *state, unsigned int capacity);
void case_fuel_gauge_observe(struct case_fuel_gauge *gauge,
			     bool vbus_present, bool charging, bool charge_full,
			     uint8_t charger_status, uint16_t charge_limit_ma);

#endif
