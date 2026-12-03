#include <Arduino.h>

const int PIN_DEL_ROUGES[] = {2, 5, 8, 11};
const int PIN_DEL_VERTES[] = {3, 6, 9, 10};
const int PIN_DEL_BLEUES[] = {4, 7, 12, 13};
const unsigned long DUREE_DEL_MS = 8000;

unsigned long momentAllumage = 0;
bool delsAllumees = false;
String cmd = "";

void couleurRGB(int del, int rouge, int vert, int bleu) {
  analogWrite(PIN_DEL_ROUGES[del], 255 - rouge);
  analogWrite(PIN_DEL_VERTES[del], 255 - vert);
  analogWrite(PIN_DEL_BLEUES[del], 255 - bleu);
}

void eteindreDEL() {
  for (int i = 0; i < 4; i++) {
    couleurRGB(i, 0, 0, 0);
  }
  delsAllumees = false;
}

void flashVert() {
  delsAllumees = false;
  for (int k = 0; k < 3; k++) {
    for (int i = 0; i < 4; i++) couleurRGB(i, 0, 255, 0);
    delay(400);
    eteindreDEL();
    delay(400);
  }
}

void flashRouge() {
  delsAllumees = false;
  for (int k = 0; k < 3; k++) {
    for (int i = 0; i < 4; i++) couleurRGB(i, 255, 0, 0);
    delay(400);
    eteindreDEL();
    delay(400);
  }
}

void setup() {
  Serial1.begin(9600);
  Serial.begin(9600);
  for (int i = 0; i < 4; i++) {
    pinMode(PIN_DEL_ROUGES[i], OUTPUT);
    pinMode(PIN_DEL_BLEUES[i], OUTPUT);
    pinMode(PIN_DEL_VERTES[i], OUTPUT);
    couleurRGB(i, 0, 0, 0);
  }
}

void loop() {
  // 1. Réception non bloquante des ordres du Master
  while (Serial1.available()) {
    char commande = Serial1.read();
    if (commande == '\n') {
      cmd.trim();
      if (cmd.startsWith("DEL,") && cmd.length() >= 11) {
        int codes[4] = {
          cmd[4] - '0',
          cmd[6] - '0',
          cmd[8] - '0',
          cmd[10] - '0'
        };
        for (int i = 0; i < 4; i++) {
          if (codes[i] == 2) couleurRGB(i, 0, 255, 0);        // Vert
          else if (codes[i] == 1) couleurRGB(i, 255, 255, 0); // Jaune
          else if (codes[i] == 0) couleurRGB(i, 255, 0, 0);   // Rouge
        }
        // Démarre (ou redémarre) le timer de 8 secondes
        momentAllumage = millis();
        delsAllumees = true;
      }
      else if (cmd == "OFF") {
        eteindreDEL();
      }
      else if (cmd == "FlashRouge") {
        flashRouge();
      }
      else if (cmd == "FlashVert") {
        flashVert();
      }
      cmd = "";
    } else {
      cmd += commande;
    }
  }

  // 2. Extinction automatique après 8 secondes
  if (delsAllumees && (millis() - momentAllumage >= DUREE_DEL_MS)) {
    eteindreDEL();
  }
}