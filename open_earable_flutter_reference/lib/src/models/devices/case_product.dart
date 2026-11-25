import 'dart:async';
import 'dart:convert';

import '../capabilities/battery_level.dart';
import '../capabilities/device_hardware_version.dart';
import '../capabilities/device_identifier.dart';
import '../capabilities/sensor.dart';
import '../capabilities/sensor_manager.dart';
import 'bluetooth_wearable.dart';

/// Native adapter for Jeremy's Case Product firmware.
class CaseProduct extends BluetoothWearable
    implements
        SensorManager,
        BatteryLevelStatus,
        DeviceIdentifier,
        DeviceHardwareVersion {
  static const String serviceUuid = 'c35e0000-5340-4b35-8a01-112233445566';

  static String characteristicUuid(int number) =>
      'c35e${number.toRadixString(16).padLeft(4, '0')}-5340-4b35-8a01-112233445566';

  late final List<Sensor> _sensors = [
    _CaseProductTextSensor(
      wearable: this,
      characteristicNumber: 1,
      sensorName: 'Accelerometer',
      chartTitle: 'Acceleration',
      shortChartTitle: 'Accel.',
      axisNames: const ['X', 'Y', 'Z'],
      axisUnits: const ['m/s²', 'm/s²', 'm/s²'],
      valueScale: 0.001,
    ),
    _CaseProductTextSensor(
      wearable: this,
      characteristicNumber: 2,
      sensorName: 'Gyroscope',
      chartTitle: 'Angular velocity',
      shortChartTitle: 'Gyro',
      axisNames: const ['X', 'Y', 'Z'],
      axisUnits: const ['rad/s', 'rad/s', 'rad/s'],
      valueScale: 0.001,
    ),
    _CaseProductTextSensor(
      wearable: this,
      characteristicNumber: 3,
      sensorName: 'Temperature',
      chartTitle: 'Temperature',
      shortChartTitle: 'Temp.',
      axisNames: const ['Temperature'],
      axisUnits: const ['°C'],
      maximumValues: 1,
    ),
    _CaseProductTextSensor(
      wearable: this,
      characteristicNumber: 3,
      sensorName: 'Humidity',
      chartTitle: 'Humidity',
      shortChartTitle: 'Humidity',
      axisNames: const ['Humidity'],
      axisUnits: const ['%RH'],
      valueOffset: 1,
      maximumValues: 1,
    ),
    _CaseProductTextSensor(
      wearable: this,
      characteristicNumber: 4,
      sensorName: 'Pressure',
      chartTitle: 'Air pressure',
      shortChartTitle: 'Pressure',
      axisNames: const ['Pressure'],
      axisUnits: const ['hPa'],
    ),
    _CaseProductTextSensor(
      wearable: this,
      characteristicNumber: 5,
      sensorName: 'Battery voltage',
      chartTitle: 'Battery voltage',
      shortChartTitle: 'Battery',
      axisNames: const ['VBAT'],
      axisUnits: const ['V'],
      valueScale: 0.001,
      maximumValues: 1,
    ),
    _CaseProductTextSensor(
      wearable: this,
      characteristicNumber: 6,
      sensorName: 'USB input',
      chartTitle: 'USB input voltage',
      shortChartTitle: 'USB',
      axisNames: const ['VBUS'],
      axisUnits: const ['V'],
      valueScale: 0.001,
      maximumValues: 1,
    ),
    _CaseProductTextSensor(
      wearable: this,
      characteristicNumber: 7,
      sensorName: 'Battery thermal',
      chartTitle: 'Battery NTC',
      shortChartTitle: 'Battery temp.',
      axisNames: const ['Temperature'],
      axisUnits: const ['°C'],
      maximumValues: 1,
    ),
    _CaseProductTextSensor(
      wearable: this,
      characteristicNumber: 8,
      sensorName: 'PMIC thermal',
      chartTitle: 'nPM1300 temperature',
      shortChartTitle: 'PMIC temp.',
      axisNames: const ['Temperature'],
      axisUnits: const ['°C'],
      maximumValues: 1,
    ),
  ];

  CaseProduct({
    required super.name,
    required super.disconnectNotifier,
    required super.bleManager,
    required super.discoveredDevice,
  });

  @override
  String get deviceId => discoveredDevice.id;

  @override
  List<Sensor> get sensors => List.unmodifiable(_sensors);

  @override
  Future<void> disconnect() => bleManager.disconnect(deviceId);

  @override
  Future<String?> readDeviceIdentifier() async => 'Case Product prototype';

  @override
  Future<String?> readDeviceHardwareVersion() async => 'PCB revision 1';

  Future<String> _readText(int characteristicNumber) async {
    final data = await bleManager.read(
      deviceId: deviceId,
      serviceId: serviceUuid,
      characteristicId: characteristicUuid(characteristicNumber),
    );
    return _decodeText(data);
  }

  Stream<String> _textStream(int characteristicNumber) {
    late final StreamController<String> controller;
    StreamSubscription<List<int>>? subscription;

    controller = StreamController<String>(
      onListen: () async {
        try {
          final notifications = await bleManager.subscribe(
            deviceId: deviceId,
            serviceId: serviceUuid,
            characteristicId: characteristicUuid(characteristicNumber),
          );
          subscription = notifications.listen(
            (data) => controller.add(_decodeText(data)),
            onError: controller.addError,
          );
          controller.add(await _readText(characteristicNumber));
        } catch (error, stack) {
          controller.addError(error, stack);
        }
      },
      onCancel: () async {
        await subscription?.cancel();
      },
    );
    return controller.stream;
  }

  @override
  Future<int> readBatteryPercentage() async {
    return _batteryPercentageFromFuelGauge(await _readText(16));
  }

  @override
  Stream<int> get batteryPercentageStream =>
      _textStream(16).map(_batteryPercentageFromFuelGauge);

  /// Compact live status remains available without entering DEBUG mode.
  Future<CaseProductStatus> readCaseStatus() async =>
      CaseProductStatus.parse(await _readText(17));

  /// Read-only debug snapshot; firmware enforces DEBUG ON for these values.
  Future<Map<String, String>> readDebugTelemetry() async {
    final values = <String, String>{};
    const labels = <int, String>{
      1: 'Beschleunigung [mm/s²]',
      2: 'Gyroskop [mrad/s]',
      3: 'Temperatur [°C], Feuchte [%]',
      4: 'Druck [hPa]',
      5: 'VBAT, VSYS [mV]',
      6: 'VBUS [mV], vorhanden',
      7: 'Akku-NTC [°C], Ω, ADC, Status',
      8: 'PMIC [°C], ADC, Status',
      9: 'Ladestatus',
      11: 'Steuerzustand',
      12: 'Akkustrom [mA], VBAT [mV], ADC, Status',
      13: 'Hall',
    };
    for (final entry in labels.entries) {
      values[entry.value] = await _readText(entry.key);
    }
    return values;
  }

  Stream<CaseProductStatus> get caseStatusStream =>
      _textStream(17).map(CaseProductStatus.parse);

  /// Manual power commands are accepted by the firmware only in DEBUG mode.
  Future<void> writeDebugCommand(String command) {
    return bleManager.write(
      deviceId: deviceId,
      serviceId: serviceUuid,
      characteristicId: characteristicUuid(10),
      byteData: utf8.encode(command),
    );
  }

  /// Wait for the firmware's final answer rather than treating an accepted
  /// GATT write (QUEUED) as a successful mode change.
  Future<String> sendControlCommand(String command) async {
    await writeDebugCommand(command);
    final expected = 'OK:$command';
    final rejected = 'ERR:$command';
    for (var attempt = 0; attempt < 30; attempt++) {
      await Future<void>.delayed(const Duration(milliseconds: 200));
      final response = await _readText(10);
      if (response.startsWith(expected)) return response;
      if (response.startsWith(rejected) || response == 'ERR:DEBUG REQUIRED') {
        throw StateError(response);
      }
    }
    throw TimeoutException('Keine Bestätigung vom Case für $command');
  }

  static int _batteryPercentageFromFuelGauge(String text) {
    // The firmware reports EST:<percent>,MODEL=... when its Jauch profile has
    // a fresh current sample. Never silently substitute a voltage guess.
    final match = RegExp(r'^EST:(\d{1,3})(?:\.(\d))?(?:,|$)').firstMatch(text);
    if (match == null) {
      throw StateError('Case fuel gauge unavailable: $text');
    }
    final percent = int.parse(match.group(1)!);
    final tenth = int.tryParse(match.group(2) ?? '0') ?? 0;
    if (percent > 100 || (percent == 100 && tenth != 0)) {
      throw FormatException('Invalid fuel gauge value: $text');
    }
    return (percent + (tenth >= 5 ? 1 : 0)).clamp(0, 100).toInt();
  }
}

