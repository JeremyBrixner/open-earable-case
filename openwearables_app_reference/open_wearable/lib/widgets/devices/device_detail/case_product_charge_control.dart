import 'package:flutter/material.dart';
import 'package:open_earable_flutter/open_earable_flutter.dart';
import 'package:open_wearable/widgets/app_toast.dart';
import 'package:open_wearable/widgets/common/app_section_card.dart';

class CaseProductChargeControlCard extends StatefulWidget {
  const CaseProductChargeControlCard({
    super.key,
    required this.control,
  });

  final CaseProductChargeControl control;

  @override
  State<CaseProductChargeControlCard> createState() =>
      _CaseProductChargeControlCardState();
}

class _CaseProductChargeControlCardState
    extends State<CaseProductChargeControlCard> {
  late Stream<String> _statusStream;
  bool _busy = false;

  @override
  void initState() {
    super.initState();
    _statusStream = widget.control.chargeStatusStream;
  }

  @override
  void didUpdateWidget(covariant CaseProductChargeControlCard oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.control != widget.control) {
      _statusStream = widget.control.chargeStatusStream;
    }
  }

  Future<void> _send({required bool start}) async {
    if (_busy) return;
    setState(() => _busy = true);
    try {
      if (start) {
        await widget.control.startCharging();
      } else {
        await widget.control.stopCharging();
      }
      if (!mounted) return;
      AppToast.show(
        context,
        message: start ? 'Start request sent.' : 'Stop request sent.',
        type: AppToastType.success,
        icon: start ? Icons.battery_charging_full : Icons.stop_circle_outlined,
      );
    } catch (_) {
      if (!mounted) return;
      AppToast.show(
        context,
        message: 'The charging command could not be sent.',
        type: AppToastType.error,
        icon: Icons.error_outline,
      );
    } finally {
      if (mounted) setState(() => _busy = false);
    }
  }

  @override
  Widget build(BuildContext context) {
    final theme = Theme.of(context);
    return AppSectionCard(
      title: 'Case charging',
      subtitle:
          'Supervised prototype charging at 200 mA. Firmware temperature and voltage guards remain active.',
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          StreamBuilder<String>(
            stream: _statusStream,
            initialData: 'Reading status…',
            builder: (context, snapshot) {
              final status = snapshot.hasError
                  ? 'Status unavailable'
                  : snapshot.data ?? 'Reading status…';
              return Row(
                children: [
                  Icon(
                    status.contains('CHARG')
                        ? Icons.battery_charging_full
                        : Icons.battery_std_outlined,
                    color: theme.colorScheme.primary,
                  ),
                  const SizedBox(width: 10),
                  Expanded(
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        Text(
                          'Device status',
                          style: theme.textTheme.labelMedium,
                        ),
                        Text(
                          status,
                          style: theme.textTheme.bodyMedium?.copyWith(
                            fontWeight: FontWeight.w600,
                          ),
                        ),
                      ],
                    ),
                  ),
                ],
              );
            },
          ),
          const SizedBox(height: 12),
          Row(
            children: [
              Expanded(
                child: FilledButton.icon(
                  onPressed: _busy ? null : () => _send(start: true),
                  icon: const Icon(Icons.play_arrow_rounded),
                  label: const Text('Start'),
                ),
              ),
              const SizedBox(width: 10),
              Expanded(
                child: OutlinedButton.icon(
                  onPressed: _busy ? null : () => _send(start: false),
                  icon: const Icon(Icons.stop_rounded),
                  label: const Text('Stop'),
                ),
              ),
            ],
          ),
        ],
      ),
    );
  }
}
