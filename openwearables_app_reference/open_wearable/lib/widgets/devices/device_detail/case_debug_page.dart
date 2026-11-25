import 'dart:async';
import 'package:flutter/material.dart';
import 'package:open_earable_flutter/open_earable_flutter.dart';
import 'case_product_controls.dart';
import 'case_command_error.dart';

/// Explicit diagnostics, separate from the read-only sensor mode.
class CaseDebugPage extends StatefulWidget {
  const CaseDebugPage({super.key, required this.device});
  final CaseProduct device;
  @override
  State<CaseDebugPage> createState() => _CaseDebugPageState();
}

class _CaseDebugPageState extends State<CaseDebugPage> {
  StreamSubscription<CaseProductStatus>? _subscription;
  Timer? _timer;
  bool _debug = false, _reading = false, _busy = false;
  Map<String, String> _values = {};
  String? _answer;
  DateTime? _updated;
  DateTime? _statusAt;

  @override
  void initState() {
    super.initState();
    _subscription = widget.device.caseStatusStream.listen(
      (status) {
        if (!mounted) return;
        setState(() {
          _statusAt = DateTime.now();
          _debug = status.debugMode == true;
        });
      },
      onError: (_) {
        if (mounted) {
          setState(() {
            _debug = false;
            _answer = 'Verbindung unterbrochen. Werte sind nicht aktuell.';
          });
        }
      },
    );
    _timer = Timer.periodic(const Duration(seconds: 3), (_) {
      if (mounted) {
        setState(() {
          if (_statusAt == null ||
              DateTime.now().difference(_statusAt!).inSeconds > 10) {
            _debug = false;
          }
        });
      }
      _read();
    });
  }

  Future<void> _read() async {
    if (!_debug || _reading || _busy) return;
    _reading = true;
    try {
      final values = await widget.device.readDebugTelemetry();
      if (mounted && _debug) {
        setState(() {
          _values = values;
          _updated = DateTime.now();
        });
      }
    } catch (_) {
      if (mounted) {
        setState(() {
          _updated = null;
        });
      }
    } finally {
      _reading = false;
    }
  }

  Future<void> _send(String command) async {
    if (_busy || !_debug) return;
    if (command.endsWith(' ON')) {
      final accepted = await showDialog<bool>(
        context: context,
        builder: (context) => AlertDialog(
          title: const Text('Ausgang einschalten?'),
          content: Text(
            '$command startet einen manuellen Laborversuch. Nur beaufsichtigt verwenden; Schutzgrenzen bleiben aktiv.',
          ),
          actions: [
            TextButton(
              onPressed: () => Navigator.pop(context, false),
              child: const Text('Abbrechen'),
            ),
            FilledButton(
              onPressed: () => Navigator.pop(context, true),
              child: const Text('Bestätigen'),
            ),
          ],
        ),
      );
      if (accepted != true || !mounted) return;
    }
    setState(() {
      _busy = true;
      _answer = 'Warte auf Case-Bestätigung…';
    });
    try {
      final answer = await widget.device.sendControlCommand(command);
      if (mounted) {
        setState(() {
          _answer = 'Vom Case bestätigt: $answer';
        });
      }
    } catch (error) {
      if (mounted) {
        setState(() {
          _answer = caseCommandError(error);
        });
      }
    } finally {
      if (mounted) {
        setState(() {
          _busy = false;
        });
      }
    }
  }

  @override
  void dispose() {
    _timer?.cancel();
    _subscription?.cancel();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) => Scaffold(
        appBar: AppBar(title: const Text('Case-Diagnose')),
        body: ListView(
          padding: const EdgeInsets.all(16),
          children: [
            const Text(
              'Das Öffnen dieser Seite schaltet Debug nicht automatisch ein. Beim Verlassen bleiben Modus und Ausgänge unverändert.',
            ),
            CaseProductControlsCard(
              device: widget.device,
              showDebugLink: false,
            ),
            if (!_debug)
              const Padding(
                padding: EdgeInsets.all(12),
                child: Text(
                  'Für Diagnose und manuelle Steuerung zuerst Debug einschalten.',
                ),
              ),
            if (_debug) ...[
              const SizedBox(height: 12),
              FilledButton.icon(
                onPressed: _busy ? null : () => _send('ALL OFF'),
                icon: const Icon(Icons.power_settings_new),
                label: const Text('Alle Ausgänge aus'),
              ),
              ExpansionTile(
                title: const Text('Manuelle Steuerung'),
                children: [
                  Wrap(
                    spacing: 8,
                    children: [
                      for (final command in [
                        'CHARGE ON',
                        'CHARGE OFF',
                        'BOOST ON',
                        'BOOST OFF',
                      ])
                        OutlinedButton(
                          onPressed: _busy ? null : () => _send(command),
                          child: Text(command),
                        ),
                    ],
                  ),
                ],
              ),
              if (_answer != null)
                Padding(
                  padding: const EdgeInsets.all(12),
                  child: SelectableText(_answer!),
                ),
              Text(
                _updated == null
                    ? 'Keine aktuellen Diagnosewerte'
                    : 'Messung: ${_updated!.toLocal().toString().split('.').first}',
              ),
              Opacity(
                opacity: _updated == null ||
                        DateTime.now().difference(_updated!).inSeconds > 10
                    ? 0.4
                    : 1,
                child: Column(
                  children: [
                    for (final entry in _values.entries)
                      ListTile(
                        dense: true,
                        title: Text(entry.key),
                        subtitle: SelectableText(entry.value),
                      ),
                  ],
                ),
              ),
            ],
          ],
        ),
      );
}