class CaseProductStatus {
  const CaseProductStatus({
    required this.caseChargingState,
    required this.usbConnected,
    required this.headphoneChargingOutputOn,
    required this.lidOpen,
    required this.lowBattery,
    required this.fault,
    this.alwaysConnected,
    this.debugMode,
    this.sensorMode,
    this.firmwareVersion,
  });

  final String caseChargingState;
  final bool usbConnected;

  /// Boost is on; this does not prove that an earbud is inserted.
  final bool headphoneChargingOutputOn;
  final bool? lidOpen;
  final bool lowBattery;
  final bool fault;

  /// Null on older firmware that does not report the radio mode.
  final bool? alwaysConnected;
  final bool? debugMode;
  final bool? sensorMode;
  final String? firmwareVersion;

  String get modeLabel => debugMode == true
      ? 'Debug'
      : sensorMode == true
          ? 'Sensormodus'
          : debugMode == false
              ? 'Normalbetrieb'
              : 'Modus nicht gemeldet';

  static CaseProductStatus parse(String text) {
    final fields = <String, String>{};
    for (final part in text.split(',')) {
      final separator = part.indexOf('=');
      if (separator > 0) {
        fields[part.substring(0, separator)] = part.substring(separator + 1);
      }
    }
    if (!fields.containsKey('CASE') ||
        !fields.containsKey('USB') ||
        !fields.containsKey('HP')) {
      throw FormatException('Invalid case status: $text');
    }
    return CaseProductStatus(
      caseChargingState: fields['CASE']!,
      usbConnected: fields['USB'] == '1',
      headphoneChargingOutputOn: fields['HP'] == 'ON',
      lidOpen: switch (fields['LID']) {
        'OPEN' => true,
        'CLOSED' => false,
        _ => null,
      },
      lowBattery: fields['LOW'] == '1',
      fault: fields['FAULT'] == '1',
      firmwareVersion: fields['V'],
      alwaysConnected: switch (fields['M']) {
        'A' => true,
        'E' => false,
        _ => null,
      },
      debugMode: switch (fields['D']) {
        '1' => true,
        '0' => false,
        _ => null,
      },
      sensorMode: switch (fields['S']) {
        '1' => true,
        '0' => false,
        _ => null,
      },
    );
  }
}

