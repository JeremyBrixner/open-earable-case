import 'dart:async';

import 'package:flutter/material.dart';
import 'package:open_earable_flutter/open_earable_flutter.dart';
import 'package:open_wearable/widgets/common/app_section_card.dart';
import 'package:open_wearable/widgets/devices/device_status_pills.dart';

/// Compact charging indicator beside the existing fuel-gauge battery pill.
class CaseProductOverviewStatus extends StatefulWidget {
  const CaseProductOverviewStatus({super.key, required this.device});

  final CaseProduct device;

  @override
  State<CaseProductOverviewStatus> createState() =>
      _CaseProductOverviewStatusState();
}

class _CaseProductOverviewStatusState extends State<CaseProductOverviewStatus> {
  late Stream<CaseProductStatus> _statusStream;

  @override
  void initState() {
    super.initState();
    _statusStream =
        widget.device.caseStatusStream.timeout(const Duration(seconds: 12));
  }

  @override
  void didUpdateWidget(covariant CaseProductOverviewStatus oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.device != widget.device) {
      _statusStream =
          widget.device.caseStatusStream.timeout(const Duration(seconds: 12));
    }
  }

  @override
  Widget build(BuildContext context) {
    return StreamBuilder<CaseProductStatus>(
      stream: _statusStream,
      builder: (context, snapshot) {
        if (snapshot.hasError) {
          return const DeviceMetadataBubble(label: 'Ladestatus --');
        }
        final status = snapshot.data;
        if (status == null) {
          return const DeviceMetadataBubble(label: 'Ladestatus ...');
        }
        final label = switch (status.caseChargingState) {
          'ON' => 'Case lädt',
          'FULL' => 'Case voll',
          'PAUSE' => 'Laden pausiert',
          'FAULT' || 'BLOCKED' => 'Ladefehler',
          _ => null,
        };
        return Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Wrap(
              spacing: 6,
              runSpacing: 6,
              children: [
                if (label != null) DeviceMetadataBubble(label: label),
                DeviceMetadataBubble(
                  label:
                      'Versorgung ${status.headphoneChargingOutputOn ? 'an' : 'aus'}',
                ),
                DeviceMetadataBubble(
                  label: status.usbConnected ? 'USB-C an' : 'Akkubetrieb',
                ),
                DeviceMetadataBubble(
                  label: status.lidOpen == null
                      ? 'Deckel unbekannt'
                      : status.lidOpen!
                          ? 'Deckel offen'
                          : 'Deckel zu',
                ),
              ],
            ),
            const SizedBox(height: 4),
            Text(
              '${status.modeLabel} · FW ${status.firmwareVersion ?? 'nicht gemeldet'}',
              style: Theme.of(context).textTheme.bodySmall,
            ),
          ],
        );
      },
    );
  }
}

/// Read-only status in product mode. The battery percentage is shown by the
/// app's normal battery widget through BatteryLevelStatus (fuel gauge).
class CaseProductStatusCard extends StatefulWidget {
  const CaseProductStatusCard({super.key, required this.device});

  final CaseProduct device;

  @override
  State<CaseProductStatusCard> createState() => _CaseProductStatusCardState();
}

class _CaseProductStatusCardState extends State<CaseProductStatusCard> {
  DateTime? _lastUpdate;
  Timer? _clock;
  late Stream<CaseProductStatus> _statusStream;
  late Stream<int> _batteryStream;

  @override
  void initState() {
    super.initState();
    _statusStream = _watch();
    _batteryStream = widget.device.batteryPercentageStream;
    _clock = Timer.periodic(const Duration(seconds: 1), (_) {
      if (mounted) setState(() {});
    });
  }

  Stream<CaseProductStatus> _watch() => widget.device.caseStatusStream.map((s) {
        _lastUpdate = DateTime.now();
        return s;
      });

  @override
  void dispose() {
    _clock?.cancel();
    super.dispose();
  }

