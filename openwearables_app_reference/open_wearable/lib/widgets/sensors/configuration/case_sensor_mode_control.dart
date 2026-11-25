import 'dart:async';

import 'package:flutter/material.dart';
import 'package:open_earable_flutter/open_earable_flutter.dart';

/// Read-only measurement mode; product charging continues in the firmware.
class CaseSensorModeControl extends StatefulWidget {
  const CaseSensorModeControl({super.key, required this.device});

  final CaseProduct device;

  @override
  State<CaseSensorModeControl> createState() => _CaseSensorModeControlState();
}

class _CaseSensorModeControlState extends State<CaseSensorModeControl> {
  StreamSubscription<CaseProductStatus>? _subscription;
  bool? _enabled;
  bool _lidOpen = false;
  bool _debugMode = false;
  bool _busy = false;
  String? _message;

  @override
  void initState() {
    super.initState();
    _listen();
  }

  void _listen() {
    _subscription = widget.device.caseStatusStream.listen(
      (status) {
        if (!mounted) return;
        setState(() {
          _enabled = status.sensorMode;
          _lidOpen = status.lidOpen == true;
          _debugMode = status.debugMode == true;
        });
      },
      onError: (_) {},
    );
  }

  @override
  void didUpdateWidget(covariant CaseSensorModeControl oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.device != widget.device) {
      _subscription?.cancel();
      _enabled = null;
      _message = null;
      _listen();
    }
  }

  @override
  void dispose() {
    _subscription?.cancel();
    super.dispose();
  }

  Future<void> _setEnabled(bool enabled) async {
    if (_busy) return;
    setState(() {
      _busy = true;
      _message = null;
    });
    try {
      final answer = await widget.device.sendControlCommand(
        enabled ? 'SENSOR MODE ON' : 'SENSOR MODE OFF',
      );
      if (!mounted) return;
      setState(() {
        _enabled = enabled;
        _message = answer;
      });
    } catch (error) {
      if (!mounted) return;
      setState(() {
        _message = error.toString().replaceFirst('Bad state: ', '');
      });
    } finally {
      if (mounted) setState(() => _busy = false);
    }
  }

  @override
  Widget build(BuildContext context) {
    final colors = Theme.of(context).colorScheme;
    final supported = _enabled != null;
    return Padding(
      padding: const EdgeInsets.fromLTRB(12, 0, 12, 12),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          SwitchListTile.adaptive(
            contentPadding: EdgeInsets.zero,
            secondary: const Icon(Icons.sensors),
            title: const Text('Sensormodus'),
            subtitle: Text(
              !supported
                  ? 'Update erforderlich: Sensormodus benötigt Firmware ab 0.4.3. Ein Upload allein aktiviert das Update nicht.'
                  : _debugMode
                      ? 'Im Debug-Modus nicht verfügbar'
                      : !_lidOpen
                          ? 'Deckel zum Starten öffnen'
                          : 'Messwerte lesen; Ladeautomatik bleibt aktiv',
            ),
            value: _enabled ?? false,
            onChanged: !supported ||
                    _busy ||
                    _debugMode ||
                    (!_lidOpen && _enabled != true)
                ? null
                : _setEnabled,
          ),
          Text(
            'Beschleunigung, Gyroskop, Klima, Druck und Versorgungswerte '
            'erscheinen unter „Live Data“. Beim Schließen endet der Modus.',
            style: Theme.of(context).textTheme.bodySmall,
          ),
          if (_busy) const LinearProgressIndicator(),
          if (_message != null) ...[
            const SizedBox(height: 8),
            Text(_message!, style: TextStyle(color: colors.primary)),
          ],
        ],
      ),
    );
  }
}
