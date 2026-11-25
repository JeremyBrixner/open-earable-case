/// Charge control exposed by the Case Product prototype firmware.
///
/// Implementations must preserve the safety checks enforced by the firmware;
/// this capability only transports explicit operator requests.
abstract class CaseProductChargeControl {
  Future<void> startCharging();

  Future<void> stopCharging();

  Future<String> readChargeStatus();

  Stream<String> get chargeStatusStream;
}
