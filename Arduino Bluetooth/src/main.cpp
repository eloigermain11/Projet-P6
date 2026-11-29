#include <Arduino.h>

int numeroEssai = 1;

void setup() {
  Serial.begin(9600);   // Port USB vers PC
  Serial2.begin(9600);  // Broche 16 (TX2) vers ESP32
  delay(1000);

  Serial.println("DIFF,Moyen");
  Serial2.println("DIFF,Moyen");
}

void loop() {
  String trame = "ESSAI," + String(numeroEssai) + ",V,B,R,J,2,1,0,2";
  
  Serial.println(trame);
  Serial2.println(trame);

  numeroEssai++;
  if (numeroEssai > 8) {
    numeroEssai = 1;
  }

  delay(3000);
}