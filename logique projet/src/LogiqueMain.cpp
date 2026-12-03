#include <Arduino.h>
#include <LibRobus.h>
#include <LiquidCrystal.h>
#include <Adafruit_TCS34725.h>
#include <avr/wdt.h>
#include <Wire.h>

#define PCAADDR 0x70
#define NB_CAPTEURS 4

int del[4]; // Taille 4 obligatoire (indices 0 à 3)
const int PULSE_720DEG = 15900;

int DanseVictoire();
int DanseDefaite();

// Broches LCD (contraste sur pin 10 libre de conflit sur ce Mega)
const int CONTRASTE = 10;
const int RS = A6;
const int ENABLE = A7;
const int DIGITAL1 = 49;
const int DIGITAL2 = 50;
const int DIGITAL3 = 52;
const int DIGITAL4 = 51;
const int FLECHE = 0x7E;

// Broches Joystick uniformisées
const int PIN_JOY_X = A8;
const int PIN_JOY_BTN = A9;

byte crochet[] = {
  B00000, B00000, B00001, B00010,
  B10100, B01000, B00000, B00000
};

int etat_X, etat_bouton;
int position = 1;
int menu_actif = 1;
int essais = 0;
int combinaison[4];

LiquidCrystal lcd(RS, ENABLE, DIGITAL1, DIGITAL2, DIGITAL3, DIGITAL4);
enum Couleurs { BLEU, VERT, ROUGE, JAUNE, BLANC, NOIR, AUCUNE, NB_COULEURS };
const char* NOMS[NB_COULEURS] = {"BLEU", "VERT", "ROUGE", "JAUNE", "BLANC", "NOIR", "AUCUNE"};

bool present[NB_CAPTEURS];
Couleurs couleursStables[NB_CAPTEURS];

struct EtatCapteur {
  Couleurs candidate;
  uint8_t compteur;
};
EtatCapteur etats[NB_CAPTEURS];

Adafruit_TCS34725 tcs1(TCS34725_INTEGRATIONTIME_24MS, TCS34725_GAIN_4X);
Adafruit_TCS34725 tcs2(TCS34725_INTEGRATIONTIME_24MS, TCS34725_GAIN_4X);
Adafruit_TCS34725 tcs3(TCS34725_INTEGRATIONTIME_24MS, TCS34725_GAIN_4X);
Adafruit_TCS34725 tcs4(TCS34725_INTEGRATIONTIME_24MS, TCS34725_GAIN_4X);
Adafruit_TCS34725* capteurs[NB_CAPTEURS] = {&tcs1, &tcs2, &tcs3, &tcs4};

bool afficherMesures = true;

const uint16_t SEUIL_C_NOIR = 400;
const uint16_t SEUIL_C_MIN = 250;
const uint16_t SEUIL_C_BLANC = 1200;
const float SEUIL_ECART_MIN = 0.08;
const float SEUIL_ECART_BLANC = 0.12;
const float SEUIL_R_SUR_C = 0.29;
const float SEUIL_B_MOINS_G = 0.05;
const float SEUIL_G_MOINS_B = 0.05;
const float SEUIL_B_SUR_C_ROSE = 0.27;
const float SEUIL_G_SUR_R_JAUNE = 0.8;
const float SEUIL_R_MOINS_G = 0.05;
const uint8_t N_CONFIRMATION = 1;

bool veille = false;

void detecterMain() {
  int det;
  while (veille == false) {
    det = ROBUS_ReadIR(0);
    Serial.println(det);
    if (det >= 400) {
      veille = true;
    }
    delay(250);
  }
}

int DanseVictoire() {
  int32_t delta_gauche = 0;
  MOTOR_SetSpeed(RIGHT, -0.25);
  MOTOR_SetSpeed(LEFT, 0.25);
  while (delta_gauche < PULSE_720DEG) {
    delta_gauche = ENCODER_Read(LEFT);
  }
  MOTOR_SetSpeed(RIGHT, 0);
  MOTOR_SetSpeed(LEFT, 0);
  ENCODER_Reset(LEFT);
  ENCODER_Reset(RIGHT);
  return 1;
}

