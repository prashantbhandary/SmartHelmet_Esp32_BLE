#ifndef BLE_UTILS_H
#define BLE_UTILS_H

#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

// BLE Global Variables
extern BLECharacteristic *sensorChar;
extern BLEServer *pServer;
extern BLEService *pService;
extern bool deviceConnected;
extern bool oldDeviceConnected;

// BLE Server Callbacks Class
class MyServerCallbacks: public BLEServerCallbacks {
public:
    void onConnect(BLEServer* pServer);
    void onDisconnect(BLEServer* pServer);
};

// BLE Functions
void initializeBLE();
void handleBLEConnection();
void transmitBLEData(const char* payload);

#endif