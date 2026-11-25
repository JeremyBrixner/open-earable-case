#import <Foundation/Foundation.h>
#import <CoreBluetooth/CoreBluetooth.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
static BOOL OfflineTest;

static NSArray<NSString *> *NumericParts(NSString *text, NSUInteger count) {
    NSArray *parts = [text componentsSeparatedByString:@","];
    if (!text.length || parts.count != count) return nil;
    for (NSString *part in parts) {
        NSScanner *scanner = [NSScanner scannerWithString:part];
        double value;
        if (![scanner scanDouble:&value] || !scanner.isAtEnd || !isfinite(value)) return nil;
    }
    return parts;
}

static NSString *Stamp(void) {
    static NSISO8601DateFormatter *formatter;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        formatter = [NSISO8601DateFormatter new];
        formatter.formatOptions = NSISO8601DateFormatWithInternetDateTime |
                                  NSISO8601DateFormatWithFractionalSeconds;
    });
    return [formatter stringFromDate:[NSDate date]];
}

static NSString *CSV(NSString *text) {
    return [NSString stringWithFormat:@"\"%@\"", [text ?: @"" stringByReplacingOccurrencesOfString:@"\"" withString:@"\"\""]];
}

static CBUUID *UUIDFor(unsigned number) {
    return [CBUUID UUIDWithString:[NSString stringWithFormat:@"C35E%04X-5340-4B35-8A01-112233445566", number]];
}

static NSString *Volts(NSString *millivolts) {
    if (!millivolts.length) return @"--";
    NSScanner *scanner = [NSScanner scannerWithString:millivolts];
    double value;
    if (![scanner scanDouble:&value] || !scanner.isAtEnd) return millivolts;
    return [NSString stringWithFormat:@"%.3f V", value / 1000.0];
}

static NSString *Degrees(NSString *degrees) {
    if (!degrees.length) return @"--";
    NSScanner *scanner = [NSScanner scannerWithString:degrees];
    double value;
    if (![scanner scanDouble:&value] || !scanner.isAtEnd) return degrees;
    return [NSString stringWithFormat:@"%@ °C", degrees];
}

@interface CaseLogger : NSObject <CBCentralManagerDelegate, CBPeripheralDelegate>
@property(nonatomic, strong) CBCentralManager *central;
@property(nonatomic, strong) CBPeripheral *peripheral;
@property(nonatomic, strong) CBCharacteristic *control;
@property(nonatomic, strong) CBCharacteristic *history;
@property(nonatomic, strong) NSFileHandle *samples;
@property(nonatomic, strong) NSFileHandle *events;
@property(nonatomic, strong) NSMutableDictionary<NSNumber *, NSDictionary *> *values;
@property(nonatomic, assign) BOOL linked;
@property(nonatomic, assign) BOOL reconnectPending;
@property(nonatomic, strong) NSDate *lastLivePrint;
@property(nonatomic, copy) NSString *lastChargePhase;
@property(nonatomic, copy) NSString *lastLabStatus;
@property(nonatomic, copy) NSString *pendingCommand;
@property(nonatomic, assign) NSUInteger commandGeneration;
@property(nonatomic, assign) NSUInteger responsePolls;
@property(nonatomic, copy) NSString *historyAck;
@property(nonatomic, strong) NSMutableSet<NSString *> *storedHistorySequences;
@property(nonatomic, strong) NSMutableSet<NSString *> *ackedHistorySequences;
@property(nonatomic, assign) BOOL historyReplayEnabled;
@property(nonatomic, assign) NSTimeInterval started;
@property(nonatomic, copy) NSString *marker;
@property(nonatomic, assign) NSUInteger commandWriteDone;
@property(nonatomic, strong) CBCharacteristic *hallCharacteristic;
@property(nonatomic, assign) BOOL trialActive;
@property(nonatomic, assign) BOOL trialStarted;
@property(nonatomic, assign) BOOL eightHoursReported;
@property(nonatomic, assign) NSTimeInterval trialStart;
@property(nonatomic, assign) NSTimeInterval trialEnd;
@property(nonatomic, assign) NSTimeInterval validSeconds;
@property(nonatomic, assign) NSTimeInterval previousTick;
@property(nonatomic, assign) BOOL previousQualified;
@property(nonatomic, copy) NSString *lastTrialIssue;
- (instancetype)initWithSamples:(NSFileHandle *)samples events:(NSFileHandle *)events;
- (void)sendCommand:(NSString *)typed;
- (NSString *)trialIssue;
@end

@implementation CaseLogger

- (instancetype)initWithSamples:(NSFileHandle *)samples events:(NSFileHandle *)events {
    self = [super init];
    if (self) {
        _samples = samples;
        _events = events;
        _started = NSProcessInfo.processInfo.systemUptime;
        _marker = @"";
        _values = [NSMutableDictionary dictionary];
        _storedHistorySequences = [NSMutableSet set];
        _ackedHistorySequences = [NSMutableSet set];
        if (!OfflineTest) {
            _central = [[CBCentralManager alloc] initWithDelegate:self queue:dispatch_get_main_queue()];
            [NSTimer scheduledTimerWithTimeInterval:1.0 target:self selector:@selector(snapshot:)
                                           userInfo:nil repeats:YES];
            [NSTimer scheduledTimerWithTimeInterval:5.0 repeats:YES block:^(__unused NSTimer *timer) {
                if (self.linked && self.hallCharacteristic)
                    [self.peripheral readValueForCharacteristic:self.hallCharacteristic];
            }];
        }
    }
    return self;
}

