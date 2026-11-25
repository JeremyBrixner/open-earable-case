import 'dart:async';

import 'package:flutter/material.dart';
import 'package:open_earable_flutter/open_earable_flutter.dart';
import 'package:open_wearable/widgets/common/app_section_card.dart';
import 'case_debug_page.dart';
import 'case_command_error.dart';

/// Product-mode switches. Firmware 0.4.x does not report MODE or DEBUG in its
/// compact status, so values are only shown as confirmed after a command.
class CaseProductControlsCard extends StatefulWidget {
  const CaseProductControlsCard({
    super.key,
    required this.device,
    this.showDebugLink = true,
  });
  final bool showDebugLink;

  final CaseProduct device;

  @override
  State<CaseProductControlsCard> createState() =>
      _CaseProductControlsCardState();
}

class _CaseProductControlsCardState extends State<CaseProductControlsCard> {
  bool? _alwaysConnected;
  bool? _debugMode;
  bool _busy = false;
  StreamSubscription<CaseProductStatus>? _statusSubscription;
  String? _message;
  bool _isError = false;

  @override
  void initState() {
    super.initState();
    _listenStatus();
  }

  void _listenStatus() {
    _statusSubscription = widget.device.caseStatusStream.listen(
      (status) {
        if (!mounted) return;
        if (status.alwaysConnected == null && status.debugMode == null) return;
        setState(() {
          if (status.alwaysConnected != null) {
            _alwaysConnected = status.alwaysConnected;
          }
          if (status.debugMode != null) _debugMode = status.debugMode;
        });
      },
      onError: (_) {},
    );
  }

  @override
  void didUpdateWidget(covariant CaseProductControlsCard oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.device != widget.device) {
      _statusSubscription?.cancel();
      _alwaysConnected = null;
      _debugMode = null;
      _message = null;
      _listenStatus();
    }
  }

  @override
  void dispose() {
    _statusSubscription?.cancel();
    super.dispose();
  }

  Future<void> _setMode(bool always) async {
    await _send(always ? 'MODE ALWAYS' : 'MODE ECO', () {
      _alwaysConnected = always;
    });
  }

  Future<void> _setDebug(bool enabled) async {
    if (enabled) {
      final confirmed = await showDialog<bool>(
        context: context,
        builder: (context) => AlertDialog(
          title: const Text('Debug-Modus einschalten?'),
          content: const Text(
            'Das automatische Kopfhörer-Laden wird gestoppt. Das Case-Laden '
            'bleibt unverändert. Im Debug-Modus sind manuelle Befehle möglich.',
          ),
          actions: [
            TextButton(
              onPressed: () => Navigator.of(context).pop(false),
              child: const Text('Abbrechen'),
            ),
            FilledButton(
              onPressed: () => Navigator.of(context).pop(true),
              child: const Text('Einschalten'),
            ),
          ],
        ),
      );
      if (confirmed != true || !mounted) return;
    }
    await _send(enabled ? 'DEBUG ON' : 'DEBUG OFF', () {
      _debugMode = enabled;
      // Firmware changes the radio mode as part of these commands.
      _alwaysConnected = enabled;
    });
  }

  Future<void> _send(String command, VoidCallback onSuccess) async {
    if (_busy) return;
    setState(() {
      _busy = true;
      _message = null;
    });
    try {
      final response = await widget.device.sendControlCommand(command);
      if (!mounted) return;
      setState(() {
        onSuccess();
        _message = response;
        _isError = false;
      });
    } catch (error) {
      if (!mounted) return;
      setState(() {
        _message = caseCommandError(error);
        _isError = true;
      });
    } finally {
      if (mounted) setState(() => _busy = false);
    }
  }

  @override
  Widget build(BuildContext context) {
    final colors = Theme.of(context).colorScheme;
    return AppSectionCard(
      title: 'Case-Einstellungen',
      subtitle:
          'Änderungen werden erst nach Bestätigung durch das Case übernommen.',
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          SwitchListTile.adaptive(
            contentPadding: EdgeInsets.zero,
            secondary: const Icon(Icons.bluetooth),
            title: const Text('Dauerhaft verbunden'),
            subtitle: Text(
              _alwaysConnected == null
                  ? 'Aktueller Modus nicht auslesbar'
                  : _alwaysConnected!
                      ? 'Bluetooth auch bei geschlossenem Deckel'
                      : 'Bluetooth nur bei offenem Deckel',
            ),
            value: _alwaysConnected ?? false,
            onChanged: _busy ? null : _setMode,
          ),
          if (_alwaysConnected == null)
            TextButton(
              onPressed: _busy ? null : () => _setMode(false),
              child: const Text('Modus „nur bei offenem Deckel“ festlegen'),
            ),
          if (widget.showDebugLink)
            ListTile(
              contentPadding: EdgeInsets.zero,
              leading: const Icon(Icons.developer_mode),
              title: const Text('Diagnose & Debug'),
              subtitle: const Text('Technische Werte und manuelle Steuerung'),
              trailing: const Icon(Icons.chevron_right),
              onTap: () => Navigator.of(context).push(
                MaterialPageRoute<void>(
                  builder: (_) => CaseDebugPage(device: widget.device),
                ),
              ),
            ),
          if (!widget.showDebugLink) ...[
            const Divider(),
            SwitchListTile.adaptive(
              contentPadding: EdgeInsets.zero,
              secondary: const Icon(Icons.developer_mode),
              title: const Text('Debug-Modus'),
              subtitle: Text(
                _debugMode == null
                    ? 'Aktueller Modus nicht auslesbar'
                    : _debugMode!
                        ? 'Automatik aus; Diagnose und manuelle Befehle möglich'
                        : 'Normalbetrieb mit Ladeautomatik',
              ),
              value: _debugMode ?? false,
              onChanged: _busy ? null : _setDebug,
            ),
            if (_debugMode == null)
              TextButton(
                onPressed: _busy ? null : () => _setDebug(false),
                child: const Text('Normalbetrieb festlegen'),
              ),
          ],
          if (_busy) const LinearProgressIndicator(),
          if (_message != null) ...[
            const SizedBox(height: 8),
            Text(
              _message!,
              style: TextStyle(
                color: _isError ? colors.error : colors.primary,
              ),
            ),
          ],
        ],
      ),
    );
  }
}