int DanseDefaite() {
  int32_t delta_gauche = 0;
  MOTOR_SetSpeed(RIGHT, -0.25);
  MOTOR_SetSpeed(LEFT, 0.25);
  while (delta_gauche < PULSE_720DEG / 8) {
    delta_gauche = ENCODER_Read(LEFT);
  }
  MOTOR_SetSpeed(RIGHT, 0);
  MOTOR_SetSpeed(LEFT, 0);
  delay(10);
  delta_gauche = 0;
  ENCODER_Reset(LEFT);
  ENCODER_Reset(RIGHT);
  MOTOR_SetSpeed(RIGHT, 0.25);
  MOTOR_SetSpeed(LEFT, -0.25);
  while (delta_gauche < PULSE_720DEG / 4) {
    delta_gauche = ENCODER_Read(RIGHT);
  }
  MOTOR_SetSpeed(RIGHT, 0);
  MOTOR_SetSpeed(LEFT, 0);
  ENCODER_Reset(RIGHT);
  ENCODER_Reset(LEFT);
  delta_gauche = 0;
  delay(10);
  MOTOR_SetSpeed(RIGHT, -0.25);
  MOTOR_SetSpeed(LEFT, 0.25);
  while (delta_gauche < PULSE_720DEG / 8) {
    delta_gauche = ENCODER_Read(LEFT);
  }
  MOTOR_SetSpeed(RIGHT, 0);
  MOTOR_SetSpeed(LEFT, 0);
  ENCODER_Reset(LEFT);
  ENCODER_Reset(RIGHT);
  return 1;
}

void softwareReset() {
  Serial1.println("OFF");
  delay(50);
  wdt_enable(WDTO_15MS);
  while (1) {}
}

void pcaselect(uint8_t i) {
  if (i >= NB_CAPTEURS) return;
  Wire.beginTransmission(PCAADDR);
  Wire.write((uint8_t)(1 << i));
  Wire.endTransmission();
}

bool lireBrut(uint8_t index, uint16_t& r, uint16_t& g, uint16_t& b, uint16_t& c) {
  if (index >= NB_CAPTEURS || !present[index]) return false;
  pcaselect(index);
  capteurs[index]->getRawData(&r, &g, &b, &c);
  return true;
}

Couleurs identifierCouleur(uint16_t r, uint16_t g, uint16_t b, uint16_t c, float& ecartSurC) {
  ecartSurC = 0.0f;
  if (c < SEUIL_C_MIN) return AUCUNE;
  if (c < SEUIL_C_NOIR) return NOIR;

  float rSurC = (float)r / c;
  float gSurC = (float)g / c;
  float bSurC = (float)b / c;
  float gSurR = (r > 0) ? (float)g / (float)r : 0.0f;

  uint16_t plusGrand = max(r, max(g, b));
  uint16_t plusPetit = min(r, min(g, b));
  ecartSurC = (float)(plusGrand - plusPetit) / c;

  if (c >= SEUIL_C_BLANC && ecartSurC < SEUIL_ECART_BLANC) return BLANC;
  if (ecartSurC < SEUIL_ECART_MIN) return AUCUNE;

  if (rSurC < SEUIL_R_SUR_C) {
    if (bSurC - gSurC > SEUIL_B_MOINS_G) return BLEU;
    if (gSurC - bSurC > SEUIL_G_MOINS_B) return VERT;
    return AUCUNE;
  }

  if (bSurC > SEUIL_B_SUR_C_ROSE) return AUCUNE;
  if (gSurR >= SEUIL_G_SUR_R_JAUNE && gSurC - bSurC > SEUIL_G_MOINS_B) return JAUNE;
  if (rSurC - gSurC > SEUIL_R_MOINS_G) return ROUGE;
  if (gSurC - rSurC > SEUIL_R_MOINS_G && gSurC - bSurC > SEUIL_G_MOINS_B) return VERT;

  return ROUGE;
}

bool mettreAJourEtat(uint8_t index, Couleurs lue) {
  EtatCapteur& e = etats[index];
  if (lue == e.candidate) {
    if (e.compteur < 255) e.compteur++;
  } else {
    e.candidate = lue;
    e.compteur = 1;
  }

  if (e.compteur >= N_CONFIRMATION && couleursStables[index] != e.candidate) {
    couleursStables[index] = e.candidate;
    return true;
  }
  return false;
}