- (void)append:(NSArray<NSString *> *)fields to:(NSFileHandle *)file {
    NSMutableArray<NSString *> *escaped = [NSMutableArray arrayWithCapacity:fields.count];
    for (NSString *field in fields) [escaped addObject:CSV(field)];
    NSString *line = [[escaped componentsJoinedByString:@","] stringByAppendingString:@"\n"];
    [file writeData:[line dataUsingEncoding:NSUTF8StringEncoding]];
    [file synchronizeFile];
}

- (void)event:(NSString *)kind value:(NSString *)value {
    [self append:@[Stamp(), kind, value ?: @""] to:self.events];
}

- (void)scan {
    if (self.central.state != CBManagerStatePoweredOn || self.peripheral) return;
    puts("Suche Case-Product ... Deckel oeffnen und OE-App/Web-App vom Case trennen.");
    [self event:@"SCAN" value:@""];
    [self.central scanForPeripheralsWithServices:nil options:nil];
}

- (void)scheduleReconnect {
    if (self.reconnectPending) return;
    self.reconnectPending = YES;
    self.peripheral = nil;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(2 * NSEC_PER_SEC)),
                   dispatch_get_main_queue(), ^{
        self.reconnectPending = NO;
        [self scan];
    });
}

- (void)centralManagerDidUpdateState:(CBCentralManager *)central {
    if (central.state == CBManagerStatePoweredOn) [self scan];
    else if (central.state == CBManagerStateUnauthorized)
        puts("Bluetooth-Zugriff fehlt. Bitte dem Terminal Bluetooth-Zugriff in macOS erlauben.");
    else if (central.state == CBManagerStatePoweredOff) puts("Bluetooth ist ausgeschaltet.");
}

- (void)centralManager:(CBCentralManager *)central didDiscoverPeripheral:(CBPeripheral *)peripheral
     advertisementData:(NSDictionary<NSString *,id> *)advertisementData RSSI:(NSNumber *)RSSI {
    NSString *name = advertisementData[CBAdvertisementDataLocalNameKey] ?: peripheral.name ?: @"";
    if (![name hasPrefix:@"Case-Product-"]) return;
    [central stopScan];
    self.peripheral = peripheral;
    peripheral.delegate = self;
    printf("Verbinde mit %s ...\n", name.UTF8String);
    [self event:@"FOUND" value:name];
    [central connectPeripheral:peripheral options:nil];
}

- (void)centralManager:(CBCentralManager *)central didConnectPeripheral:(CBPeripheral *)peripheral {
    self.linked = YES;
    self.historyReplayEnabled = NO;
    self.reconnectPending = NO;
    puts("Verbunden. Suche Messwerte ...");
    [self event:@"CONNECTED" value:peripheral.name];
    [peripheral discoverServices:@[[CBUUID UUIDWithString:@"C35E0000-5340-4B35-8A01-112233445566"]]];
}

- (void)centralManager:(CBCentralManager *)central didFailToConnectPeripheral:(CBPeripheral *)peripheral
                 error:(NSError *)error {
    printf("Verbindung fehlgeschlagen: %s\n", (error.localizedDescription ?: @"unbekannt").UTF8String);
    [self event:@"CONNECT_ERROR" value:error.localizedDescription];
    [self scheduleReconnect];
}

- (void)centralManager:(CBCentralManager *)central didDisconnectPeripheral:(CBPeripheral *)peripheral
                 error:(NSError *)error {
    self.linked = NO;
    self.control = nil;
    self.history = nil;
    self.hallCharacteristic = nil;
    self.historyAck = nil;
    self.historyReplayEnabled = NO;
    [self.storedHistorySequences removeAllObjects];
    [self.ackedHistorySequences removeAllObjects];
    self.pendingCommand = nil;
    self.commandGeneration++;
    self.lastLivePrint = nil;
    [self.values removeAllObjects];
    puts("Verbindung getrennt. Datenluecke wird protokolliert.");
    puts("Automatik kann auf dem Akku weiterlaufen. Logger-Ende schaltet das Case nicht aus.");
    [self event:@"DISCONNECTED" value:error.localizedDescription];
    [self scheduleReconnect];
}

- (void)peripheral:(CBPeripheral *)peripheral didDiscoverServices:(NSError *)error {
    CBService *target = nil;
    for (CBService *service in peripheral.services)
        if ([service.UUID isEqual:[CBUUID UUIDWithString:@"C35E0000-5340-4B35-8A01-112233445566"]]) target = service;
    if (error || !target) {
        puts("Case-Dienst nicht gefunden.");
        [self event:@"SERVICE_ERROR" value:error.localizedDescription ?: @"Dienst fehlt"];
        return;
    }
    NSMutableArray *uuids = [NSMutableArray array];
    for (NSNumber *number in @[@1, @2, @3, @4, @5, @6, @7, @8, @9, @10, @11, @12, @13, @16, @17])
        [uuids addObject:UUIDFor(number.unsignedIntValue)];
    [peripheral discoverCharacteristics:uuids forService:target];
}

