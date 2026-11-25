#import <Foundation/Foundation.h>
#import <CoreBluetooth/CoreBluetooth.h>
#include <stdio.h>

static CBUUID *case_uuid(unsigned number)
{
    return [CBUUID UUIDWithString:
        [NSString stringWithFormat:@"C35E%04X-5340-4B35-8A01-112233445566", number]];
}

@interface CaseProbe : NSObject <CBCentralManagerDelegate, CBPeripheralDelegate>
@property(nonatomic, strong) CBCentralManager *central;
@property(nonatomic, strong) CBPeripheral *peripheral;
@property(nonatomic, strong) CBCharacteristic *command;
@property(nonatomic, strong) CBCharacteristic *soc;
@property(nonatomic, strong) CBCharacteristic *status;
@property(nonatomic, strong) CBService *caseService;
- (void)send:(NSString *)command;
@end

@implementation CaseProbe

- (instancetype)init
{
    self = [super init];
    if (self) {
        _central = [[CBCentralManager alloc] initWithDelegate:self
                                                         queue:dispatch_get_main_queue()];
        [NSTimer scheduledTimerWithTimeInterval:5.0 repeats:YES block:^(__unused NSTimer *timer) {
            if (self.peripheral.state == CBPeripheralStateConnected) {
                if (self.soc) [self.peripheral readValueForCharacteristic:self.soc];
                if (self.status) [self.peripheral readValueForCharacteristic:self.status];
            }
        }];
    }
    return self;
}

- (void)scan
{
    if (self.central.state != CBManagerStatePoweredOn || self.peripheral) return;
    puts("Suche Case-Product-0400. Deckel oeffnen; iPhone-Verbindung trennen.");
    [self.central scanForPeripheralsWithServices:nil options:nil];
}

- (void)centralManagerDidUpdateState:(CBCentralManager *)central
{
    if (central.state == CBManagerStatePoweredOn) [self scan];
    else if (central.state == CBManagerStateUnauthorized)
        puts("Bluetooth-Zugriff fuer Terminal in macOS erlauben.");
}

- (void)centralManager:(CBCentralManager *)central
 didDiscoverPeripheral:(CBPeripheral *)peripheral
     advertisementData:(NSDictionary<NSString *, id> *)advertisementData
                  RSSI:(NSNumber *)RSSI
{
    NSString *name = advertisementData[CBAdvertisementDataLocalNameKey] ?: peripheral.name ?: @"";
    if (![name hasPrefix:@"Case-Product-0400"]) return;
    [central stopScan];
    self.peripheral = peripheral;
    peripheral.delegate = self;
    printf("Verbinde mit %s\n", name.UTF8String);
    [central connectPeripheral:peripheral options:nil];
}

- (void)centralManager:(CBCentralManager *)central
  didConnectPeripheral:(CBPeripheral *)peripheral
{
    puts("Verbunden. Lese Produktstatus und Fuel Gauge.");
    [peripheral discoverServices:@[case_uuid(0)]];
}

- (void)centralManager:(CBCentralManager *)central
didFailToConnectPeripheral:(CBPeripheral *)peripheral
                 error:(NSError *)error
{
    printf("Verbindung fehlgeschlagen: %s\n", error.localizedDescription.UTF8String);
    self.peripheral = nil;
    [self scan];
}

- (void)centralManager:(CBCentralManager *)central
didDisconnectPeripheral:(CBPeripheral *)peripheral
                 error:(NSError *)error
{
    puts("Verbindung getrennt. Im ECO-Modus bei geschlossenem Deckel normal.");
    self.peripheral = nil;
    self.command = nil;
    self.soc = nil;
    self.status = nil;
    self.caseService = nil;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC),
                   dispatch_get_main_queue(), ^{ [self scan]; });
}

- (void)peripheral:(CBPeripheral *)peripheral didDiscoverServices:(NSError *)error
{
    if (error) {
        printf("Dienstfehler: %s\n", error.localizedDescription.UTF8String);
        return;
    }
    for (CBService *service in peripheral.services)
        if ([service.UUID isEqual:case_uuid(0)]) {
            self.caseService = service;
            [peripheral discoverCharacteristics:@[case_uuid(10), case_uuid(16), case_uuid(17), case_uuid(18)]
                                        forService:service];
        }
}

