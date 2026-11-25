#ifndef CASE_AUTO_BOOST_H
#define CASE_AUTO_BOOST_H

#include <stdbool.h>
#include <stdint.h>

/* Experimental total-battery-current heuristic, not earbud presence or SOC. */
#define CASE_AUTO_BOOST_LOAD_MA 35U
#define CASE_AUTO_BOOST_FIRST_CHECK_MS 60000LL
#define CASE_AUTO_BOOST_CHECK_MS 30000LL
#define CASE_AUTO_BOOST_LID_SETTLE_MS 15000LL
#define CASE_AUTO_BOOST_WINDOW_MS 30000LL
#define CASE_AUTO_BOOST_RETRY_MS 86400000LL
#define CASE_AUTO_BOOST_MAX_RUN_MS 10800000LL

enum case_auto_boost_result {
	CASE_AUTO_BOOST_KEEP,
	CASE_AUTO_BOOST_NO_LOAD,
	CASE_AUTO_BOOST_NO_CURRENT,
	CASE_AUTO_BOOST_TIME_LIMIT,
};

struct case_auto_boost {
	bool enabled;
	bool running;
	bool load_confirmed;
	bool lid_open;
	bool lid_seen;
	int64_t next_start_ms;
	int64_t started_ms;
	int64_t check_ms;
	uint16_t valid_samples;
	uint16_t load_samples;
	uint8_t invalid_streak;
	uint8_t low_windows;
	int64_t last_sample_ms;
	uint32_t window_sum_ma;
	uint16_t window_peak_ma;
	uint16_t last_valid, last_load, last_mean_ma, last_peak_ma;
	enum case_auto_boost_result last_result;
};

void case_auto_boost_init(struct case_auto_boost *auto_boost);
void case_auto_boost_enable(struct case_auto_boost *auto_boost,
			    int64_t now, bool lid_open);
void case_auto_boost_disable(struct case_auto_boost *auto_boost);
void case_auto_boost_lid(struct case_auto_boost *auto_boost,
			 int64_t now, bool lid_open);
bool case_auto_boost_due(const struct case_auto_boost *auto_boost, int64_t now);
void case_auto_boost_started(struct case_auto_boost *auto_boost, int64_t now);
enum case_auto_boost_result case_auto_boost_sample(
	struct case_auto_boost *auto_boost, int64_t now, bool valid, uint16_t ma);
void case_auto_boost_stopped(struct case_auto_boost *auto_boost, int64_t now,
			     enum case_auto_boost_result reason);
void case_auto_boost_fault(struct case_auto_boost *auto_boost);
const char *case_auto_boost_status(const struct case_auto_boost *auto_boost);

#endif
