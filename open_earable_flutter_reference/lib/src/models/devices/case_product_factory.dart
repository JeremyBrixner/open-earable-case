import 'package:universal_ble/universal_ble.dart';

import '../../fota/firmware_slot_manager_impl.dart';
import '../capabilities/fota_capability.dart';
import '../capabilities/fota_slot_info_capability.dart';
import '../wearable_factory.dart';
import 'case_product.dart';
import 'discovered_device.dart';
import 'wearable.dart';

class CaseProductFactory extends WearableFactory {
  @override
  Set<String> get usedServiceUuids => const {
        CaseProduct.serviceUuid,
        mcuMgrSmpServiceUuid,
      };

  @override
  Future<bool> matches(
    DiscoveredDevice device,
    List<BleService> services,
  ) async {
    return device.name.startsWith('Case-Product-') ||
        services.any((service) =>
            service.uuid.toLowerCase() == CaseProduct.serviceUuid);
  }

  @override
  Future<Wearable> createFromDevice(
    DiscoveredDevice device, {
    Set<ConnectionOption> options = const {},
  }) async {
    if (bleManager == null || disconnectNotifier == null) {
      throw StateError('CaseProductFactory has not been initialized');
    }

    final wearable = CaseProduct(
      name: device.name,
      disconnectNotifier: disconnectNotifier!,
      bleManager: bleManager!,
      discoveredDevice: device,
    );

    if (await bleManager!.hasService(
      deviceId: device.id,
      serviceId: mcuMgrSmpServiceUuid,
    )) {
      wearable.registerCapability<FotaManager>(
        McuMgrFotaCapability(deviceId: device.id, deviceName: device.name),
      );
      wearable.registerCapability<FotaSlotInfoCapability>(
        McuMgrFotaSlotInfoManager(deviceId: device.id),
      );
    }

    return wearable;
  }
}
