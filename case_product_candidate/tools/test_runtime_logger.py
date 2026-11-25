"""Offline checks for the logger binary; no Bluetooth or live measurements."""
import csv
from pathlib import Path
import subprocess

binary = Path(__file__).with_name("case_runtime_logger")
result = subprocess.run([str(binary), "--self-test"], check=True, capture_output=True, text=True)
test_dir = Path(next(line.removeprefix("OFFLINE TEST: ") for line in result.stdout.splitlines()
                     if line.startswith("OFFLINE TEST: ")))
with next(test_dir.glob("*_samples.csv")).open() as stream:
    rows = list(csv.DictReader(stream))
with next(test_dir.glob("*_events.csv")).open() as stream:
    events = list(csv.DictReader(stream))
assert len(rows) == 8
assert all(len(row) == 61 and None not in row and None not in row.values() for row in rows)
assert rows[0]["marker"] == 'TEST, "CSV"'
assert rows[0]["acc_x_mm_s2"] == "-12" and rows[0]["gyro_y_mrad_s"] == "-2"
assert rows[0]["ambient_temperature_c"] == "24.50"
assert rows[0]["relative_humidity_percent"] == "41.20"
assert rows[0]["pressure_hpa"] == "1013.25"
assert rows[0]["test_condition"] == "OK"
assert rows[1]["ibat_ma_approx"] == "" and rows[1]["ibat_quality"] == "NA:OFF"
assert rows[2]["vbat_mv"] == "" and rows[2]["test_condition"] != "OK"
assert rows[3]["acc_x_mm_s2"] == "" and rows[3]["acc_raw"] == "ERR:-5"
assert rows[4]["connection"] == "disconnected" and rows[4]["pressure_hpa"] == ""
assert rows[4]["valid_coverage_s"] == rows[3]["valid_coverage_s"]
assert float(rows[5]["trial_elapsed_s"]) >= 28800
assert rows[-1]["trial_state"] == "ended"
kinds = [event["event"] for event in events]
assert kinds.count("TRIAL_START_REJECTED") == 1
assert kinds.count("TRIAL_START") == 1
assert kinds.count("EIGHT_HOURS_ELAPSED") == 1
assert kinds.count("TRIAL_END") == 1
assert "TRIAL_DATA_RECOVERED" in kinds
assert "COMMAND" not in kinds  # offline test cannot send hardware writes
print("PASS: 61 CSV columns; units, quoting, invalid/stale/disconnected values; guarded start; 8h timer/end.")
print("Synthetic test files:", test_dir)
