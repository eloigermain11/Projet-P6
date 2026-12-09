#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <WiFi.h>
#include <WebSocketsServer.h>

#define SERVICE_UUID        "0000ffe0-0000-1000-8000-00805f9b34fb"
#define CHARACTERISTIC_UUID "0000ffe1-0000-1000-8000-00805f9b34fb"

// Paramètres du réseau Wi-Fi privé généré par le robot
const char* AP_SSID = "Marstermind_Robot";
const char* AP_PASS = "12345678";

BLECharacteristic *pCharacteristic;
WebSocketsServer webSocket = WebSocketsServer(81);

bool clientBLEConnecte = false;
uint8_t clientsWiFiConnectes = 0;
String bufferSerie = "";

class ServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* pServer) { clientBLEConnecte = true; }
  void onDisconnect(BLEServer* pServer) {
    clientBLEConnecte = false;
    BLEDevice::startAdvertising();
  }
};

void onWebSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
  if (type == WStype_CONNECTED) {
    clientsWiFiConnectes++;
    Serial.printf("Client Wi-Fi #%u connecté\n", num);
  } else if (type == WStype_DISCONNECTED) {
    if (clientsWiFiConnectes > 0) clientsWiFiConnectes--;
    Serial.printf("Client Wi-Fi #%u déconnecté\n", num);
  }
}

void setup() {
  Serial.begin(115200);
  // UART2 : GPIO 16 (RX2) et GPIO 17 (TX2) relié à l'Arduino Mega
  Serial2.begin(9600, SERIAL_8N1, 16, 17);

  // 1. Démarrage du Bluetooth Low Energy (BLE)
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

  // 2. Démarrage du Point d'Accès Wi-Fi + WebSocket (IP fixe : 192.168.4.1)
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  webSocket.begin();
  webSocket.onEvent(onWebSocketEvent);

  Serial.print("Point d'acces Wi-Fi actif. IP: ");
  Serial.println(WiFi.softAPIP());
}

void loop() {
  webSocket.loop();

  while (Serial2.available()) {
    char c = Serial2.read();
    bufferSerie += c;
    if (c == '\n') {
      // Envoi simultané en BLE et en Wi-Fi (WebSocket)
      if (clientBLEConnecte) {
        pCharacteristic->setValue(bufferSerie.c_str());
        pCharacteristic->notify();
      }
      if (clientsWiFiConnectes > 0) {
        webSocket.broadcastTXT(bufferSerie);
      }
      Serial.print("Transmis (BLE/WiFi): " + bufferSerie);
      bufferSerie = "";
    }
  }
}