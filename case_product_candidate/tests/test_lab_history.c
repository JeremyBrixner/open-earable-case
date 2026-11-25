#include <assert.h>
#include <stdio.h>

#include "../src/lab_history.c"

int main(void)
{
	struct case_history history;
	struct case_history_record sample = {.uptime_s = 30, .vbat_mv = 3800};
	struct case_history_record readback;
	case_history_init(&history);
	assert(!case_history_peek(&history, &readback));
	case_history_append(&history, &sample);
	assert(case_history_peek(&history, &readback));
	assert(readback.sequence == 1 && readback.vbat_mv == 3800);
	assert(!case_history_ack(&history, 2));
	assert(case_history_ack(&history, 1));
	assert(!case_history_peek(&history, &readback));
	for (unsigned i = 0; i < CASE_HISTORY_CAPACITY + 3; ++i)
		case_history_append(&history, &sample);
	assert(history.count == CASE_HISTORY_CAPACITY && history.overwritten == 3);
	assert(case_history_peek(&history, &readback) && readback.sequence == 5);
	puts("PASS: bounded RAM history, exact acknowledgments and overflow marker");
	return 0;
}
