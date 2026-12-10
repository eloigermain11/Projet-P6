#include <Arduino.h>

const int PIN_DEL_ROUGES[]  = {33, 31, 29, 27};
const int PIN_DEL_VERTES[]  = {32, 30, 28, 26};
//const unsigned long DUREE_DEL_MS = 25000;
//unsigned long debutTimerDEL = 0;
//bool timerDELActif = false;
int intensite = 100;
String cmd = "";

void couleurRG(int del, int rouge, int vert) {
  analogWrite(PIN_DEL_ROUGES[del], 255 - rouge - intensite);
  analogWrite(PIN_DEL_VERTES[del], 255 - vert - intensite);
}

void callbackEteindreDEL() {
  for (int i = 0; i < 4; i++) {
    couleurRG(i, 0, 0);
  }
  //timerDELActif = false;
  Serial.println("DELs eteintes");
}

void allumerDEL(int del, int rouge, int vert) {
  //debutTimerDEL = millis();
  //timerDELActif = true;
  couleurRG(del, rouge, vert);
}

void flashVert() {
  //timerDELActif = false;
  for (int k = 0; k < 3; k++) {
    for (int i = 0; i < 4; i++) couleurRG(i, 0, 255 - intensite);
    delay(400);
    for (int i = 0; i < 4; i++) couleurRG(i, 0, 0);
    delay(400);
  }
}

void flashRouge() {
  //timerDELActif = false;
  for (int k = 0; k < 3; k++) {
    for (int i = 0; i < 4; i++) couleurRG(i, 255 - intensite, 0);
    delay(400);
    for (int i = 0; i < 4; i++) couleurRG(i, 0, 0);
    delay(400);
  }
}

void setup()
{
  Serial1.begin(9600);
  Serial.begin(9600);
  for (int i = 0; i < 4; i++)
  {
    pinMode(PIN_DEL_ROUGES[i], OUTPUT);
    pinMode(PIN_DEL_VERTES[i], OUTPUT);
    couleurRG(i, 0, 0);
  }
  Serial.println("Setup");
}

void loop()
{
  //if (timerDELActif && (millis() - debutTimerDEL >= DUREE_DEL_MS))
  //{
  //  callbackEteindreDEL();
  //}

  while (Serial1.available())
  {
    char commande = Serial1.read();
    if (commande == '\n')
    {
      cmd.trim();
      Serial.print("Recu: ");
      Serial.println(cmd);

      if (cmd.startsWith("DEL,") && cmd.length() >= 11)
      {
        int codes[4] = {
          cmd[4] - '0',
          cmd[6] - '0',
          cmd[8] - '0',
          cmd[10] - '0',
        };
        for (int i = 0; i < 4; i++)
        {
          if (codes[i] == 2) allumerDEL(i, 0, 255 - intensite);       // Vert
          else if (codes[i] == 1) allumerDEL(i, 255 - intensite, 255 - intensite); // Jaune
          else if (codes[i] == 0) allumerDEL(i, 255 - intensite, 0);   // Rouge
        }
      }
      else if (cmd == "OFF")
      {
        callbackEteindreDEL();
      }
      else if (cmd == "FlashRouge")
      {
        flashRouge();
      }
      else if (cmd == "FlashVert")
      {
        flashVert();
      }
      cmd = "";
    }
    else {
      cmd += commande;
    }
  }
}