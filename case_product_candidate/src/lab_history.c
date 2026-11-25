#include <string.h>

#include "lab_history.h"

void case_history_init(struct case_history *history)
{
	memset(history, 0, sizeof(*history));
	history->next_sequence = 1;
}

void case_history_append(struct case_history *history,
			 const struct case_history_record *record)
{
	uint16_t tail = (history->head + history->count) % CASE_HISTORY_CAPACITY;
	if (history->count == CASE_HISTORY_CAPACITY) {
		history->head = (history->head + 1) % CASE_HISTORY_CAPACITY;
		history->overwritten++;
	} else {
		history->count++;
	}
	history->records[tail] = *record;
	history->records[tail].sequence = history->next_sequence++;
}

bool case_history_peek(const struct case_history *history,
		       struct case_history_record *record)
{
	if (!history->count) return false;
	*record = history->records[history->head];
	return true;
}

bool case_history_ack(struct case_history *history, uint32_t sequence)
{
	if (!history->count || history->records[history->head].sequence != sequence)
		return false;
	history->head = (history->head + 1) % CASE_HISTORY_CAPACITY;
	history->count--;
	return true;
}
