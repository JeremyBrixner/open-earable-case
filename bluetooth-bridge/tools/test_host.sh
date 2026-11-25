#!/usr/bin/env bash
# Build/run signal-conversion tests only. Does not access boards or radios.
set -euo pipefail
bridge_root="$(cd "$(dirname "$0")/.." && pwd)"
bridge_test_dir="$(mktemp -d /private/tmp/bridge-host-tests.XXXXXX)"
for bridge_mode in music telephony; do
  bridge_src="$bridge_root/$bridge_mode/firmware/nrf/src"
  clang -fsanitize=address,undefined -g -I"$bridge_src" \
    "$bridge_root/$bridge_mode/tests/resample_host.c" \
    "$bridge_src/resample.c" -lm -o "$bridge_test_dir/$bridge_mode"
done
"$bridge_test_dir/music" 44100 > /dev/null
"$bridge_test_dir/music" 48000 > /dev/null
"$bridge_test_dir/telephony" 8000 > /dev/null
"$bridge_test_dir/telephony" 16000 > /dev/null
bridge_src="$bridge_root/telephony/firmware/nrf/src"
clang -fsanitize=address,undefined -g -I"$bridge_src" \
  "$bridge_root/telephony/tests/call_rate_test.c" \
  "$bridge_src/resample.c" -lm -o "$bridge_test_dir/call-rate"
"$bridge_test_dir/call-rate" 8000 16000 1000 > /dev/null
"$bridge_test_dir/call-rate" 16000 8000 1000 > /dev/null
printf 'Hosttests erfolgreich. Testprogramme liegen in %s\n' "$bridge_test_dir"