- (void)peripheral:(CBPeripheral *)peripheral didDiscoverCharacteristicsForService:(CBService *)service
            error:(NSError *)error {
    if (error) {
        [self event:@"CHARACTERISTIC_ERROR" value:error.localizedDescription];
        return;
    }
    for (CBCharacteristic *characteristic in service.characteristics) {
        if ([characteristic.UUID isEqual:UUIDFor(10)]) {
            self.control = characteristic;
            [peripheral readValueForCharacteristic:characteristic];
        } else {
            if ([characteristic.UUID isEqual:UUIDFor(13)]) self.hallCharacteristic = characteristic;
            if ([characteristic.UUID isEqual:UUIDFor(15)]) self.history = characteristic;
            [peripheral setNotifyValue:YES forCharacteristic:characteristic];
            [peripheral readValueForCharacteristic:characteristic];
        }
    }
    puts("Messung laeuft. Live-Werte etwa alle 5 s; CSV weiterhin jede Sekunde.");
    puts("Befehle hier eintippen und jeweils auf Case: OK/ERR warten.");
    puts("Bei laufendem Versuch vor 'quit' zuerst ALL OFF eingeben.");
    puts("8h-Funktionstest OHNE Laden/Boost. Keine automatischen Steuerbefehle.");
    puts("Einzeln mit OK: DEBUG ON, ALL OFF, MODE ALWAYS, SENSORS ON, STATUS.");
    puts("USB am Case abziehen, Deckel offen lassen; dann START 8H eingeben.");
    puts("Lokal: TEST STATUS, MARK <Notiz>, END TEST, quit. Zeit allein ist kein Bestehensnachweis.");
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(2 * NSEC_PER_SEC)),
                   dispatch_get_main_queue(), ^{
        if (self.historyReplayEnabled && !self.pendingCommand && self.history)
            [self sendCommand:@"LOG NEXT"];
    });
}

- (void)pollCommandResponse:(NSUInteger)generation {
    if (generation != self.commandGeneration || !self.pendingCommand ||
        !self.linked || !self.control) return;
    if (self.responsePolls >= 6) {
        printf("Keine Abschlussantwort fuer %s erhalten. Case-Zustand pruefen; Befehl nicht blind wiederholen.\n",
               self.pendingCommand.UTF8String);
        [self event:@"COMMAND_TIMEOUT" value:self.pendingCommand];
        self.pendingCommand = nil;
        return;
    }
    self.responsePolls++;
    [self.peripheral readValueForCharacteristic:self.control];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(1.2 * NSEC_PER_SEC)),
                   dispatch_get_main_queue(), ^{ [self pollCommandResponse:generation]; });
}

- (void)peripheral:(CBPeripheral *)peripheral didUpdateValueForCharacteristic:(CBCharacteristic *)characteristic
            error:(NSError *)error {
    if (error) {
        [self event:@"READ_ERROR" value:[NSString stringWithFormat:@"%@ %@", characteristic.UUID.UUIDString, error.localizedDescription]];
        return;
    }
    NSString *value = [[NSString alloc] initWithData:characteristic.value encoding:NSUTF8StringEncoding];
    if (!value) return;
    for (NSNumber *number in @[@1, @2, @3, @4, @5, @6, @7, @8, @9, @10, @11, @12, @13, @14, @15, @16, @17]) {
        if (![characteristic.UUID isEqual:UUIDFor(number.unsignedIntValue)]) continue;
        [self event:[NSString stringWithFormat:@"CHAR_%@", number] value:value];
        if (number.intValue == 10) {
            printf("Case: %s\n", value.UTF8String);
            BOOL matches = self.commandWriteDone == self.commandGeneration && self.pendingCommand &&
                ([value hasPrefix:[@"OK:" stringByAppendingString:self.pendingCommand]] ||
                 [value hasPrefix:[@"ERR:" stringByAppendingString:self.pendingCommand]] ||
                 ([self.pendingCommand isEqualToString:@"STATUS"] && [value hasPrefix:@"OK:READ"]) ||
                 ([self.pendingCommand hasPrefix:@"HELP"] && [value hasPrefix:@"HELP"]) ||
                 [value isEqualToString:@"ERR:DEBUG REQUIRED"]);
            if (matches &&
                ([value hasPrefix:@"OK:"] || [value hasPrefix:@"ERR:"] ||
                 [value hasPrefix:@"HELP1:"] || [value hasPrefix:@"HELP2:"] ||
                 [value hasPrefix:@"HELP3:"] || [value hasPrefix:@"HELP4:"] ||
                 [value hasPrefix:@"HELP5:"])) {
                [self event:@"COMMAND_RESULT" value:value];
                self.pendingCommand = nil;
                if ([value hasPrefix:@"OK:LOG NEXT"] && self.history)
                    [self.peripheral readValueForCharacteristic:self.history];
                if ([value hasPrefix:@"OK:LOG ACK"]) {
                    NSString *sequence = [[value componentsSeparatedByString:@" "] lastObject];
                    if (sequence.length) [self.ackedHistorySequences addObject:sequence];
                    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.3 * NSEC_PER_SEC)),
                                   dispatch_get_main_queue(), ^{
                        if (self.historyReplayEnabled && !self.pendingCommand && self.linked)
                            [self sendCommand:@"LOG NEXT"];
                    });
                }
                if (self.historyReplayEnabled && self.historyAck && !self.pendingCommand) {
                    NSString *ack = self.historyAck;
                    self.historyAck = nil;
                    [self sendCommand:ack];
                }
            }
        }
        else {
            if (number.intValue == 15 && [value hasPrefix:@"R,"]) {
                NSArray<NSString *> *fields = [value componentsSeparatedByString:@","];
                if (fields.count == 11) {
                    NSString *sequence = fields[1];
                    if (![self.storedHistorySequences containsObject:sequence]) {
                        [self event:@"HISTORY_RECORD" value:value];
                        [self.storedHistorySequences addObject:sequence];
                        printf("NACHTRAG | Sequenz %s | Case-Uptime %s s | Akku %s mV | Zustand %s\n",
                               sequence.UTF8String, fields[2].UTF8String,
                               fields[3].UTF8String, fields[9].UTF8String);
                    }
                    NSString *ack = [@"LOG ACK " stringByAppendingString:sequence];
                    if (![self.ackedHistorySequences containsObject:sequence] &&
                        ![self.pendingCommand isEqualToString:ack] &&
                        ![self.historyAck isEqualToString:ack]) {
                        if (self.historyReplayEnabled) {
                            if (self.pendingCommand) self.historyAck = ack;
                            else [self sendCommand:ack];
                        }
                    }
                }
            }
            NSString *previous = self.values[number][@"text"];
            self.values[number] = @{@"text": value, @"time": [NSDate date]};
            if (number.intValue == 13 && ![value isEqualToString:previous]) {
                printf("HALL | %s\n", value.UTF8String);
                fflush(stdout);
            }
        }
        break;
    }
}

