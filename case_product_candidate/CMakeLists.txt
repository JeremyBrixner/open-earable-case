cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(case_product_fw)

target_sources(app PRIVATE
  src/main.c
  src/charge_manager.c
  src/power_safe.c
  src/power_telemetry.c
  src/sensor_service.c
  src/lab_history.c
  src/auto_boost.c
  src/low_battery.c
  src/status_led.c
  src/fuel_gauge.c
  src/product_policy.c
  src/product_runtime.c
  src/eco_runtime.c
  src/usb_load_probe.c
)

target_link_libraries(app PRIVATE m)