- (void)peripheral:(CBPeripheral *)peripheral
didDiscoverCharacteristicsForService:(CBService *)service error:(NSError *)error
{
    if (error) {
        printf("Merkmalsfehler: %s\n", error.localizedDescription.UTF8String);
        return;
    }
    for (CBCharacteristic *characteristic in service.characteristics) {
        if ([characteristic.UUID isEqual:case_uuid(10)]) self.command = characteristic;
        else if ([characteristic.UUID isEqual:case_uuid(16)]) self.soc = characteristic;
        else if ([characteristic.UUID isEqual:case_uuid(17)]) self.status = characteristic;
        if (characteristic != self.command)
            [peripheral setNotifyValue:YES forCharacteristic:characteristic];
        [peripheral readValueForCharacteristic:characteristic];
    }
    puts("Befehle: STATUS, MODE ALWAYS/ECO, DEBUG ON/OFF, DETAILS, EVENTS STATUS/NEXT/ACK n, quit");
}

- (void)peripheral:(CBPeripheral *)peripheral
didUpdateValueForCharacteristic:(CBCharacteristic *)characteristic error:(NSError *)error
{
    if (error) {
        printf("Lesefehler: %s\n", error.localizedDescription.UTF8String);
        return;
    }
    NSString *value = [[NSString alloc] initWithData:characteristic.value
                                            encoding:NSUTF8StringEncoding] ?: @"?";
    const char *label = characteristic == self.command ? "Case" :
                        characteristic == self.soc ? "Fuel Gauge" :
                        characteristic == self.status ? "Produktstatus" :
                        [characteristic.UUID isEqual:case_uuid(5)] ? "VBAT,VSYS mV" :
                        [characteristic.UUID isEqual:case_uuid(9)] ? "Ladestatus" :
                        [characteristic.UUID isEqual:case_uuid(11)] ? "Debugstatus" :
                        [characteristic.UUID isEqual:case_uuid(12)] ? "Akkustrom" :
                        [characteristic.UUID isEqual:case_uuid(18)] ? "Ereignis" :
                        [characteristic.UUID isEqual:case_uuid(19)] ? "Diagnose" : "Detail";
    printf("%s: %s\n", label, value.UTF8String);
    fflush(stdout);
}

- (void)peripheral:(CBPeripheral *)peripheral
didWriteValueForCharacteristic:(CBCharacteristic *)characteristic error:(NSError *)error
{
    if (error) {
        printf("Befehl nicht angenommen: %s\n", error.localizedDescription.UTF8String);
        return;
    }
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC),
                   dispatch_get_main_queue(), ^{
        if (self.peripheral.state == CBPeripheralStateConnected)
            [self.peripheral readValueForCharacteristic:self.command];
    });
}

- (void)send:(NSString *)typed
{
    NSString *text = [[typed stringByTrimmingCharactersInSet:
        NSCharacterSet.whitespaceAndNewlineCharacterSet] uppercaseString];
    if ([text isEqualToString:@"QUIT"]) exit(0);
    if ([text isEqualToString:@"DETAILS"]) {
        if (!self.peripheral || !self.caseService ||
            self.peripheral.state != CBPeripheralStateConnected) {
            puts("Nicht verbunden; Details nicht abgefragt.");
            return;
        }
        puts("Lese Debugwerte; vorher muss DEBUG ON bestaetigt sein.");
        [self.peripheral discoverCharacteristics:
            @[case_uuid(5), case_uuid(9), case_uuid(11), case_uuid(12), case_uuid(19)]
                                      forService:self.caseService];
        return;
    }
    NSSet *allowed = [NSSet setWithArray:@[@"STATUS", @"MODE ALWAYS", @"MODE ECO",
                                             @"DEBUG ON", @"DEBUG OFF",
                                             @"EVENTS STATUS", @"EVENTS NEXT"]];
    NSString *ackArgument = [text hasPrefix:@"EVENTS ACK "] ?
        [text substringFromIndex:11] : @"";
    BOOL eventAck = ackArgument.length > 0 &&
        [ackArgument rangeOfCharacterFromSet:
            NSCharacterSet.decimalDigitCharacterSet.invertedSet].location == NSNotFound;
    if (![allowed containsObject:text] && !eventAck) {
        puts("Befehl fuer diesen Produkt-Pruefmonitor nicht freigegeben.");
        return;
    }
    if (!self.peripheral || !self.command ||
        self.peripheral.state != CBPeripheralStateConnected) {
        puts("Nicht verbunden; nichts gesendet.");
        return;
    }
    [self.peripheral writeValue:[text dataUsingEncoding:NSUTF8StringEncoding]
           forCharacteristic:self.command type:CBCharacteristicWriteWithResponse];
    printf("Sende: %s\n", text.UTF8String);
}
@end

int main(void)
{
    @autoreleasepool {
        CaseProbe *probe = [CaseProbe new];
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
            char line[80];
            while (fgets(line, sizeof(line), stdin)) {
                NSString *typed = [NSString stringWithUTF8String:line];
                if (typed) dispatch_async(dispatch_get_main_queue(), ^{ [probe send:typed]; });
            }
        });
        [[NSRunLoop mainRunLoop] run];
    }
    return 0;
}