- (void)peripheral:(CBPeripheral *)peripheral didWriteValueForCharacteristic:(CBCharacteristic *)characteristic
            error:(NSError *)error {
    if (error) {
        printf("Befehl fehlgeschlagen: %s\n", error.localizedDescription.UTF8String);
        [self event:@"WRITE_ERROR" value:error.localizedDescription];
        self.pendingCommand = nil;
        self.commandGeneration++;
    } else {
        self.commandWriteDone = self.commandGeneration;
        [peripheral readValueForCharacteristic:characteristic];
        NSUInteger generation = self.commandGeneration;
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(1.2 * NSEC_PER_SEC)),
                       dispatch_get_main_queue(), ^{ [self pollCommandResponse:generation]; });
    }
}

- (void)sendCommand:(NSString *)typed {
    NSString *trimmed = [typed stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    NSString *local = trimmed.uppercaseString;
    if (!local.length) return;
    if ([local isEqualToString:@"START 8H"]) {
        if (self.trialStarted) {
            puts("Versuch bereits gestartet; fuer einen neuen Versuch neue Logger-Sitzung starten.");
            return;
        }
        NSString *issue = [self trialIssue];
        if (issue.length) {
            printf("Start NICHT gesetzt: %s\n", issue.UTF8String);
            [self event:@"TRIAL_START_REJECTED" value:issue];
            return;
        }
        self.trialActive = YES;
        self.trialStarted = YES;
        self.trialStart = NSProcessInfo.processInfo.systemUptime;
        self.previousTick = self.trialStart;
        self.previousQualified = YES;
        self.lastTrialIssue = @"";
        [self event:@"TRIAL_START" value:@"8h active sensors + BLE; no USB/boost/charging; lid open"];
        puts("8h-Zeitmessung gestartet. Datenqualitaet wird separat protokolliert.");
        return;
    }
    if ([local isEqualToString:@"TEST STATUS"] || [local isEqualToString:@"END TEST"]) {
        if ([local isEqualToString:@"END TEST"] && self.trialActive) {
            [self snapshot:nil];
            self.trialEnd = NSProcessInfo.processInfo.systemUptime;
            self.trialActive = NO;
            [self event:@"TRIAL_END" value:@"Operator ended test; recording continues; outputs unchanged"];
        }
        double elapsed = self.trialStarted ?
            ((self.trialEnd > 0 ? self.trialEnd : NSProcessInfo.processInfo.systemUptime) - self.trialStart) : 0;
        printf("TEST | verstrichen %.1f min | mit gueltigen Daten abgedeckt %.1f min | %s\n",
            elapsed / 60.0, self.validSeconds / 60.0,
            self.trialActive ? "laeuft" : "nicht aktiv");
        return;
    }
    if ([[trimmed uppercaseString] hasPrefix:@"MARK "]) {
        self.marker = [trimmed substringFromIndex:5];
        [self event:@"MARK" value:self.marker];
        printf("Zeitmarke gespeichert: %s\n", self.marker.UTF8String);
        return;
    }
    NSString *command = [[typed stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet] uppercaseString];
    if ([command isEqualToString:@"QUIT"] || [command isEqualToString:@"EXIT"]) {
        if (self.trialActive) [self sendCommand:@"END TEST"];
        puts("Logger beendet. Das Case wird dadurch NICHT abgeschaltet.");
        [self.samples closeFile];
        [self.events closeFile];
        exit(0);
    }
    if ([command isEqualToString:@"ALL OFF"]) {
        self.historyReplayEnabled = NO;
        self.historyAck = nil;
    }
    static NSSet<NSString *> *allowed;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        allowed = [NSSet setWithArray:@[@"DEBUG ON", @"DEBUG OFF", @"STATUS",
          @"CHARGE OFF", @"BOOST OFF", @"BOOST AUTO OFF", @"SENSORS ON", @"SENSORS OFF",
          @"ALL OFF", @"MODE ALWAYS", @"MODE ECO", @"AUTO CHARGE OFF"]];
    });
    BOOL validAck = [command hasPrefix:@"LOG ACK "] &&
        [[command substringFromIndex:8] length] > 0;
    if (![allowed containsObject:command] || validAck) {
        puts("Im 8h-Logger nicht freigegeben. Lade-/Boost-Start ist hier absichtlich gesperrt.");
        return;
    }
    if (!self.linked || !self.peripheral || !self.control) {
        puts("Nicht verbunden; Befehl NICHT gesendet. Bei Gefahr VBUS trennen.");
        return;
    }
    if (self.pendingCommand && ![command isEqualToString:@"ALL OFF"]) {
        printf("Noch keine Antwort auf %s. %s wurde NICHT gesendet; bitte nach OK/ERR erneut eingeben.\n",
               self.pendingCommand.UTF8String, command.UTF8String);
        return;
    }
    if (self.pendingCommand) {
        puts("ALL OFF wird sofort versucht. Bei Gefahr VBUS physisch trennen.");
    }
    self.commandGeneration++;
    self.pendingCommand = command;
    self.responsePolls = 0;
    printf("Sende: %s\n", command.UTF8String);
    [self event:@"COMMAND" value:command];
    [self.peripheral writeValue:[command dataUsingEncoding:NSUTF8StringEncoding]
       forCharacteristic:self.control type:CBCharacteristicWriteWithResponse];
}

