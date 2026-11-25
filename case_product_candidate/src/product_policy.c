#include <string.h>
#include "product_policy.h"

void case_event_add(struct case_event_queue *q, uint32_t seconds,
		    uint16_t kind, int32_t value)
{
	if (q->count == CASE_EVENT_CAPACITY) {
		q->head = (q->head + 1U) % CASE_EVENT_CAPACITY;
		q->count--; if (q->lost != UINT32_MAX) q->lost++;
	}
	if (++q->next_sequence == 0) ++q->next_sequence;
	q->data[(q->head + q->count) % CASE_EVENT_CAPACITY] =
		(struct case_event){q->next_sequence, seconds, value, kind};
	q->count++;
}
bool case_event_peek(const struct case_event_queue *q, struct case_event *e)
{
	if (!q->count) return false;
	*e = q->data[q->head]; return true;
}
bool case_event_ack(struct case_event_queue *q, uint32_t seq)
{
	if (!q->count || q->data[q->head].sequence != seq) return false;
	q->head = (q->head + 1U) % CASE_EVENT_CAPACITY; q->count--; return true;
}
uint32_t case_state_checksum(const struct case_retained_state *s)
{
	/* Integrity check, not authentication. Excludes magic/commit marker. */
	const uint8_t *p = (const uint8_t *)&s->version;
	size_t n = offsetof(struct case_retained_state, checksum) -
		offsetof(struct case_retained_state, version);
	uint32_t h = 2166136261U;
	while (n--) h = (h ^ *p++) * 16777619U;
	return h;
}
bool case_state_valid(const struct case_retained_state *s)
{
	return s->magic == CASE_RETAIN_MAGIC && s->version == CASE_RETAIN_VERSION &&
		s->always <= 1 && s->gauge_size <= CASE_GAUGE_STATE_MAX &&
		(s->anchor == 0 || (s->anchor >= 800 && s->anchor <= 1000)) &&
		s->checksum == case_state_checksum(s);
}
void case_state_commit(struct case_retained_state *s)
{
	s->magic = 0; s->version = CASE_RETAIN_VERSION;
	s->checksum = case_state_checksum(s); s->magic = CASE_RETAIN_MAGIC;
}
uint16_t case_charge_budget_ma(bool hp) { return hp ? 100U : 400U; }

bool case_state_boot(struct case_retained_state *s, bool permit_restore, uint32_t cause)
{
	bool warm = permit_restore && case_state_valid(s);
	if (!warm) memset(s, 0, sizeof(*s));
	if (s->failures < UINT32_MAX) s->failures++;
	s->reset_cause = cause; case_state_commit(s);
	return warm;
}
uint32_t case_boot_failure_count(uint32_t previous, bool valid)
{
	if (!valid || previous > 3) return 1;
	return previous < 3 ? previous + 1 : 3;
}
bool case_power_sample_failed(uint8_t *misses, bool supervised, bool valid)
{
	if (supervised || valid) { *misses = 0; return false; }
	if (*misses < 10) (*misses)++;
	return *misses == 10;
}
