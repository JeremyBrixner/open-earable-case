# Case Product integration

This fork adds native support for the `Case-Product-*` nRF5340 firmware.
It deliberately uses the device's own GATT service instead of presenting the
hardware as an OpenEarable device.

## Supported features

- Discovery by the `Case-Product-` name or the Case Product service UUID
- Live acceleration and gyroscope plots
- BME280 temperature, humidity and pressure plots
- VBAT and VBUS live plots; raw VSYS, when available, on the Debug page
- Battery NTC and nPM1300 die-temperature telemetry
- Battery percentage read from the Case's Fuel Gauge, not derived by the app from VBAT
- Compact charging, USB, lid, operating mode and firmware status
- Separate read-only sensor mode (firmware 0.4.3+) and explicit Debug page
- Confirmed manual charge/Boost commands and ALL OFF in Debug only
- MCUboot/SMP firmware updates when the SMP service is available

The controls do not bypass firmware guards. Opening the Debug page alone does
not change the hardware mode. DEBUG ON suspends the headphone automation and
leaves Case charging unchanged. Leaving the page does not turn outputs off.
The running firmware version is reported in status field V starting with 0.4.4;
older versions are labelled as not reported, never inferred from the BLE name.
Status and measurement freshness is shown; stale data is faded.
Temperature and humidity use separate charts. Chart visibility selection does
not disable acquisition or affect the existing Recorder; no second recorder
has been added. The external BME680 remains disabled.

## Local setup

The app module uses the adjacent modified Flutter library through a relative
path dependency:

```text
openwearables_app_reference/open_wearable
open_earable_flutter_reference
```

Install Flutter 3.44.0, connect a phone, then run from the app module:

```bash
flutter pub get
flutter analyze
flutter run
```

On the phone, scan for and connect to `Case-Product-028`. Sensor graphs are in
the Sensors area. Charging status and Start/Stop are on the device detail page.

## Firmware contract

Service UUID: `c35e0000-5340-4b35-8a01-112233445566`

Characteristics `c35e0001` through `c35e0009` carry UTF-8 telemetry.
Characteristic `c35e000a` accepts the UTF-8 commands `START` and `STOP`.