class _CaseProductTextSensor extends Sensor<SensorDoubleValue> {
  _CaseProductTextSensor({
    required this.wearable,
    required this.characteristicNumber,
    required super.sensorName,
    required super.chartTitle,
    required super.shortChartTitle,
    required List<String> axisNames,
    required List<String> axisUnits,
    this.valueScale = 1.0,
    this.maximumValues,
    this.valueOffset = 0,
  })  : _axisNames = axisNames,
        _axisUnits = axisUnits;

  final CaseProduct wearable;
  final int characteristicNumber;
  final List<String> _axisNames;
  final List<String> _axisUnits;
  final double valueScale;
  final int? maximumValues;
  final int valueOffset;

  @override
  List<String> get axisNames => _axisNames;

  @override
  List<String> get axisUnits => _axisUnits;

  @override
  Stream<SensorDoubleValue> get sensorStream =>
      wearable._textStream(characteristicNumber).map((text) {
        if (text == 'WAIT' ||
            text.startsWith('ERR') ||
            text.startsWith('RAW')) {
          throw FormatException('$sensorName telemetry unavailable: $text');
        }
        var parts = text.split(',').skip(valueOffset).toList();
        if (maximumValues != null && parts.length > maximumValues!) {
          parts = parts.sublist(0, maximumValues!);
        }
        if (parts.length != axisCount) {
          throw FormatException(
            '$sensorName expected $axisCount values, got ${parts.length}: $text',
          );
        }
        final values = <double>[];
        for (var index = 0; index < parts.length; index++) {
          final parsed = double.tryParse(parts[index].trim());
          if (parsed == null) {
            throw FormatException('$sensorName invalid value: $text');
          }
          values.add(parsed * valueScale);
        }
        return SensorDoubleValue(
          values: values,
          timestamp: DateTime.now().millisecondsSinceEpoch,
        );
      });
}

String _decodeText(List<int> data) {
  final zero = data.indexOf(0);
  final bytes = zero < 0 ? data : data.sublist(0, zero);
  return utf8.decode(bytes).trim();
}
