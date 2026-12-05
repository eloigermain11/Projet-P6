#include <Arduino.h>
#include <LibRobUS.h>

const int PIN_DEL_ROUGES[]  = {2, 5, 8, 11};
const int PIN_DEL_VERTES[]  = {3, 6, 9, 10};
const int PIN_DEL_BLEUES[]  = {4, 7, 12, 13};
const uint8_t TIMER_DEL  = 0;
const unsigned long DUREE_DEL_MS = 8000;
String cmd = "";

void couleurRGB(int del,int rouge, int vert, int bleu) {
  analogWrite(PIN_DEL_ROUGES[del], rouge);
  analogWrite(PIN_DEL_VERTES[del], vert);
  analogWrite(PIN_DEL_BLEUES[del], bleu);
}

void callbackEteindreDEL() {
  for (int i = 0; i < 4; i++) {
    couleurRGB(i, 0, 0, 0);
  }
  
  SOFT_TIMER_Disable(TIMER_DEL);
}

void allumerDEL(int del, int rouge, int vert, int bleu) {
  SOFT_TIMER_SetCallback(TIMER_DEL, callbackEteindreDEL);
  SOFT_TIMER_SetDelay(TIMER_DEL, DUREE_DEL_MS);
  SOFT_TIMER_SetRepetition(TIMER_DEL, 1);

  couleurRGB(del, rouge, vert, bleu);

  SOFT_TIMER_Enable(TIMER_DEL);
}

void flashVert() {
  for (int i = 0; i < 4; i++) {
    couleurRGB(i, 0, 255, 0);
  }
  delay(500);
   
  for (int i = 0; i < 4; i++) {
  couleurRGB(i, 0, 0, 0);
  }
    delay(500);
  
}

void flashRouge() {
  for (int i = 0; i < 4; i++) {
    couleurRGB(i, 255, 0, 0);
  }
  delay(500);
  
  for (int i = 0; i < 4; i++) {
    couleurRGB(i, 0, 0, 0);
  }
  delay(500);
  
}
void setup()
{
  Serial1.begin(9600);
  Serial.begin(9600);
  for (int i = 0; i < 4; i++)
  {
    pinMode(PIN_DEL_ROUGES[i], OUTPUT);
    pinMode(PIN_DEL_BLEUES[i], OUTPUT);
    pinMode(PIN_DEL_VERTES[i], OUTPUT);
    couleurRGB(i, 0, 0, 0);
  }
  Serial.println("Setup");
}

void loop()
{
  Serial.println("Loop");
  while(Serial1.available())
  {
    char commande = Serial1.read();
    Serial.println(commande);
    if(commande == '\n')
    {
      cmd.trim();
      if(cmd.startsWith("DEL,"))
      {
        int codes[4] = {
          cmd[4] - '0',
          cmd[6] - '0',
          cmd[8] - '0',
          cmd[10] - '0',
        };
        for (int i =0; i < 4; i++)
        {
          if (codes[i] == 2) couleurRGB(i, 0, 255, 0);
          else if (codes[i] == 1) couleurRGB(i, 255, 255, 0);
          else if (codes[i] == 0) couleurRGB(i, 255, 0, 0);
          Serial.println(codes[i]);  
        }
      }
      else if (cmd == "OFF")
      {
        callbackEteindreDEL();
        Serial.println("OFF");
      }
      else if (cmd == "FlashRouge")
      {
        flashRouge();
        Serial.println("FlashRouge");
      }
      else if (cmd == "FlashVert")
      {
        flashVert();
        Serial.println("FlashVert");
      }
      cmd = "";
      
    }
    else{
      cmd += commande;
      Serial.println(cmd);
    }
  }
}