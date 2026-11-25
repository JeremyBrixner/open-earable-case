import 'package:flutter_test/flutter_test.dart';
import 'package:open_earable_flutter/src/models/devices/case_product.dart';

void main() {
  test('parses separate radio, debug and sensor modes', () {
    final status = CaseProductStatus.parse(
      'SOC=44.7,CASE=ON,USB=1,HP=OFF,LID=OPEN,LOW=0,FAULT=0,M=E,D=0,S=1,V=0.4.4+0',
    );

    expect(status.caseChargingState, 'ON');
    expect(status.lidOpen, isTrue);
    expect(status.alwaysConnected, isFalse);
    expect(status.debugMode, isFalse);
    expect(status.sensorMode, isTrue);
    expect(status.firmwareVersion, '0.4.4+0');
    expect(status.modeLabel, 'Sensormodus');
  });

  test('old product firmware remains readable without sensor-mode fields', () {
    final status = CaseProductStatus.parse(
      'SOC=15.7,CASE=ARMED,USB=0,HP=OFF,LID=CLOSED,LOW=0,FAULT=0',
    );

    expect(status.lidOpen, isFalse);
    expect(status.alwaysConnected, isNull);
    expect(status.debugMode, isNull);
    expect(status.sensorMode, isNull);
    expect(status.firmwareVersion, isNull);
  });
}
