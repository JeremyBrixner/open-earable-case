# Case product candidate 0.5.14 — Eaton NTC

Version 0.5.14 adds a short lid-opening battery indication; see
[`docs/FIRMWARE_0514.md`](../docs/FIRMWARE_0514.md). The user confirmed all
three colors on their Case. The signed 0.5.14 USB update is in `releases/`;
the 0.5.13 reference image remains unchanged. Editing these sources or
downloading the repository does not update a physical Case.

Inherited charging behavior and checks for the 0.5.13 base:
[`docs/FIRMWARE_0513.md`](../docs/FIRMWARE_0513.md).
Research measurements and historical development snapshots are archived
privately, not included in this publication snapshot.

Closed ECO now suspends both environmental and motion sampling, disables BLE,
and pauses the USB controller without deinitializing its cable-detection/DFU
context. Hall/USB events wake the supervisor. Safety sampling is at most 5 s
apart only during healthy idle above 3.55 V; low voltage, charging and Boost
retain the 1-s cadence. No motion capture in closed ECO. Hardware validation
of current consumption and repeated USB/BLE wake remains required.

This is a **supervised evaluation candidate**, not an unattended or security-
qualified product release. Voltage, temperature, current and timeout guards
remain active and must be validated on the actual hardware.

## User-visible behavior

- On a confirmed closed-to-open lid transition, show one 500-ms battery pulse:
  red at <=20%, yellow at >20% through 80%, green above 80%. Initial/final dark
  gaps make it visible over the normal status. This uses the estimated Case
  SoC, not a new battery measurement or safety threshold. No color is invented
  for unknown/invalid SoC. Faults and USB-connection indications take priority.
- Product policy starts after every reboot. The charger starts automatically
  on valid USB-C. Boost starts on a stable closed-to-open lid transition and
  checks again after 24 hours of continuous powered uptime, including with the
  lid closed. An active window lasts at most 90 minutes. On battery, the
  previously tested total-discharge-current heuristic can stop Boost when no
  load is detected. With USB-C a guarded temporary battery-source probe
  estimates aggregate load, not individual-earbud SOC or actual full charge.
- USB load probing is enabled by default: earliest first probe after 60 s,
  then at least five minutes after the previous probe ends. It measures for
  15 s, adding a separate 45 s confirmation only for low load. The hard
  90-minute product window still wins. `PROBE OFF` disables probing until reboot.
- During shared USB charging, headphones take priority. Case charging can
  ramp above its initial 100 mA reservation up to the thermal maximum of
  400 mA. Input limiting or fresh VBUS below 4.70 V reduces or pauses only
  Case charging; recovery requires ten suitable checks at >=4.80 V.
  All actual safety faults can still stop both outputs.
- Three spaced, unambiguous 1.5/3 A CC advertisements permit a conservative
  1 A input ceiling; otherwise the existing 500 mA policy is retained.
  This is not USB-PD voltage negotiation. `USB STATUS` exposes the source
  limit, CC status, fresh input voltage and programmed Case current without
  enabling Debug or interrupting the USB load probe. Increased-current
  thermal suitability still requires physical validation on the actual PCB.
- Bluetooth defaults to lid-open-only. `MODE ALWAYS` keeps BLE available with
  the lid closed; `MODE ECO` restores lid-open-only. The selection is retained
  across verified software/watchdog resets, not Ship or loss of supply.
- In normal mode, GATT characteristics 16 and 17 give the Fuel Gauge SoC and
  compact case status. Characteristic 10 accepts `STATUS`, `MODE ALWAYS`,
  `MODE ECO`, `SENSOR MODE ON/OFF`, and `DEBUG ON`. The status includes
  `M=A/E` (Bluetooth mode), `D=0/1` (Debug), `S=0/1` (Sensor mode),
  and `V` (actual running image version, available since 0.4.4).
- `SENSOR MODE ON` exposes read-only motion, climate and power measurements
  (characteristics 1-8) while product charging/Boost policy continues. It
  requires a stable open lid and ends when the lid closes, Hall fails, Debug
  starts, or the device reboots. Charger controls and RAM history remain
  Debug-only. The sensor mode is RAM-only and off after reboot.
- `DEBUG ON` suspends automatic Boost, keeps an already running safe Case charge,
  and enables the guarded lab commands such as `CHARGE ON/OFF`, `BOOST ON/OFF`,
  `LOG NEXT`, and `LOG ACK n`. `DEBUG OFF` requires Boost off, then restores
  product policy. A new lid close/open or 24-hour interval starts its next
  Boost window. Debug is RAM-only and off after reboot.
- The optional external BME680 is intentionally disabled.

`HP=ON` means that the 5 V headphone charging output is enabled. It does **not**
prove that an earbud is inserted or accepting charge. The SoC is the Jauch
LP523450JUNEU 25 °C model output; it is not used for safety decisions.
The public SoC display now anchors 100% only after the nPM1300 reports charge
complete. The raw full point is not hard-coded:
the first confirmed full point of each boot between 80% and 100% establishes
a RAM-only upper scale. The lower endpoint still uses the unvalidated model
0%; a controlled discharge must establish a reliable lower anchor. Neither
display calibration nor the model controls any power safety decision. A cold
boot loses the anchor; a validated warm-reset checkpoint can restore it.

An armed charger that resumes after USB-C is reconnected claims the automatic
attempt for that VBUS session. A completed session must not trigger a new
automatic charge attempt while the same USB connection remains present.

The gauge reports USB and charger transitions to Nordic's library and
retains its runtime estimate through temporary current-ADC gaps. It still
can restore a bounded, integrity-checked checkpoint after a software/watchdog
reset, but starts a new estimate after Ship or power loss: the existing 1 MiB
flash layout has no spare persistent partition. A large SoC jump after a cold
restart remains possible; validate the gauge before treating its percentage
as a product-grade reading. Once the nPM1300 reports full and turns its
charger off, the gauge uses fresh voltage and temperature with approximately
zero battery current only when USB is present and Boost is off. Do not
interpret Ship as the model's 0% point.

## Still required before a release

- Validate low-battery Boost cutoff, PMIC Ship entry, USB wake, automatic
  recharge, 24-hour retry, lid/BLE behavior, and charging/Boost concurrency on
  the physical PCB over long runs. A host test or successful compile is not a
  hardware safety validation. The 24-hour timer resets on power loss or Ship.
- Replace the SDK's public development signing key. BLE DFU and `DEBUG ON` are
  currently unauthenticated; add authenticated access and threat testing.
- Provide a real rollback/recovery plan: the installed MCUboot is overwrite-
  only. Keep SWD/J-Link recovery available during testing.
- Build and install the modified OE app; source changes alone do not update
  the iPhone app.

Do not flash this candidate without a connected recovery path and a supervised
first-boot test. Do not leave it charging or Boosting unattended overnight yet.
