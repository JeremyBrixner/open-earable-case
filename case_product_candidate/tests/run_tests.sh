#!/bin/sh
set -eu

test_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cc -std=c11 -Wall -Wextra -Werror -I"$test_dir/../src" \
  "$test_dir/test_status_led_policy.c" -o /tmp/case_status_led_policy_test
/tmp/case_status_led_policy_test
cc -std=c11 -Wall -Wextra -Werror -I"$test_dir/stubs" -I"$test_dir/../src" \
  "$test_dir/test_usb_load_probe.c" "$test_dir/../src/usb_load_probe.c" \
  "$test_dir/../src/charge_manager.c" "$test_dir/../src/product_policy.c" \
  -o /tmp/case_usb_load_probe_test
/tmp/case_usb_load_probe_test
cc -std=c11 -Wall -Wextra -Werror -I"$test_dir/../src" \
  "$test_dir/test_usb_led_policy.c" -o /tmp/case_usb_led_policy_test
/tmp/case_usb_led_policy_test
cc -std=c11 -Wall -Wextra -Werror -I"$test_dir/../src" \
  "$test_dir/test_battery_led_policy.c" -o /tmp/case_battery_led_policy_test
/tmp/case_battery_led_policy_test
cc -std=c11 -Wall -Wextra -Werror -I"$test_dir/stubs" -I"$test_dir/../src" \
  "$test_dir/test_status_led.c" -o /tmp/case_status_led_test
/tmp/case_status_led_test
output=/tmp/case_product_fw_test_power_telemetry
charge_output=/tmp/case_product_fw_test_charge_manager
safe_output=/tmp/case_lab_fw_test_power_safe
history_output=/tmp/case_lab_fw_test_history
auto_output=/tmp/case_lab_fw_test_auto_boost
low_output=/tmp/case_lab_fw_test_low_battery
discharge_output=/tmp/case_lab_fw_test_discharge_policy
gauge_output=/tmp/case_lab_fw_test_fuel_gauge
auto_charge_output=/tmp/case_product_fw_test_auto_charge_policy

cc -std=c11 -Wall -Wextra -Werror \
	-I"$test_dir/stubs" \
	-I"$test_dir/../src" \
	"$test_dir/test_power_telemetry.c" -lm -o "$output"
"$output"

cc -std=c11 -Wall -Wextra -Werror \
	-I"$test_dir/stubs" \
	-I"$test_dir/../src" \
	"$test_dir/test_charge_manager.c" "$test_dir/../src/product_policy.c" -lm -o "$charge_output"
"$charge_output"

cc -std=c11 -Wall -Wextra -Werror \
	-I"$test_dir/stubs" \
	-I"$test_dir/../src" \
	"$test_dir/test_power_safe.c" -lm -o "$safe_output"
"$safe_output"

cc -std=c11 -Wall -Wextra -Werror \
	"$test_dir/test_lab_history.c" -o "$history_output"
"$history_output"

cc -std=c11 -Wall -Wextra -Werror \
	-I"$test_dir/../src" \
	"$test_dir/test_auto_boost.c" -o "$auto_output"
"$auto_output"

cc -std=c11 -Wall -Wextra -Werror \
	-I"$test_dir/../src" \
	"$test_dir/test_low_battery.c" -o "$low_output"
"$low_output"

cc -std=c11 -Wall -Wextra -Werror \
	-I"$test_dir/../src" \
	"$test_dir/test_discharge_policy.c" -o "$discharge_output"
"$discharge_output"

cc -std=c11 -Wall -Wextra -Werror \
	-I/opt/nordic/ncs/v3.3.3/nrfxlib/nrf_fuel_gauge/include \
	"$test_dir/test_fuel_gauge.c" -lm -o "$gauge_output"
"$gauge_output"

cc -std=c11 -Wall -Wextra -Werror \
	-I"$test_dir/../src" \
	"$test_dir/test_auto_charge_policy.c" -o "$auto_charge_output"
"$auto_charge_output"

cc -std=c11 -Wall -Wextra -Werror "$test_dir/test_product_policy.c" \
  -o /tmp/case_product_policy_test
/tmp/case_product_policy_test

cc -std=c11 -Wall -Wextra -Werror -I"$test_dir/../src" \
  "$test_dir/test_eco_policy.c" -o /tmp/case_product_eco_policy_test
/tmp/case_product_eco_policy_test

cc -std=c11 -Wall -Wextra -Werror -I"$test_dir/../src" \
  "$test_dir/test_supervisor_policy.c" -o /tmp/case_product_supervisor_policy_test
/tmp/case_product_supervisor_policy_test

cc -std=c11 -Wall -Wextra -Werror -I"$test_dir/stubs" -I"$test_dir/../src" \
  "$test_dir/test_supervisor_integration.c" "$test_dir/../src/charge_manager.c" \
  "$test_dir/../src/power_telemetry.c" "$test_dir/../src/power_safe.c" \
  "$test_dir/../src/product_policy.c" -lm -o /tmp/case_product_supervisor_integration_test
/tmp/case_product_supervisor_integration_test