- (NSString *)fresh:(int)number {
    NSDictionary *entry = self.values[@(number)];
    if (!self.linked || !entry) return @"";
    NSTimeInterval age = [[NSDate date] timeIntervalSinceDate:entry[@"time"]];
    /* Hall is notified only when its level changes. Its last observed state
       remains valid until disconnect; timing it out displayed a false "--".
       The optional BME680 samples every five seconds, so allow one missed
       update but still mark genuinely stale measurements as unavailable. */
    if (number == 13) return entry[@"text"];
    if (age > (number == 14 ? 12.0 : 2.5)) return @"";
    return entry[@"text"];
}

- (NSString *)part:(NSArray<NSString *> *)parts at:(NSUInteger)index {
    return index < parts.count ? parts[index] : @"";
}

- (NSString *)trialIssue {
    if (!self.linked) return @"Bluetooth getrennt";
    if (self.pendingCommand) return @"Befehlsbestaetigung steht noch aus";
    if (!NumericParts([self fresh:1], 3)) return @"Beschleunigung fehlt/veraltet/ungueltig";
    if (!NumericParts([self fresh:2], 3)) return @"Drehrate fehlt/veraltet/ungueltig";
    if (!NumericParts([self fresh:3], 2)) return @"Umgebungstemperatur/Feuchte fehlt/veraltet/ungueltig";
    if (!NumericParts([self fresh:4], 1)) return @"Luftdruck fehlt/veraltet/ungueltig";
    NSArray *battery = NumericParts([self fresh:5], 2);
    NSArray *usb = NumericParts([self fresh:6], 2);
    if (!battery || !usb) return @"Versorgungstelemetrie fehlt/veraltet/ungueltig";
    NSArray *ntc = [[self fresh:7] componentsSeparatedByString:@","];
    NSArray *die = [[self fresh:8] componentsSeparatedByString:@","];
    if (ntc.count != 4 || die.count != 3 || !NumericParts(ntc.firstObject, 1) ||
        !NumericParts(die.firstObject, 1) || ![ntc.lastObject isEqual:@"00"] ||
        ![die.lastObject isEqual:@"00"]) return @"Temperaturueberwachung fehlt/veraltet/ungueltig";
    if ([battery[0] doubleValue] < 3000 || [battery[0] doubleValue] > 4250)
        return @"Akkuspannung unplausibel/ausserhalb Testbereich";
    if ([usb[0] doubleValue] >= 1000 || [usb[1] intValue] != 0)
        return @"USB am Case erkannt";
    NSString *product = [self fresh:17];
    NSMutableDictionary *p = [NSMutableDictionary dictionary];
    for (NSString *item in [product componentsSeparatedByString:@","]) {
        NSArray *pair = [item componentsSeparatedByString:@"="];
        if (pair.count == 2) p[pair[0]] = pair[1];
    }
    if (![p[@"D"] isEqual:@"1"] || ![p[@"M"] isEqual:@"A"])
        return @"Debug und MODE ALWAYS nicht aktuell bestaetigt";
    if (![p[@"HP"] isEqual:@"OFF"] || ![p[@"USB"] isEqual:@"0"])
        return @"Kopfhoererversorgung oder USB aktiv/unbekannt";
    if (![p[@"CASE"] isEqual:@"OFF"] && ![p[@"CASE"] isEqual:@"FULL"])
        return @"Case-Ladezustand nicht OFF/FULL";
    if (![p[@"LID"] isEqual:@"OPEN"]) return @"Deckel nicht offen";
    if (![p[@"FAULT"] isEqual:@"0"] || ![p[@"LOW"] isEqual:@"0"])
        return @"Fehler-/Niedrigakkuanzeige aktiv oder unbekannt";
    NSString *lab = [self fresh:11];
    if (![lab containsString:@"S=ON"] || ![lab containsString:@"B=OFF:"] ||
        ![lab containsString:@"A=OFF"] || ![lab containsString:@"AC=OFF"] ||
        ![lab containsString:@"P=OFF"])
        return @"Sensoren nicht ON oder Automatik/Ausgaenge nicht OFF";
    return @"";
}

