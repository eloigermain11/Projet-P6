#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

#define SERVICE_UUID        "0000ffe0-0000-1000-8000-00805f9b34fb"
#define CHARACTERISTIC_UUID "0000ffe1-0000-1000-8000-00805f9b34fb"

BLECharacteristic *pCharacteristic;
bool clientConnecte = false;
String bufferSerie = "";

class ServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* pServer) { clientConnecte = true; }
  void onDisconnect(BLEServer* pServer) {
    clientConnecte = false;
    BLEDevice::startAdvertising();
  }
};

void setup() {
  Serial.begin(115200);
  // UART2 : GPIO 16 (RX2) et GPIO 17 (TX2) relié à l'Arduino Mega
  Serial2.begin(9600, SERIAL_8N1, 16, 17);

  BLEDevice::init("ELET_BLE_MASTERMIND");
  BLEServer *pServer = BLEDevice::createServer();
  pServer->setCallbacks(new ServerCallbacks());

  BLEService *pService = pServer->createService(SERVICE_UUID);
  pCharacteristic = pService->createCharacteristic(
    CHARACTERISTIC_UUID,
    BLECharacteristic::PROPERTY_NOTIFY | BLECharacteristic::PROPERTY_READ
  );
  pCharacteristic->addDescriptor(new BLE2902());

  pService->start();
  BLEDevice::getAdvertising()->start();
}

void loop() {
  while (Serial2.available()) {
    char c = Serial2.read();
    bufferSerie += c;
    if (c == '\n') {
      if (clientConnecte) {
        pCharacteristic->setValue(bufferSerie.c_str());
        pCharacteristic->notify();
      }
      Serial.print("Transmis BLE: " + bufferSerie);
      bufferSerie = "";
    }
  }
}