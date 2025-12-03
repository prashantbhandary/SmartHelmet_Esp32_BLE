#include "ble_utils.h"
#include <Arduino.h>

// BLE Global Variables
BLECharacteristic *sensorChar;
BLEServer *pServer;
BLEService *pService;
bool deviceConnected = false;
bool oldDeviceConnected = false;

// BLE Server Callbacks Implementation
void MyServerCallbacks::onConnect(BLEServer* pServer) {
    deviceConnected = true;
    Serial.println("BLE Connected");
}

void MyServerCallbacks::onDisconnect(BLEServer* pServer) {
    deviceConnected = false;
}

void initializeBLE() {
    BLEDevice::init("Smart-Helmet-Device01");
    pServer = BLEDevice::createServer();
    pServer->setCallbacks(new MyServerCallbacks());
    
    pService = pServer->createService("1234");
    
    sensorChar = pService->createCharacteristic(
        "5678",
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
    );
    
    sensorChar->addDescriptor(new BLE2902());
    pService->start();
    
    // Set initial value
    sensorChar->setValue("0,0,0.0,0.0,,");
    
    // Start advertising
    BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
    pAdvertising->addServiceUUID("1234");
    pAdvertising->setScanResponse(false);
    pAdvertising->setMinPreferred(0x0);
    BLEDevice::startAdvertising();
    
    Serial.println("BLE Server started - Smart-Helmet-Device01");
    Serial.println("Advertising UUID: 1234");
    Serial.println("Characteristic UUID: 5678");
}

void handleBLEConnection() {
    if (!deviceConnected && oldDeviceConnected) {
        delay(500);
        pServer->startAdvertising();
        oldDeviceConnected = deviceConnected;
    }
    if (deviceConnected && !oldDeviceConnected) {
        oldDeviceConnected = deviceConnected;
    }
}

void transmitBLEData(const char* payload) {
    sensorChar->setValue(payload);
    if (deviceConnected) {
        sensorChar->notify();
        Serial.println(payload);
    }
}