- (void)snapshot:(NSTimer *)timer {
    NSArray *a = [[self fresh:5] componentsSeparatedByString:@","];
    NSArray *b = [[self fresh:6] componentsSeparatedByString:@","];
    NSArray *c = [[self fresh:7] componentsSeparatedByString:@","];
    NSArray *d = [[self fresh:8] componentsSeparatedByString:@","];
    NSString *charge = [self fresh:9];
    NSString *lab = [self fresh:11];
    NSString *currentText = [self fresh:12];
    NSString *hall = [self fresh:13];
    NSString *extra = [self fresh:14];
    NSString *soc = [self fresh:16];
    NSString *product = [self fresh:17];
    NSString *accRaw = [self fresh:1], *gyrRaw = [self fresh:2];
    NSString *envRaw = [self fresh:3], *pressureRaw = [self fresh:4];
    NSArray *acc = NumericParts(accRaw, 3) ?: @[];
    NSArray *gyr = NumericParts(gyrRaw, 3) ?: @[];
    NSArray *env = NumericParts(envRaw, 2) ?: @[];
    NSArray *pressure = NumericParts(pressureRaw, 1) ?: @[];
    NSString *issue = [self trialIssue];
    double tick = NSProcessInfo.processInfo.systemUptime;
    double interval = self.previousTick > 0 ? tick - self.previousTick : 0;
    if (self.trialActive) {
        if (interval > 2.0) [self event:@"LOGGER_TIME_GAP" value:[NSString stringWithFormat:@"%.3f seconds", interval]];
        if (!issue.length && self.previousQualified && interval > 0 && interval <= 2.0)
            self.validSeconds += interval;
        if (![issue isEqual:self.lastTrialIssue]) {
            [self event:issue.length ? @"TRIAL_DATA_ISSUE" : @"TRIAL_DATA_RECOVERED" value:issue];
            printf("TEST | %s\n", issue.length ? issue.UTF8String : "Gueltige Messwerte wieder verfuegbar");
        }
        self.lastTrialIssue = issue;
        self.previousQualified = !issue.length;
        if (!self.eightHoursReported && tick - self.trialStart >= 28800.0) {
            self.eightHoursReported = YES;
            [self event:@"EIGHT_HOURS_ELAPSED" value:[NSString stringWithFormat:@"valid coverage %.1f s; review gaps and faults; NOT automatic pass", self.validSeconds]];
            puts("ACHT STUNDEN verstrichen. Noch kein automatischer Bestehensnachweis; Datenluecken/Fehler auswerten.");
        }
    }
    self.previousTick = tick;
    NSString *trialElapsed = self.trialStarted ? [NSString stringWithFormat:@"%.3f",
        (self.trialEnd > 0 ? self.trialEnd : tick) - self.trialStart] : @"";
    NSMutableDictionary *status = [NSMutableDictionary dictionary];
    for (NSString *pair in [product componentsSeparatedByString:@","]) {
        NSArray *parts = [pair componentsSeparatedByString:@"="];
        if (parts.count == 2) status[parts[0]] = parts[1];
    }
    BOOL currentValid = currentText.length &&
        [[NSCharacterSet decimalDigitCharacterSet] characterIsMember:[currentText characterAtIndex:0]] &&
        [currentText componentsSeparatedByString:@","].count == 4;
    NSArray *current = currentValid ? [currentText componentsSeparatedByString:@","] : @[];
    NSString *currentMode = [self part:current at:3];
    NSString *currentQuality = currentValid ?
        ([currentMode isEqualToString:@"04"] ? @"approx_discharge" : @"approx_charge") :
        (currentText.length ? currentText : @"");
    [self append:@[Stamp(), self.linked ? @"connected" : @"disconnected",
      [self part:a at:0], [self part:a at:1], [self part:b at:0], [self part:b at:1],
      [self part:c at:0], [self part:c at:1], [self part:c at:2], [self part:c at:3],
      [self part:d at:0], [self part:d at:1], [self part:d at:2],
      charge, lab, [self part:current at:0], [self part:current at:1],
      [self part:current at:2], [self part:current at:3],
      currentQuality,
      hall, extra, soc,
      [NSString stringWithFormat:@"%.3f", NSProcessInfo.processInfo.systemUptime - self.started],
      self.marker, product,
      status[@"SOC"] ?: @"", status[@"CASE"] ?: @"", status[@"USB"] ?: @"",
      status[@"HP"] ?: @"", status[@"LID"] ?: @"", status[@"LOW"] ?: @"",
      status[@"FAULT"] ?: @"", status[@"M"] ?: @"", status[@"D"] ?: @"",
      status[@"S"] ?: @"", status[@"V"] ?: @"",
      [self receiveAge:5], [self receiveAge:12], [self receiveAge:16],
      [self part:acc at:0], [self part:acc at:1], [self part:acc at:2],
      [self part:gyr at:0], [self part:gyr at:1], [self part:gyr at:2],
      [self part:env at:0], [self part:env at:1], [self part:pressure at:0],
      accRaw, gyrRaw, envRaw, pressureRaw,
      [self receiveAge:1], [self receiveAge:2], [self receiveAge:3], [self receiveAge:4],
      self.trialStarted ? (self.trialActive ? @"running" : @"ended") : @"not_started",
      trialElapsed, [NSString stringWithFormat:@"%.3f", self.validSeconds],
      issue.length ? issue : @"OK"] to:self.samples];
    self.marker = @"";

    if (!self.linked || !lab.length) return;
    NSString *phase = [[charge componentsSeparatedByString:@":"] firstObject];
    NSDate *now = [NSDate date];
    BOOL changed = ![phase isEqualToString:self.lastChargePhase] ||
                   ![lab isEqualToString:self.lastLabStatus];
    if (!changed && self.lastLivePrint && [now timeIntervalSinceDate:self.lastLivePrint] < 5.0) return;
    self.lastLivePrint = now;
    self.lastChargePhase = phase;
    self.lastLabStatus = lab;

    NSString *vbatText = [self part:a at:0];
    if (!vbatText.length || [vbatText hasPrefix:@"ERR:"])
        vbatText = [self part:current at:1];
    NSString *vbat = Volts(vbatText);
    NSString *vsys = Volts([self part:a at:1]);
    NSString *vbus = Volts([self part:b at:0]);
    NSString *battery = Degrees([self part:c at:0]);
    NSString *chip = Degrees([self part:d at:0]);
    printf("LIVE | Akku %s | VSYS %s | VBUS %s | Akku-NTC %s | Chip %s\n",
           vbat.UTF8String, vsys.UTF8String, vbus.UTF8String,
           battery.UTF8String, chip.UTF8String);
    printf("     | Laden %s | %s\n", charge.length ? charge.UTF8String : "--", lab.UTF8String);
    const char *currentLabel = [currentMode isEqualToString:@"04"] ?
        "Entladung gesamt" : "Ladung";
    printf("     | Akkustrom %s%s%s\n", currentValid ? [self part:current at:0].UTF8String : "--",
           currentValid ? " mA (ca., " : " (nicht verfuegbar)",
           currentValid ? [[NSString stringWithFormat:@"%s; nPM-ADC, nicht einzelner Kopfhoerer/USB)",
                             currentLabel] UTF8String] : "");
    printf("     | Hall %s | BME680 %s\n", hall.length ? hall.UTF8String : "--",
           extra.length ? extra.UTF8String : "--");
    printf("     | Case-SoC %s (geschaetzt, 25-C-Modell; nicht sicherheitsrelevant)\n",
           soc.length ? soc.UTF8String : "--");
    printf("     | Produktstatus %s\n", product.length ? product.UTF8String : "--");
    printf("     | ACC [mm/s2] %s | GYR [mrad/s] %s\n", accRaw.length ? accRaw.UTF8String : "--", gyrRaw.length ? gyrRaw.UTF8String : "--");
    printf("     | Umgebung [C,%%RH] %s | Druck [hPa] %s | TEST %s\n", envRaw.length ? envRaw.UTF8String : "--",
        pressureRaw.length ? pressureRaw.UTF8String : "--", issue.length ? issue.UTF8String : "bereit");
    if (vbatText.length && vbatText.integerValue > 0 && vbatText.integerValue < 3000)
        puts("WARNUNG: VBAT unter 3,0 V oder Messwert unplausibel. Keinen Ladetest starten, Verbindung pruefen.");
    fflush(stdout);
}