void afficherLigne(uint8_t index, Couleurs lue, uint16_t r, uint16_t g, uint16_t b,
                   uint16_t c, float ecartSurC, bool changement) {
  Serial.print(F("Capteur "));
  Serial.print(index + 1);
  Serial.print(F(" | "));
  Serial.print(NOMS[lue]);
  for (uint8_t k = (uint8_t)strlen(NOMS[lue]); k < 7; k++) Serial.print(' ');

  if (afficherMesures) {
    Serial.print(F("| c=")); Serial.print(c);
    Serial.print(F(" r=")); Serial.print(r);
    Serial.print(F(" g=")); Serial.print(g);
    Serial.print(F(" b=")); Serial.print(b);
    Serial.print(F(" ecart=")); Serial.print(ecartSurC, 2);
  }
  Serial.print(F(" | confirme: "));
  Serial.print(NOMS[couleursStables[index]]);
  if (changement) Serial.print(F("  <== NOUVELLE COULEUR"));
  Serial.println();
}

bool initialiserCapteurCouleur() {
  bool tousPresents = true;
  for (uint8_t i = 0; i < NB_CAPTEURS; i++) {
    pcaselect(i);
    present[i] = capteurs[i]->begin();
    if (present[i]) {
      uint16_t r, g, b, c;
      capteurs[i]->getRawData(&r, &g, &b, &c);
    } else {
      tousPresents = false;
    }
  }
  return tousPresents;
}

void EcrireMenu() {
  lcd.home();
  lcd.print("DIFFICULTE ?");
  lcd.setCursor(0, 1);
  lcd.write(FLECHE);
  lcd.print("FACILE");
  lcd.setCursor(1, 2);
  lcd.print("MOYEN");
  lcd.setCursor(1, 3);
  lcd.print("DIFFICILE");
  lcd.home();
}

void SelectionMenu(int ligne) {
  switch (ligne) {
    case 1:
      lcd.setCursor(0, 2); lcd.print(" ");
      lcd.setCursor(0, 1); lcd.write(FLECHE);
      break;
    case 2:
      lcd.setCursor(0, 3); lcd.print(" ");
      lcd.setCursor(0, 1); lcd.print(" ");
      lcd.setCursor(0, 2); lcd.write(FLECHE);
      break;
    case 3:
      lcd.setCursor(0, 2); lcd.print(" ");
      lcd.setCursor(0, 3); lcd.write(FLECHE);
      break;
  }
}

void Confirmation(int ligne) {
  if (ligne == 1) lcd.setCursor(7, 1);
  else if (ligne == 2) lcd.setCursor(6, 2);
  else if (ligne == 3) lcd.setCursor(10, 3);
  lcd.write(byte(0));
  delay(1500);
  lcd.clear();
  menu_actif = 0;
}

void setup() {
  MCUSR = 0;
  wdt_disable();
  BoardInit();
  Serial.begin(9600);
  Serial1.begin(9600); // Ajouté pour communiquer avec le Slave DELs
  Serial2.begin(9600); // Vers ESP32 (BLE)
  delay(200);

  pinMode(PIN_JOY_X, INPUT);
  pinMode(PIN_JOY_BTN, INPUT);
  pinMode(CONTRASTE, OUTPUT);
  analogWrite(CONTRASTE, 75);

  lcd.begin(16, 4);
  lcd.clear();
  lcd.createChar(0, crochet);
  lcd.setCursor(0, 1);
  lcd.print("Passez la main");
  lcd.setCursor(0, 2);
  lcd.print("pour commencer");

  Wire.begin();
  for (uint8_t i = 0; i < NB_CAPTEURS; i++) {
    couleursStables[i] = AUCUNE;
    etats[i].candidate = AUCUNE;
    etats[i].compteur = 0;
  }
  initialiserCapteurCouleur();
  Serial1.println("OFF");
}

void GenererCombinaison(int pos) {
  int tableau[4];
  randomSeed(micros());
  if (pos == 2 || pos == 3) {
    for (int i = 0; i < 4; i++) {
      combinaison[i] = random(0, 6);
      Serial.println(combinaison[i]);
    }
  } else if (pos == 1) {
    for (int i = 0; i < 4; i++) {
      int test = 1;
      while (test == 1) {
        test = 0;
        tableau[i] = random(0, 6);
        for (int j = 0; j < i; j++) {
          if (combinaison[j] == tableau[i]) test = 1;
        }
        if (test == 0) combinaison[i] = tableau[i];
      }
    }
  }
}

void afficher_menu() {
  lcd.clear();
  EcrireMenu();
  SelectionMenu(position);

  while (menu_actif == 1) {
    etat_X = analogRead(PIN_JOY_X);
    etat_bouton = analogRead(PIN_JOY_BTN);
    if (etat_bouton < 50) {
      Confirmation(position);
    }
    if ((etat_X > 900) && menu_actif) {
      if (position == 1) position = position + 1;
      position = position - 1;
      SelectionMenu(position);
      delay(250);
    } else if ((etat_X < 200) && menu_actif) {
      if (position == 3) position = position - 1;
      position = position + 1;
      SelectionMenu(position);
      delay(250);
    }
  }
}