  @override
  void didUpdateWidget(covariant CaseProductStatusCard oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.device != widget.device) {
      _lastUpdate = null;
      _statusStream = _watch();
      _batteryStream = widget.device.batteryPercentageStream;
    }
  }

  @override
  Widget build(BuildContext context) {
    return AppSectionCard(
      title: 'Case',
      subtitle: 'Akku und Ladezustand',
      child: StreamBuilder<CaseProductStatus>(
        stream: _statusStream,
        builder: (context, snapshot) {
          final status = snapshot.data;
          if (status == null) {
            return Text(
              snapshot.hasError
                  ? 'Status nicht verfügbar – bitte neu verbinden'
                  : 'Status wird gelesen…',
            );
          }
          final age = _lastUpdate == null
              ? null
              : DateTime.now().difference(_lastUpdate!).inSeconds;
          final stale = snapshot.hasError || age == null || age > 10;
          final caseText = switch (status.caseChargingState) {
            'ON' => 'Case lädt',
            'FULL' => 'Case voll',
            'PAUSE' => 'Case-Laden pausiert',
            'FAULT' => 'Case-Ladefehler',
            'ARMED' => 'Case-Laden wartet',
            'BLOCKED' => 'Case-Laden gesperrt',
            _ => 'Case lädt nicht',
          };
          final chargeColor = switch (status.caseChargingState) {
            'ON' => Colors.orange.shade800,
            'FULL' => Colors.green.shade700,
            'FAULT' || 'BLOCKED' => Theme.of(context).colorScheme.error,
            _ => Theme.of(context).colorScheme.onSurfaceVariant,
          };
          return Opacity(
            opacity: stale ? 0.45 : 1,
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(
                  '${status.modeLabel} · ${stale ? 'Keine aktuellen Daten' : 'Aktuell'}',
                  style: Theme.of(context).textTheme.labelLarge,
                ),
                Text(
                  'Firmware: ${status.firmwareVersion ?? 'Version nicht gemeldet'}',
                  style: Theme.of(context).textTheme.bodySmall,
                ),
                Text(
                  status.debugMode == true
                      ? 'Kopfhörer-Automatik pausiert; Case-Laden unverändert'
                      : status.debugMode == false
                          ? 'Ladeautomatik aktiv; Sensoransicht nur lesend'
                          : 'Automatikzustand nicht gemeldet',
                  style: Theme.of(context).textTheme.bodySmall,
                ),
                Text(
                  age == null
                      ? 'Warte auf Messwerte'
                      : 'Letzte Meldung vor $age s',
                  style: Theme.of(context).textTheme.bodySmall,
                ),
                const SizedBox(height: 12),
                Row(
                  children: [
                    Icon(
                      Icons.battery_charging_full,
                      color: chargeColor,
                      size: 32,
                    ),
                    const SizedBox(width: 10),
                    Expanded(
                      child: Text(
                        caseText,
                        style:
                            Theme.of(context).textTheme.titleMedium?.copyWith(
                                  fontWeight: FontWeight.w700,
                                ),
                      ),
                    ),
                    StreamBuilder<int>(
                      stream: _batteryStream,
                      builder: (context, battery) => Text(
                        battery.hasData && !battery.hasError
                            ? '${battery.data} %'
                            : '-- %',
                        style:
                            Theme.of(context).textTheme.headlineSmall?.copyWith(
                                  fontWeight: FontWeight.bold,
                                  color: battery.hasData ? chargeColor : null,
                                ),
                      ),
                    ),
                  ],
                ),
                const SizedBox(height: 16),
                Wrap(
                  spacing: 8,
                  runSpacing: 8,
                  children: [
                    _CaseStatusTile(
                      icon: Icons.headphones,
                      title: 'Kopfhörerversorgung',
                      value: status.headphoneChargingOutputOn ? 'An' : 'Aus',
                    ),
                    _CaseStatusTile(
                      icon: Icons.usb,
                      title: 'USB-C',
                      value: status.usbConnected ? 'Angeschlossen' : 'Getrennt',
                    ),
                    _CaseStatusTile(
                      icon: Icons.sensor_door_outlined,
                      title: 'Deckel',
                      value: switch (status.lidOpen) {
                        true => 'Offen',
                        false => 'Geschlossen',
                        null => 'Unbekannt',
                      },
                    ),
                  ],
                ),
                if (status.lowBattery || status.fault) ...[
                  const SizedBox(height: 12),
                  Text(
                    status.fault ? 'Case-Fehler' : 'Case-Akku niedrig',
                    style:
                        TextStyle(color: Theme.of(context).colorScheme.error),
                  ),
                ],
                if (status.headphoneChargingOutputOn)
                  Padding(
                    padding: const EdgeInsets.only(top: 12),
                    child: Text(
                      'Ausgang aktiv – eingesetzte Kopfhörer werden nicht sicher erkannt.',
                      style: Theme.of(context).textTheme.bodySmall,
                    ),
                  ),
              ],
            ),
          );
        },
      ),
    );
  }
}

class _CaseStatusTile extends StatelessWidget {
  const _CaseStatusTile({
    required this.icon,
    required this.title,
    required this.value,
  });

  final IconData icon;
  final String title;
  final String value;

  @override
  Widget build(BuildContext context) {
    final colorScheme = Theme.of(context).colorScheme;
    return Container(
      width: 150,
      padding: const EdgeInsets.all(10),
      decoration: BoxDecoration(
        color: colorScheme.primaryContainer.withValues(alpha: 0.35),
        borderRadius: BorderRadius.circular(12),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Icon(icon, color: colorScheme.primary, size: 20),
          const SizedBox(height: 6),
          Text(title, style: Theme.of(context).textTheme.bodySmall),
          Text(
            value,
            style: Theme.of(context).textTheme.bodyMedium?.copyWith(
                  fontWeight: FontWeight.w600,
                ),
          ),
        ],
      ),
    );
  }
}
