#ifndef CASE_LAB_HISTORY_H
#define CASE_LAB_HISTORY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CASE_HISTORY_CAPACITY 512

struct case_history_record {
	uint32_t sequence;
	uint32_t uptime_s;
	uint16_t vbat_mv;
	uint16_t vbus_mv;
	int16_t ntc_deci_c;
	int16_t die_deci_c;
	uint16_t current_ma;
	uint16_t programmed_ma;
	uint8_t charge_state;
	uint8_t flags;
};

struct case_history {
	struct case_history_record records[CASE_HISTORY_CAPACITY];
	uint16_t head;
	uint16_t count;
	uint32_t next_sequence;
	uint32_t overwritten;
};

void case_history_init(struct case_history *history);
void case_history_append(struct case_history *history,
			 const struct case_history_record *record);
bool case_history_peek(const struct case_history *history,
		       struct case_history_record *record);
bool case_history_ack(struct case_history *history, uint32_t sequence);

#endif