void afficher_essais() {
  lcd.clear();
  lcd.print("Essai(s)");
  lcd.setCursor(0, 1);
  lcd.print("restant(s)");
  lcd.setCursor(0, 2);
  lcd.print(8 - essais);
}

bool lireEtVerifierJetons() {
  for (uint8_t i = 0; i < NB_CAPTEURS; i++) {
    if (!present[i]) continue;
    uint16_t r = 0, g = 0, b = 0, c = 0;
    if (!lireBrut(i, r, g, b, c)) continue;

    float ecartSurC = 0.0f;
    Couleurs lue = identifierCouleur(r, g, b, c, ecartSurC);
    bool changement = mettreAJourEtat(i, lue);
    afficherLigne(i, lue, r, g, b, c, ecartSurC, changement);
  }

  if (couleursStables[0] == AUCUNE || couleursStables[1] == AUCUNE ||
      couleursStables[2] == AUCUNE || couleursStables[3] == AUCUNE) {
    lcd.clear();
    lcd.setCursor(3, 1);
    lcd.print("Jeton(s)");
    lcd.setCursor(3, 2);
    lcd.print("Manquant(s)");
    delay(1500);
    return false;
  }
  return true;
}

void loop() {
  detecterMain();
  if (veille == true) {
    while (menu_actif == 1) {
      afficher_menu();
    }

    String nomDiff = (position == 1) ? "Facile" : (position == 2 ? "Moyen" : "Difficile");
    Serial2.println("DIFF," + nomDiff);
    GenererCombinaison(position);

    essais = 0;
    while (essais < 8) {
      afficher_essais();

      etat_bouton = 500;
      while (etat_bouton > 50) {
        if (ROBUS_IsBumper(3)) softwareReset();
        etat_bouton = analogRead(PIN_JOY_BTN);
      }
      delay(250); // Anti-rebond

      if (!lireEtVerifierJetons()) {
        continue; // Redemande la lecture sans consommer un essai
      }

      if (position == 1 || position == 2) {
        for (int i = 0; i < 4; i++) {
          if (couleursStables[i] == combinaison[i]) {
            del[i] = 2;
          } else if (couleursStables[i] == combinaison[0] || couleursStables[i] == combinaison[1] ||
                     couleursStables[i] == combinaison[2] || couleursStables[i] == combinaison[3]) {
            del[i] = 1;
          } else {
            del[i] = 0;
          }
        }
      } else {
        int compteur = 0;
        for (int i = 0; i < 4; i++) {
          if (couleursStables[i] == combinaison[i]) compteur++;
        }
        for (int i = 0; i < 4; i++) {
          del[i] = (i < compteur) ? 2 : 0;
        }
      }

      if (couleursStables[0] == combinaison[0] && couleursStables[1] == combinaison[1] &&
          couleursStables[2] == combinaison[2] && couleursStables[3] == combinaison[3]) {
        String trameWin = "ESSAI," + String(essais + 1) + "," + String(couleursStables[0]) + "," +
                          String(couleursStables[1]) + "," + String(couleursStables[2]) + "," +
                          String(couleursStables[3]) + ",2,2,2,2," + nomDiff;
        Serial2.println(trameWin);
        Serial1.println("FlashVert");
        DanseVictoire();
        delay(1500);
        Serial1.println("OFF");
        softwareReset();
      }

      // Allume les DELs (restent allumées jusqu'au prochain essai ou à la fin de partie)
      Serial1.println("DEL," + String(del[0]) + "," + String(del[1]) + "," + String(del[2]) + "," + String(del[3]));

      String trame = "ESSAI," + String(essais + 1) + "," + String(couleursStables[0]) + "," +
                     String(couleursStables[1]) + "," + String(couleursStables[2]) + "," +
                     String(couleursStables[3]) + "," + String(del[0]) + "," + String(del[1]) + "," +
                     String(del[2]) + "," + String(del[3]) + "," + nomDiff;
      Serial2.println(trame);

      essais = essais + 1;
    }

    // Défaite après 8 essais
    Serial1.println("FlashRouge");
    DanseDefaite();
    delay(1500);
    Serial1.println("OFF");
    softwareReset();
  }
}