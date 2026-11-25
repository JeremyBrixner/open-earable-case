#include <stddef.h>
#include <string.h>

#include "auto_boost.h"

void case_auto_boost_init(struct case_auto_boost *auto_boost)
{
	memset(auto_boost, 0, sizeof(*auto_boost));
}

void case_auto_boost_enable(struct case_auto_boost *auto_boost,
			    int64_t now, bool lid_open)
{
	case_auto_boost_init(auto_boost);
	auto_boost->enabled = true;
	auto_boost->lid_seen = true;
	auto_boost->lid_open = lid_open;
	auto_boost->next_start_ms = now + (lid_open ? 0 : CASE_AUTO_BOOST_RETRY_MS);
}

void case_auto_boost_disable(struct case_auto_boost *auto_boost)
{
	case_auto_boost_init(auto_boost);
}

void case_auto_boost_lid(struct case_auto_boost *auto_boost,
			 int64_t now, bool lid_open)
{
	if (auto_boost->lid_seen && !auto_boost->lid_open && lid_open) {
		if (auto_boost->running) {
			/* The old positive result is stale once the lid opens. Let the
			 * user remove the earbuds, then observe a fresh 30-second window. */
			auto_boost->load_confirmed = false;
			auto_boost->valid_samples = 0;
			auto_boost->load_samples = 0;
			auto_boost->window_sum_ma = 0;
			auto_boost->window_peak_ma = 0;
			auto_boost->low_windows = 0;
			auto_boost->check_ms = now + CASE_AUTO_BOOST_LID_SETTLE_MS +
					      CASE_AUTO_BOOST_WINDOW_MS;
		} else if (auto_boost->enabled) {
			auto_boost->next_start_ms = now;
		}
	}
	auto_boost->lid_seen = true;
	auto_boost->lid_open = lid_open;
}

bool case_auto_boost_due(const struct case_auto_boost *auto_boost, int64_t now)
{
	return auto_boost->enabled && !auto_boost->running &&
		now >= auto_boost->next_start_ms;
}

void case_auto_boost_started(struct case_auto_boost *auto_boost, int64_t now)
{
	auto_boost->running = true;
	auto_boost->load_confirmed = false;
	auto_boost->started_ms = now;
	auto_boost->check_ms = now + CASE_AUTO_BOOST_FIRST_CHECK_MS;
	auto_boost->valid_samples = 0;
	auto_boost->load_samples = 0;
	auto_boost->invalid_streak = 0;
	auto_boost->low_windows = 0;
	auto_boost->window_sum_ma = 0;
	auto_boost->window_peak_ma = 0;
	auto_boost->last_sample_ms = now - 1000;
	auto_boost->last_result = CASE_AUTO_BOOST_KEEP;
}

enum case_auto_boost_result case_auto_boost_sample(
	struct case_auto_boost *auto_boost, int64_t now, bool valid, uint16_t ma)
{
	if (!auto_boost->running) return CASE_AUTO_BOOST_KEEP;
	if (now < auto_boost->last_sample_ms) return CASE_AUTO_BOOST_NO_CURRENT;
	if (now - auto_boost->started_ms >= CASE_AUTO_BOOST_MAX_RUN_MS)
		return CASE_AUTO_BOOST_TIME_LIMIT;
	if (now > auto_boost->check_ms + 5000) return CASE_AUTO_BOOST_NO_CURRENT;
	/* Duplicate calls cannot manufacture independent ADC observations. */
	if (now - auto_boost->last_sample_ms < 1000) return CASE_AUTO_BOOST_KEEP;
	auto_boost->last_sample_ms = now;
	if (ma > 1000) valid = false;
	if (valid) {
		auto_boost->invalid_streak = 0;
		/* Only the last 30 seconds describe the load at check time.
		 * Earlier charge bursts must not mask a later idle earbud. */
		if (now >= auto_boost->check_ms - CASE_AUTO_BOOST_WINDOW_MS) {
			if (auto_boost->valid_samples < UINT16_MAX)
				auto_boost->valid_samples++;
			auto_boost->window_sum_ma += ma;
			if (ma > auto_boost->window_peak_ma) auto_boost->window_peak_ma = ma;
			if (ma >= CASE_AUTO_BOOST_LOAD_MA &&
			    auto_boost->load_samples < UINT16_MAX)
				auto_boost->load_samples++;
		}
	} else if (++auto_boost->invalid_streak >= 10) {
		return CASE_AUTO_BOOST_NO_CURRENT;
	}
	if (now < auto_boost->check_ms) return CASE_AUTO_BOOST_KEEP;
	if (auto_boost->valid_samples < 20)
		return CASE_AUTO_BOOST_NO_CURRENT;
	auto_boost->last_valid = auto_boost->valid_samples;
	auto_boost->last_load = auto_boost->load_samples;
	auto_boost->last_mean_ma = auto_boost->window_sum_ma / auto_boost->valid_samples;
	auto_boost->last_peak_ma = auto_boost->window_peak_ma;
	/* Strict majority at or above the experimental load threshold. A handful of
	 * charge pulses must not keep the rail alive indefinitely. Stop only
	 * after two complete low-load windows; invalid windows are faults. */
	auto_boost->load_confirmed = auto_boost->load_samples * 2U >
		auto_boost->valid_samples;
	if (auto_boost->load_confirmed) auto_boost->low_windows = 0;
	else if (++auto_boost->low_windows >= 2) return CASE_AUTO_BOOST_NO_LOAD;
	auto_boost->valid_samples = 0;
	auto_boost->load_samples = 0;
	auto_boost->window_sum_ma = 0;
	auto_boost->window_peak_ma = 0;
	auto_boost->check_ms = now + CASE_AUTO_BOOST_CHECK_MS;
	return CASE_AUTO_BOOST_KEEP;
}

void case_auto_boost_stopped(struct case_auto_boost *auto_boost, int64_t now,
			     enum case_auto_boost_result reason)
{
	auto_boost->running = false;
	auto_boost->load_confirmed = false;
	auto_boost->next_start_ms = now + CASE_AUTO_BOOST_RETRY_MS;
	auto_boost->last_result = reason;
}

void case_auto_boost_fault(struct case_auto_boost *auto_boost)
{
	auto_boost->running = false;
	auto_boost->load_confirmed = false;
	auto_boost->enabled = false;
	auto_boost->last_result = CASE_AUTO_BOOST_NO_CURRENT;
}

const char *case_auto_boost_status(const struct case_auto_boost *auto_boost)
{
	if (auto_boost->running) return "RUN";
	if (!auto_boost->enabled)
		return auto_boost->last_result == CASE_AUTO_BOOST_NO_CURRENT ?
			"FAULT" : "OFF";
	if (auto_boost->last_result == CASE_AUTO_BOOST_NO_LOAD) return "NOLOAD";
	if (auto_boost->last_result == CASE_AUTO_BOOST_TIME_LIMIT) return "LIMIT";
	return "WAIT";
}