- (NSString *)receiveAge:(int)number {
    NSDictionary *entry = self.values[@(number)];
    if (!self.linked || !entry) return @"";
    return [NSString stringWithFormat:@"%.3f", [[NSDate date] timeIntervalSinceDate:entry[@"time"]]];
}
@end

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        OfflineTest = argc > 1 && strcmp(argv[1], "--self-test") == 0;
        if (argc > 1 && strcmp(argv[1], "--help") == 0) {
            puts("Case-Product 8h-Funktionslogger: case_runtime_logger [--help|--self-test]");
            puts("CSV 1 Hz, BLE + Bewegung/Umgebung + Systemdaten; keine automatischen Steuerbefehle.");
            puts("DEBUG ON, ALL OFF, MODE ALWAYS, SENSORS ON; jeweils OK abwarten. Dann START 8H.");
            puts("Deckel offen, kein USB am Case. TEST STATUS / MARK Notiz / END TEST / quit.");
            return 0;
        }
        NSDateFormatter *formatter = [NSDateFormatter new];
        formatter.dateFormat = @"yyyyMMdd_HHmmss";
        formatter.timeZone = [NSTimeZone timeZoneForSecondsFromGMT:0];
        NSString *prefix = [NSString stringWithFormat:@"case_8h_%@_%@", [formatter stringFromDate:[NSDate date]],
            [NSUUID.UUID.UUIDString substringToIndex:8]];
        NSString *base = NSFileManager.defaultManager.currentDirectoryPath;
        if (OfflineTest) {
            base = [NSTemporaryDirectory() stringByAppendingPathComponent:
                [@"case-runtime-selftest-" stringByAppendingString:NSUUID.UUID.UUIDString]];
            [NSFileManager.defaultManager createDirectoryAtPath:base withIntermediateDirectories:YES
                                                     attributes:nil error:NULL];
        }
        NSString *samplePath = [base stringByAppendingPathComponent:[prefix stringByAppendingString:@"_samples.csv"]];
        NSString *eventPath = [base stringByAppendingPathComponent:[prefix stringByAppendingString:@"_events.csv"]];
        NSFileManager *fm = NSFileManager.defaultManager;
        if (![fm createFileAtPath:samplePath contents:nil attributes:nil] ||
            ![fm createFileAtPath:eventPath contents:nil attributes:nil]) {
            fputs("CSV-Dateien konnten nicht angelegt werden.\n", stderr);
            return 1;
        }
        NSFileHandle *samples = [NSFileHandle fileHandleForWritingAtPath:samplePath];
        NSFileHandle *events = [NSFileHandle fileHandleForWritingAtPath:eventPath];
        if (!samples || !events) return 1;
        [samples writeData:[@"timestamp_utc,connection,vbat_mv,vsys_mv,vbus_mv,vbus_present,ntc_c,ntc_ohm,ntc_raw,ntc_status,die_c,die_raw,die_status,charge_status,lab_status,ibat_ma_approx,ibat_vbat_mv,ibat_raw,ibat_status,ibat_quality,hall_raw,bme680_raw,case_soc_estimate,elapsed_s,marker,product_status,soc_percent,case_charge_state,usb,headphone_supply,lid,low_battery,fault,radio_mode,debug_mode,sensor_mode,firmware_version,vbat_receive_age_s,ibat_receive_age_s,soc_receive_age_s,acc_x_mm_s2,acc_y_mm_s2,acc_z_mm_s2,gyro_x_mrad_s,gyro_y_mrad_s,gyro_z_mrad_s,ambient_temperature_c,relative_humidity_percent,pressure_hpa,acc_raw,gyro_raw,environment_raw,pressure_raw,acc_receive_age_s,gyro_receive_age_s,environment_receive_age_s,pressure_receive_age_s,trial_state,trial_elapsed_s,valid_coverage_s,test_condition\n" dataUsingEncoding:NSUTF8StringEncoding]];
        [events writeData:[@"timestamp_utc,event,value\n" dataUsingEncoding:NSUTF8StringEncoding]];
        printf("Messwerte: %s\nEreignisse: %s\n", samplePath.UTF8String, eventPath.UTF8String);
        CaseLogger *logger = [[CaseLogger alloc] initWithSamples:samples events:events];
        if (OfflineTest) {
            logger.linked = YES;
            NSDate *now = [NSDate date];
            NSDictionary *test = @{@1:@"-12,34,9800", @2:@"1,-2,3", @3:@"24.50,41.20", @4:@"1013.25",
                @5:@"4100,4090", @6:@"0,0", @7:@"25.00,10000,500,00",
                @8:@"27.00,500,00", @9:@"STOPPED:WRITE_START",
                @11:@"C=OFF,B=OFF:0,S=ON,A=OFF,AC=OFF,P=OFF", @12:@"12,4100,42,04", @13:@"RAW:1",
                @16:@"EST:90.0,MODEL=LP523450JUNEU_25C",
                @17:@"SOC=90.0,CASE=OFF,USB=0,HP=OFF,LID=OPEN,LOW=0,FAULT=0,M=A,D=1,S=0,V=0.4.4"};
            for (NSNumber *n in test) logger.values[n] = @{@"text":test[n], @"time":now};
            NSCAssert([logger trialIssue].length == 0, @"Valid fixture must be ready");
            for (NSString *bad in @[
                [test[@17] stringByReplacingOccurrencesOfString:@"HP=OFF" withString:@"HP=ON"],
                [test[@17] stringByReplacingOccurrencesOfString:@"USB=0" withString:@"USB=1"],
                [test[@17] stringByReplacingOccurrencesOfString:@"LID=OPEN" withString:@"LID=CLOSED"],
                [test[@17] stringByReplacingOccurrencesOfString:@"M=A" withString:@"M=E"],
                [test[@17] stringByReplacingOccurrencesOfString:@"D=1" withString:@"D=0"],
                [test[@17] stringByReplacingOccurrencesOfString:@"FAULT=0" withString:@"FAULT=1"]]) {
                logger.values[@17] = @{@"text":bad, @"time":now};
                NSCAssert([logger trialIssue].length > 0, @"Reject incompatible test conditions");
            }
            logger.values[@17] = @{@"text":test[@17], @"time":now};
            NSCAssert(NumericParts(@"ERR:-5", 1) == nil && NumericParts(@"nan", 1) == nil &&
                NumericParts(@"1,2", 3) == nil && NumericParts(@"-1,0,2", 3) != nil, @"Numeric parser");
            logger.values[@1] = @{@"text":@"ERR:-5", @"time":now};
            [logger sendCommand:@"START 8H"];
            NSCAssert(!logger.trialActive, @"Reject missing/invalid measurements");
            logger.values[@1] = @{@"text":test[@1], @"time":now};
            [logger sendCommand:@"START 8H"];
            NSCAssert(logger.trialActive, @"Start with valid data");
            [logger sendCommand:@"MARK TEST, \"CSV\""];
            [logger snapshot:nil];
            logger.values[@12] = @{@"text":@"NA:OFF", @"time":now};
            [logger snapshot:nil];
            logger.values[@5] = @{@"text":@"4100,4090", @"time":[NSDate dateWithTimeIntervalSinceNow:-10]};
            [logger snapshot:nil];
            logger.values[@1] = @{@"text":@"ERR:-5", @"time":now};
            [logger snapshot:nil];
            logger.linked = NO;
            [logger snapshot:nil];
            logger.linked = YES;
            for (NSNumber *n in test) logger.values[n] = @{@"text":test[n], @"time":[NSDate date]};
            logger.trialStart -= 28800.0;
            [logger event:@"OFFLINE_SYNTHETIC_TIME" value:@"8h timer simulated; no hardware runtime claim"];
            [logger snapshot:nil];
            NSCAssert(logger.eightHoursReported, @"Timer notification");
            [logger sendCommand:@"END TEST"];
            [logger snapshot:nil];
            [samples closeFile]; [events closeFile];
            printf("OFFLINE TEST: %s\n", base.UTF8String);
            return 0;
        }
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
            char *line = NULL;
            size_t size = 0;
            while (getline(&line, &size, stdin) != -1) {
                NSString *typed = [[NSString alloc] initWithUTF8String:line];
                if (typed) dispatch_async(dispatch_get_main_queue(), ^{ [logger sendCommand:typed]; });
            }
            free(line);
        });
        [[NSRunLoop mainRunLoop] run];
    }
    return 0;
}
