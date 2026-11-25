#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/auto_boost.c"

static enum case_auto_boost_result seconds(struct case_auto_boost *s,
	int first, int last, bool valid, unsigned int ma)
{
	enum case_auto_boost_result result = CASE_AUTO_BOOST_KEEP;
	for (int i = first; i <= last; i++) {
		result = case_auto_boost_sample(s, (int64_t)i * 1000, valid, ma);
		if (i != last) assert(result == CASE_AUTO_BOOST_KEEP);
	}
	return result;
}
int main(void)
{
	struct case_auto_boost s;
	/* 0.5.4 trial: 35 mA counts as load, 34 mA does not. */
	assert(CASE_AUTO_BOOST_LOAD_MA == 35U);
	case_auto_boost_init(&s);
	case_auto_boost_started(&s, 0);
	assert(seconds(&s, 0, 60, true, 35) == CASE_AUTO_BOOST_KEEP);
	assert(s.load_confirmed);
	assert(seconds(&s, 61, 90, true, 34) == CASE_AUTO_BOOST_KEEP);
	assert(seconds(&s, 91, 120, true, 34) == CASE_AUTO_BOOST_NO_LOAD);
	case_auto_boost_init(&s);
	assert(!case_auto_boost_due(&s, 0));
	case_auto_boost_enable(&s, 0, true);
	assert(case_auto_boost_due(&s, 0));
	case_auto_boost_started(&s, 0);
	assert(seconds(&s, 0, 60, true, 100) == CASE_AUTO_BOOST_KEEP);
	assert(s.load_confirmed && s.last_valid >= 20);
	assert(seconds(&s, 61, 90, true, 10) == CASE_AUTO_BOOST_KEEP);
	assert(!s.load_confirmed && s.low_windows == 1);
	assert(seconds(&s, 91, 120, true, 10) == CASE_AUTO_BOOST_NO_LOAD);
	case_auto_boost_stopped(&s, 120000, CASE_AUTO_BOOST_NO_LOAD);
	assert(!case_auto_boost_due(&s, 120001));
	case_auto_boost_lid(&s, 121000, false);
	case_auto_boost_lid(&s, 122000, true);
	assert(case_auto_boost_due(&s, 122000));

	/* Five large spikes in a window no longer count as sustained load. */
	case_auto_boost_started(&s, 0);
	for (int i = 0; i <= 90; ++i) {
		unsigned int ma = i % 6 == 0 ? 350 : 15;
		enum case_auto_boost_result result = case_auto_boost_sample(&s, i * 1000, true, ma);
		assert(result == (i == 90 ? CASE_AUTO_BOOST_NO_LOAD : CASE_AUTO_BOOST_KEEP));
	}
	assert(s.last_peak_ma == 350 && s.last_mean_ma < 100);

	/* One low window followed by real load cancels the pending stop. */
	case_auto_boost_started(&s, 0);
	assert(seconds(&s, 0, 60, true, 10) == CASE_AUTO_BOOST_KEEP);
	assert(seconds(&s, 61, 90, true, 100) == CASE_AUTO_BOOST_KEEP);
	assert(s.low_windows == 0 && s.load_confirmed);
	case_auto_boost_lid(&s, 91000, false);
	case_auto_boost_lid(&s, 92000, true);
	assert(!s.load_confirmed && s.low_windows == 0);
	assert(seconds(&s, 92, 137, true, 10) == CASE_AUTO_BOOST_KEEP);
	assert(seconds(&s, 138, 167, true, 10) == CASE_AUTO_BOOST_NO_LOAD);

	case_auto_boost_started(&s, 0);
	assert(seconds(&s, 0, 8, false, 0) == CASE_AUTO_BOOST_KEEP);
	assert(seconds(&s, 9, 9, false, 0) == CASE_AUTO_BOOST_NO_CURRENT);
	case_auto_boost_fault(&s);
	assert(!case_auto_boost_due(&s, CASE_AUTO_BOOST_RETRY_MS));
	assert(!strcmp(case_auto_boost_status(&s), "FAULT"));
	/* Duplicate samples cannot pass a window; backwards time is invalid. */
	case_auto_boost_started(&s, 0);
	for (int i = 0; i < 100; i++)
		assert(case_auto_boost_sample(&s, 30000, true, 100) == CASE_AUTO_BOOST_KEEP);
	assert(case_auto_boost_sample(&s, 60000, true, 100) == CASE_AUTO_BOOST_NO_CURRENT);
	assert(case_auto_boost_sample(&s, 0, true, 100) == CASE_AUTO_BOOST_NO_CURRENT);
	case_auto_boost_started(&s, 0);
	assert(seconds(&s, 30, 58, true, 100) == CASE_AUTO_BOOST_KEEP);
	assert(case_auto_boost_sample(&s, 70000, true, 100) == CASE_AUTO_BOOST_NO_CURRENT);
	case_auto_boost_enable(&s, 0, false);
	assert(!case_auto_boost_due(&s, CASE_AUTO_BOOST_RETRY_MS - 1));
	assert(case_auto_boost_due(&s, CASE_AUTO_BOOST_RETRY_MS));
	case_auto_boost_started(&s, 0);
	assert(case_auto_boost_sample(&s, CASE_AUTO_BOOST_MAX_RUN_MS, true, 100) ==
		CASE_AUTO_BOOST_TIME_LIMIT);
	puts("PASS: window majority, pulse rejection, two-window cutoff, lid, ADC gaps and retry");
}
