#include <Arduino.h>
#include <LibRobus.h>
#include <LiquidCrystal.h>
#include <Adafruit_TCS34725.h>
#include <avr/wdt.h> 
#include <Wire.h>
#define PCAADDR 0x70
#define NB_CAPTEURS 4

int del[4];
const int PULSE_720DEG = 15900;
// put function declarations here:

int DanseVictoire();
int DanseDefaite();

const int CONTRASTE = 11;
const int RS = A6;
const int ENABLE = A7;
const int DIGITAL1 = 47;
const int DIGITAL2 = 46;
const int DIGITAL3 = 48;
const int DIGITAL4 = 49;
const int FLECHE = 0x7E;

byte crochet[] = {
  B00000,
  B00000,
  B00001,
  B00010,
  B10100,
  B01000,
  B00000,
  B00000
};

int etat_X,etat_bouton;
int position = 1;
int menu_actif = 1;
int essais = 0;
int combinaison[4];

LiquidCrystal lcd(RS,ENABLE,DIGITAL1,DIGITAL2,DIGITAL3,DIGITAL4);
enum Couleurs { BLEU, VERT, ROUGE, JAUNE, BLANC, NOIR, AUCUNE, NB_COULEURS };

const char* NOMS[NB_COULEURS] = {"BLEU", "VERT", "ROUGE", "JAUNE", "BLANC", "NOIR","AUCUNE"};

bool present[NB_CAPTEURS];

// Couleur stable de chaque capteur, dans l'ordre des capteurs :
// couleursStables[0] = capteur 1, ..., couleursStables[3] = capteur 4.
Couleurs couleursStables[NB_CAPTEURS];

struct EtatCapteur {
  Couleurs candidate; // couleur en cours de confirmation
  uint8_t compteur;   // nombre de mesures consecutives de "candidate"
};

EtatCapteur etats[NB_CAPTEURS];

Adafruit_TCS34725 tcs1(TCS34725_INTEGRATIONTIME_24MS, TCS34725_GAIN_4X);
Adafruit_TCS34725 tcs2(TCS34725_INTEGRATIONTIME_24MS, TCS34725_GAIN_4X);
Adafruit_TCS34725 tcs3(TCS34725_INTEGRATIONTIME_24MS, TCS34725_GAIN_4X);
Adafruit_TCS34725 tcs4(TCS34725_INTEGRATIONTIME_24MS, TCS34725_GAIN_4X);
Adafruit_TCS34725* capteurs[NB_CAPTEURS] = {&tcs1, &tcs2, &tcs3, &tcs4};

bool afficherMesures = true;
uint32_t numeroCycle = 0;
uint32_t dernierCycle = 0;


// Canal clair en dessous duquel on considere que l'objet est noir.
const uint16_t SEUIL_C_NOIR = 330;

// Canal clair en dessous duquel la mesure n'est pas exploitable.
const uint16_t SEUIL_C_MIN = 200;

// Canal clair au-dessus duquel un signal peu contraste est considere blanc.
const uint16_t SEUIL_C_BLANC = 1200;

// Ecart (max - min) / c en dessous duquel il n'y a pas de couleur franche.
const float SEUIL_ECART_MIN = 0.08;

// Ecart (max - min) / c en dessous duquel un signal fort est considere blanc.
const float SEUIL_ECART_BLANC = 0.12;

// Ratios du modele d'origine.
const float SEUIL_R_SUR_C = 0.29;       // rouge faible sous ce ratio
const float SEUIL_B_MOINS_G = 0.05;     // bleu : b/c - g/c
const float SEUIL_G_MOINS_B = 0.05;     // vert / jaune : g/c - b/c
const float SEUIL_B_SUR_C_ROSE = 0.27;  // rose / magenta : b/c au-dessus
const float SEUIL_G_SUR_R_JAUNE = 0.8;  // jaune : g/r au-dessus

// Rouge : r/c - g/c au-dessus de ce seuil.
const float SEUIL_R_MOINS_G = 0.05;

// Nombre de mesures identiques consecutives pour confirmer une couleur.
const uint8_t N_CONFIRMATION = 1;

// Periode entre deux cycles de mesure (ms).
const uint32_t INTERVALLE_MS = 1000;
bool veille = false;
bool victoire = false;




void detecterMain(){
  int det;
  while (veille == false)
  {
    det = ROBUS_ReadIR(2);
    Serial.println(det);
    if (det > 320)
    {
      veille = true;
      Serial.println("test");
    }
    delay(500);
  }
}

int DanseVictoire() {
  Serial.println("victoire");
  int32_t delta_gauche = 0;
  MOTOR_SetSpeed(RIGHT,-0.25);
  MOTOR_SetSpeed(LEFT,0.25);
  while (delta_gauche < PULSE_720DEG){
    delta_gauche = ENCODER_Read(LEFT);
  }
  MOTOR_SetSpeed(RIGHT,0);
  MOTOR_SetSpeed(LEFT,0);
  ENCODER_Reset(LEFT);
  ENCODER_Reset(RIGHT);
  return 1;
}
int DanseDefaite() {
  Serial.println("defaite");
  int32_t delta_gauche = 0;
  MOTOR_SetSpeed(RIGHT,-0.25);
  MOTOR_SetSpeed(LEFT,0.25);
  while (delta_gauche < PULSE_720DEG/8){
    delta_gauche = ENCODER_Read(LEFT);
  }
  MOTOR_SetSpeed(RIGHT,0);
  MOTOR_SetSpeed(LEFT,0);
  delay(10);
  delta_gauche = 0;
  ENCODER_Reset(LEFT);
  ENCODER_Reset(RIGHT);
  MOTOR_SetSpeed(RIGHT,0.25);
  MOTOR_SetSpeed(LEFT,-0.25);
  while (delta_gauche < PULSE_720DEG/4){
    delta_gauche = ENCODER_Read(RIGHT);
  }
  MOTOR_SetSpeed(RIGHT,0);
  MOTOR_SetSpeed(LEFT,0);
  ENCODER_Reset(RIGHT);
  ENCODER_Reset(LEFT);
  delta_gauche = 0;
  delay(10);
  MOTOR_SetSpeed(RIGHT,-0.25);
  MOTOR_SetSpeed(LEFT,0.25);
  while (delta_gauche < PULSE_720DEG/8){
    delta_gauche = ENCODER_Read(LEFT);
  }
  MOTOR_SetSpeed(RIGHT,0);
  MOTOR_SetSpeed(LEFT,0);
  ENCODER_Reset(LEFT);
  ENCODER_Reset(RIGHT);
  return 1;
}

// ============================== Réinitialisation ============================

void softwareReset() {
  wdt_enable(WDTO_15MS); // Enable watchdog with short timeout
  while (1) {}           // Infinite loop triggers the watchdog reset
}  

// ============================== Multiplexeur ==============================

void pcaselect(uint8_t i) {
  if (i >= NB_CAPTEURS) return;

  Wire.beginTransmission(PCAADDR);
  Wire.write((uint8_t)(1 << i));
  Wire.endTransmission();
}

// Selectionne le canal du capteur puis lit les canaux R, G, B et clair.
bool lireBrut(uint8_t index, uint16_t& r, uint16_t& g, uint16_t& b, uint16_t& c) {
  if (index >= NB_CAPTEURS || !present[index]) return false;

  pcaselect(index);
  capteurs[index]->getRawData(&r, &g, &b, &c);
  return true;
}
// ============================== Classification ============================

// ecartSurC recoit (max - min) / c pour l'affichage / le reglage.
Couleurs identifierCouleur(uint16_t r, uint16_t g, uint16_t b, uint16_t c,
                           float& ecartSurC) {
  ecartSurC = 0.0f;

  // Signal trop faible : mesure non exploitable.
  if (c < SEUIL_C_MIN) return AUCUNE;

  // Trop sombre : objet noir.
  if (c < SEUIL_C_NOIR) return NOIR;

  float rSurC = (float)r / c;
  float gSurC = (float)g / c;
  float bSurC = (float)b / c;
  float gSurR = (float)g / (float)r;

  uint16_t plusGrand = max(r, max(g, b));
  uint16_t plusPetit = min(r, min(g, b));
  ecartSurC = (float)(plusGrand - plusPetit) / c;

  // Signal fort et canaux proches : blanc.
  if (c >= SEUIL_C_BLANC && ecartSurC < SEUIL_ECART_BLANC) {
    return BLANC;
  }

  // Canaux trop proches : pas de couleur franche.
  if (ecartSurC < SEUIL_ECART_MIN) {
    return AUCUNE;
  }

  // Couleurs froides : rouge faible.
  if (rSurC < SEUIL_R_SUR_C) {
    if (bSurC - gSurC > SEUIL_B_MOINS_G) {
      return BLEU;
    }
    if (gSurC - bSurC > SEUIL_G_MOINS_B) {
      return VERT;
    }
    return AUCUNE;
  }

  // Couleurs chaudes : rose / magenta non gere.
  if (bSurC > SEUIL_B_SUR_C_ROSE) {
    return AUCUNE;
  }

  // Jaune : rouge et vert proches, bleu plus faible.
  if (gSurR >= SEUIL_G_SUR_R_JAUNE && gSurC - bSurC > SEUIL_G_MOINS_B) {
    return JAUNE;
  }

  // Rouge nettement dominant.
  if (rSurC - gSurC > SEUIL_R_MOINS_G) {
    return ROUGE;
  }

  // Vert clair : le rouge est un peu eleve mais le vert domine.
  if (gSurC - rSurC > SEUIL_R_MOINS_G && gSurC - bSurC > SEUIL_G_MOINS_B) {
    return VERT;
  }

  // Orange / rouge peu sature : assimile au rouge.
  return ROUGE;
}

// ============================== Etat / affichage ==========================

// Met a jour la confirmation par N mesures consecutives.
// Retourne true si la couleur confirmee vient de changer.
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

  // Alignement des noms sur 7 caracteres.
  for (uint8_t k = (uint8_t)strlen(NOMS[lue]); k < 7; k++) Serial.print(' ');

  if (afficherMesures) {
    Serial.print(F("| c="));
    Serial.print(c);
    Serial.print(F(" r="));
    Serial.print(r);
    Serial.print(F(" g="));
    Serial.print(g);
    Serial.print(F(" b="));
    Serial.print(b);

    Serial.print(F(" | r/c="));
    Serial.print((float)r / c, 2);
    Serial.print(F(" g/c="));
    Serial.print((float)g / c, 2);
    Serial.print(F(" b/c="));
    Serial.print((float)b / c, 2);
    Serial.print(F(" ecart="));
    Serial.print(ecartSurC, 2);
  }

  Serial.print(F(" | confirme: "));
  Serial.print(NOMS[couleursStables[index]]);

  if (changement) Serial.print(F("  <== NOUVELLE COULEUR"));
  Serial.println();
}

void afficherCouleursStables() {
  Serial.print(F("Tableau stable : "));
  for (uint8_t i = 0; i < NB_CAPTEURS; i++) {
    if (i > 0) Serial.print(F(", "));
    Serial.print('C');
    Serial.print(i + 1);
    Serial.print('=');
    Serial.print(NOMS[couleursStables[i]]);
  }
  Serial.println();
}

// ============================== Initialisation ============================

bool initialiserCapteurCouleur() {
  bool tousPresents = true;

  for (uint8_t i = 0; i < NB_CAPTEURS; i++) {
    pcaselect(i);
    present[i] = capteurs[i]->begin();

    Serial.print(F("Capteur "));
    Serial.print(i + 1);

    if (present[i]) {
      Serial.println(F(" : OK"));

      // Premiere lecture apres activation (stabilisation).
      uint16_t r, g, b, c;
      capteurs[i]->getRawData(&r, &g, &b, &c);
    } else {
      Serial.println(F(" : ABSENT (verifier le cablage et le canal du PCA9546)"));
      tousPresents = false;
    }
  }

  return tousPresents;
}

void EcrireMenu(){
  Serial.println("ecrire menu");
  lcd.home();
  lcd.print("DIFFICULTE ?");
  lcd.setCursor(0,1);
  lcd.write(FLECHE);
  lcd.print("FACILE");
  lcd.setCursor(1,2);
  lcd.print("MOYEN");
  lcd.setCursor(1,3);
  lcd.print("DIFFICILE");
  lcd.home();
}

void SelectionMenu(int ligne) {
  Serial.println("selection menu");
  switch(ligne){
    case 1:
    lcd.setCursor(0,ligne+1);
    lcd.print(" ");
    lcd.setCursor(0,ligne);
    lcd.write(FLECHE);
    break;
    case 2:
    lcd.setCursor(0,ligne+1);
    lcd.print(" ");
    lcd.setCursor(0,ligne-1);
    lcd.print(" ");
    lcd.setCursor(0,ligne);
    lcd.write(FLECHE);
    break;
    case 3:
    lcd.setCursor(0,ligne-1);
    lcd.print(" ");
    lcd.setCursor(0,ligne);
    lcd.write(FLECHE);
    break;
  }
}

void Confirmation(int ligne) {
  Serial.println("confirmation");
  switch(ligne){
    case 1:
    lcd.setCursor(7,1);
    lcd.write(byte(0));
    delay(1500);
    lcd.clear();
    menu_actif = 0;
    break;
    case 2:
    lcd.setCursor(6,2);
    lcd.write(byte(0));
    delay(1500);
    lcd.clear();
    menu_actif = 0;
    break;
    case 3:
    lcd.setCursor(10,3);
    lcd.write(byte(0));
    delay(1500);
    lcd.clear();
    menu_actif = 0;
    break;
  }
}


void GenererCombinaison(int position)
// le mieux est d'appeler la fonction juste une fois par partie vu que toutes les diffcultés sont dans la focntion
{
    int tableau [4];
    randomSeed(micros());
    // pour difficulté moyenne et difficile
    if(position == 2 || position == 3)
    {
    for (int i = 0; i < 4; i++)
    {
        combinaison[i] = random(0 , 6);
        Serial.println (combinaison[i]);
    }
    }
    //pour difficulté facile
   else if(position == 1)
    {
        for (int i = 0; i < 4; i++)
	{
		int test = 1;
		while(test == 1)
		{
			test = 0;
			tableau[i] = random(0, 6);
		for (int j = 0; j < i; j++)
		{
			if (combinaison[j] == tableau[i])
			{
				test = 1;
			}
			
		}
		if (test == 0)
		{
			combinaison[i] = tableau[i];
      Serial.println(combinaison[i]);
		}		
		}
	}
}
}


void afficher_essais(){
lcd.clear();
delay(1000);
lcd.print("Essai(s)");
lcd.setCursor(0,1);
lcd.print("restant(s)");
lcd.setCursor(0,2);
lcd.print(8 - essais);
}

void setup() {
  MCUSR = 0;
  wdt_disable();
  BoardInit();
  delay(200);
  Serial.begin(9600);
  Serial1.begin(9600);
  Serial2.begin(9600);
  delay(1000);
  pinMode(A8,INPUT); // X
  pinMode(A9,INPUT_PULLUP); // Bouton
  pinMode(CONTRASTE,OUTPUT);
  analogWrite(CONTRASTE,75);
  delay(200); 
  lcd.begin(16,4);
  lcd.clear();
  Serial.println("DEBUT");
  lcd.createChar(0, crochet);
  Wire.begin();

  Serial.println();
  Serial.println(F("=== CapteurCouleur - 4 x TCS34725 via PCA9546 ==="));

  for (uint8_t i = 0; i < NB_CAPTEURS; i++) {
    couleursStables[i] = AUCUNE;
    etats[i].candidate = AUCUNE;
    etats[i].compteur = 0;
  }
  

  initialiserCapteurCouleur();

  Serial.println(F("Couleurs : AUCUNE, BLEU, VERT, ROUGE, JAUNE, BLANC, NOIR"));
  Serial.println();

  dernierCycle = millis();

}

void afficher_menu(){
  
  Serial.println("DEbuT");
  EcrireMenu();
  delay(250);
  // Choix de la difficulté
  while (menu_actif == 1){
  etat_X = analogRead(A8);
  etat_bouton = analogRead(A9);
  if (etat_bouton < 50){ // Le bouton est appuyé
    Confirmation(position);
  }
  if ((etat_X > 900)&&(menu_actif)){ // On monte dans le menu
    if (position == 1){
      position = position + 1;
    }
    position = position - 1;
    SelectionMenu(position);
    delay(250);
  }
  else if ((etat_X < 200)&&(menu_actif)){ // On descend
    if (position == 3){
      position = position - 1;
    }
    position = position + 1;
    SelectionMenu(position);
    delay(250);
  }
}
}

void loop()
{
lcd.setCursor(3,1);
lcd.print("RECHERCHE");
lcd.setCursor(0,2);
lcd.print("D'ASTRONAUTES...");
detecterMain();
lcd.clear();
delay(250);
afficher_menu();

 
if(position == 1)
{
  Serial.println("facile");
  Serial2.println("DIFF,Facile");
  GenererCombinaison(1);
  Serial2.println("WIN," + String(combinaison[0]) +","+ String(combinaison[1]) +","+ String(combinaison[2]) +","+ String(combinaison[3]));
  
  while(essais < 8)
  {
    int lecture = 0;
    
  while(lecture == 0)
  {
    afficher_essais();
    int test = 1;
    
   etat_bouton = 500;
   while(test == 1)
   {
    if(ROBUS_IsBumper(3)){
      softwareReset();
    }
    etat_bouton = analogRead(A9);
    if(etat_bouton < 50)
    {
      test = 0;
    }
   }
   for (uint8_t i = 0; i < NB_CAPTEURS; i++) {
    if (!present[i]) continue;

    uint16_t r = 0, g = 0, b = 0, c = 0;
    if (!lireBrut(i, r, g, b, c)) continue;

    float ecartSurC = 0.0f;
    Couleurs lue = identifierCouleur(r, g, b, c, ecartSurC);
    bool changement = mettreAJourEtat(i, lue);

    afficherLigne(i, lue, r, g, b, c, ecartSurC, changement);
  }
  // mettre même chose que difficulté moyenne
  if(couleursStables[0] == 6 || couleursStables[1] == 6 || couleursStables[2]== 6 || couleursStables[3] == 6)
  {
    lcd.clear();
    delay(500);
    lcd.setCursor(4, 1);
    lcd.print("JETON(S)");
    lcd.setCursor(3,2);
    lcd.print("MANQUANT(S)");
    delay(1500);
    lecture = lecture -1 ;
    
  }

 if(couleursStables[0] == combinaison[0])
  {
    del[0] = 2;
  }

  else if(couleursStables[0] == combinaison[1] ||couleursStables[0] == combinaison[2] || couleursStables[0] == combinaison[3])
  {
    del[0]= 1;
  }
  
  else 
  {
    del[0] = 0;
  }

 if(couleursStables[1] == combinaison[1])
  {
    del[1] = 2;
  }

  else if(couleursStables[1] == combinaison[0] ||couleursStables[1] == combinaison[2] || couleursStables[1] == combinaison[3])
  {
    del[1] = 1;
  }
  else 
  {
    del[1] = 0;
  }

 if(couleursStables[2] == combinaison[2])
  {
    del[2] = 2;
  }

  else if(couleursStables[2] == combinaison[1] ||couleursStables[2] == combinaison[0] || couleursStables[2] == combinaison[3])
  {
    del[2] = 1;
  }
  else 
  {
    del[2] = 0;
  }

  if(couleursStables[3] == combinaison[3])
  {
    del[3] = 2;
  }

  else if(couleursStables[3] == combinaison[1] ||couleursStables[3] == combinaison[2] || couleursStables[3] == combinaison[0])
  {
    del[3] = 1;
  }
  else 
  {
    del[3] = 0;
  }

  if (couleursStables[0] == combinaison[0] && couleursStables[1] == combinaison[1] && couleursStables[2] == combinaison[2] 
    && couleursStables[3] == combinaison[3])
  {
    Serial2.println("DIFF, Facile");
    Serial1.println("DEL," + String(del[0]) +","+ String(del[1]) +","+ String(del[2]) +","+ String(del[3]));
    String trame = "ESSAI," + String(essais) + "," + String (couleursStables[0]) +","+ String (couleursStables[1])
     +","+ String (couleursStables[2]) +","+ String (couleursStables[3]) +","+ String (del[0]) +","+ String (del[1]) +","+
    String (del[2]) +","+ String (del[3]);
    delay(1000);
    Serial2.println (trame);
    Serial1.println("FlashVert");
    delay(1000);
    DanseVictoire();
    delay(1500);
    Serial1.println("OFF");
    softwareReset();
  }
  lecture = lecture + 1;
  }
  Serial2.println("DIFF, Facile");
  Serial1.println("DEL," + String(del[0]) +","+ String(del[1]) +","+ String(del[2]) +","+ String(del[3]));
 String trame = "ESSAI," + String(essais) + "," + String (couleursStables[0]) +","+ String (couleursStables[1])
 +","+ String (couleursStables[2]) +","+ String (couleursStables[3]) +","+ String (del[0]) +","+ String (del[1]) +","+
 String (del[2]) +","+ String (del[3]);
  Serial2.println (trame);
  essais = essais + 1;

}
  //si nb essais max atteint
  Serial2.println("WIN," + String(combinaison[0]) +","+ String(combinaison[1]) +","+ String(combinaison[2]) +","+ String(combinaison[3]));
    Serial1.println("FlashRouge");
    //afficher_lose();
    //faire jouer chanson defaite
  delay(2000);
  DanseDefaite();
  delay(1500);
  Serial1.println("OFF");
  softwareReset();
}

if(position == 2)
{
  Serial.println("moyen");
  Serial2.println("DIFF,Moyen");
  GenererCombinaison(2);
  Serial2.println("WIN," + String(combinaison[0]) +","+ String(combinaison[1]) +","+ String(combinaison[2]) +","+ String(combinaison[3]));
 
while (essais < 8)
{
  int lecture = 0;
  
  while(lecture == 0)
  {
    afficher_essais(); 
    int test = 1;
  etat_bouton = 500;
   while(test == 1)
   {
    if(ROBUS_IsBumper(3)){
      softwareReset();
    }
    etat_bouton = analogRead(A9);

    if(etat_bouton < 50)
    {
      test = 0;
      Serial.println(etat_bouton);
    }
   }
   for (uint8_t i = 0; i < NB_CAPTEURS; i++) {
    if (!present[i]) continue;

    uint16_t r = 0, g = 0, b = 0, c = 0;
    if (!lireBrut(i, r, g, b, c)) continue;

    float ecartSurC = 0.0f;
    Couleurs lue = identifierCouleur(r, g, b, c, ecartSurC);
    bool changement = mettreAJourEtat(i, lue);

    afficherLigne(i, lue, r, g, b, c, ecartSurC, changement);
  }
  if(couleursStables[0] == 6 || couleursStables[1] == 6 || couleursStables[2]== 6 || couleursStables[3] == 6)
  {
   lcd.clear();
    delay(500);
    lcd.setCursor(4, 1);
    lcd.print("JETON(S)");
    lcd.setCursor(3,2);
    lcd.print("MANQUANT(S)");
    delay(1500);
    lecture = lecture -1 ;
  }

  int compteur = 0;
  int compteur_jaune = 0;
 if(couleursStables[0] == combinaison[0])
  {
    compteur = compteur + 1;
  }
  else if(couleursStables[0] == combinaison[1] ||couleursStables[0] == combinaison[2] || couleursStables[0] == combinaison[3])
  {
    compteur_jaune += 1 ;
  }
  if(couleursStables[1] == combinaison[1])
  {
    compteur = compteur + 1;
  } 
  else if(couleursStables[1] == combinaison[0] ||couleursStables[1] == combinaison[2] || couleursStables[1] == combinaison[3])
  {
    compteur_jaune += 1;
  }
  
  if(couleursStables[2] == combinaison[2])
  {
    compteur = compteur + 1;
  }
  else if(couleursStables[2] == combinaison[1] ||couleursStables[2] == combinaison[3] || couleursStables[2] == combinaison[0])
  {
    compteur_jaune += 1;
  }
  if(couleursStables[3] == combinaison[3])
  {
    compteur = compteur + 1;
  }
 else if(couleursStables[3] == combinaison[1] ||couleursStables[3] == combinaison[2] || couleursStables[3] == combinaison[0])
  {
    compteur_jaune += 1;
  }

  for(int i = 0; i < compteur; i++)
  {
    del[i] = 2;
  }
  for(int k = compteur; k < (compteur + compteur_jaune); k++)
  {
    del[k] = 1;
  }
  for(int j = 3; j >= (compteur + compteur_jaune); j--)
  {
    del[j] = 0;
  }

  /*else if(couleursStables[0] == combinaison[0])
  {
    del[0] = 2;
  }
  

  else if(couleursStables[0] == combinaison[1] ||couleursStables[0] == combinaison[2] || couleursStables[0] == combinaison[3])
  {
    del[0]= 1;
  }
  else 
  {
    del[0] = 0;
  }

  if(couleursStables[1] == combinaison[1])
  {
    del[1] = 2;
  }

  else if(couleursStables[1] == combinaison[0] ||couleursStables[1] == combinaison[2] || couleursStables[1] == combinaison[3])
  {
    del[1] = 1;
  }
  else 
  {
    del[1] = 0;
  }

  if(couleursStables[2] == combinaison[2])
  {
    del[2] = 2;
  }

  else if(couleursStables[2] == combinaison[1] ||couleursStables[2] == combinaison[0] || couleursStables[2] == combinaison[3])
  {
    del[2] = 1;
  }
  else 
  {
    del[2] = 0;
  }

  if(couleursStables[3] == combinaison[3])
  {
    del[3] = 2;
  }

  else if(couleursStables[3] == combinaison[1] ||couleursStables[3] == combinaison[2] || couleursStables[3] == combinaison[0])
  {
    del[3] = 1;
  }
  else 
  {
    del[3] = 0;
  }*/
  
  if (couleursStables[0] == combinaison[0] && couleursStables[1] == combinaison[1] && couleursStables[2] == combinaison[2]
     && couleursStables[3] == combinaison[3])
  {
    Serial2.println("DIFF, Moyen");
    Serial1.println("DEL," + String(del[0]) +","+ String(del[1]) +","+ String(del[2]) +","+ String(del[3]));
    String trame = "ESSAI," + String(essais) + "," + String (couleursStables[0]) +","+ String (couleursStables[1])
     +","+ String (couleursStables[2]) +","+ String (couleursStables[3]) +","+ String (del[0]) +","+ String (del[1]) +","+
     String (del[2]) +","+ String (del[3]);
     delay(1000);
    Serial1.println("FlashVert");
    delay(1000);
    // faire jouer chanson victoire
    DanseVictoire();
    Serial2.println (trame);
    delay(1500);
    Serial1.println("OFF");
    softwareReset();
  }
  lecture = lecture + 1;
}
Serial2.println("DIFF, Moyen");
Serial1.println("DEL," + String(del[0]) +","+ String(del[1]) +","+ String(del[2]) +","+ String(del[3]));
String trame = "ESSAI," + String(essais) + "," + String (couleursStables[0]) +","+ String (couleursStables[1])
 +","+ String (couleursStables[2]) +","+ String (couleursStables[3]) +","+ String (del[0]) +","+ String (del[1]) +","+
 String (del[2]) +","+ String (del[3]);
 Serial2.println (trame);
essais = essais + 1;

}
Serial2.println("WIN," + String(combinaison[0]) +","+ String(combinaison[1]) +","+ String(combinaison[2]) +","+ String(combinaison[3]));
  //lorsque nb essais max
    Serial1.println("FlashRouge");
    //afficher_lose();
    //faire jouer chanson defaite
  delay(2000);
  DanseDefaite();
  delay(1500);
  Serial1.println("OFF");
  softwareReset();
}


if(position == 3)
{
  Serial.println("difficile");
  Serial2.println("DIFF,Difficile");
  GenererCombinaison(3);
  Serial2.println("WIN," + String(combinaison[0]) +","+ String(combinaison[1]) +","+ String(combinaison[2]) +","+ String(combinaison[3]));
  // generer combinaisons difficile aleatoire toutes les combinaisons sont possibles mais moins de feedback

  while(essais < 8)
  {
    
    int lecture = 0;
    while(lecture == 0)
    {
      int test = 1;
    afficher_essais();
    etat_bouton = 500;
   while(test == 1)
   {
    if(ROBUS_IsBumper(3)){
      softwareReset();
    }
    etat_bouton = analogRead(A9);
    if(etat_bouton < 50)
    {
      test = 0;
    }
   }

    for (uint8_t i = 0; i < NB_CAPTEURS; i++) {
    if (!present[i]) continue;

    uint16_t r = 0, g = 0, b = 0, c = 0;
    if (!lireBrut(i, r, g, b, c)) continue;

    float ecartSurC = 0.0f;
    Couleurs lue = identifierCouleur(r, g, b, c, ecartSurC);
    bool changement = mettreAJourEtat(i, lue);

    afficherLigne(i, lue, r, g, b, c, ecartSurC, changement);
  }
  //compteur nb bonne couleur bien placer
  if(couleursStables[0] == 6 || couleursStables[1] == 6 || couleursStables[2]== 6 || couleursStables[3] == 6)
  {
    lcd.clear();
    delay(500);
    lcd.setCursor(4, 1);
    lcd.print("JETON(S)");
    lcd.setCursor(3,2);
    lcd.print("MANQUANT(S)");
    delay(1500);
    lecture = lecture -1 ;
  }
  int compteur = 0;
 if(couleursStables[0] == combinaison[0])
  {
    compteur = compteur + 1;
  }
  if(couleursStables[1] == combinaison[1])
  {
    compteur = compteur + 1;
  }
  if(couleursStables[2] == combinaison[2])
  {
    compteur = compteur + 1;
  }
  if(couleursStables[3] == combinaison[3])
  {
    compteur = compteur + 1;
  }
  
  for(int i = 0; i < compteur; i++)
  {
    del[i] = 2;
  }
  for(int j = 3; j >= compteur; j--)
  {
    del[j] = 0;
  }

  if (couleursStables[0] == combinaison[0] && couleursStables[1] == combinaison[1] && couleursStables[2] == combinaison[2] 
    && couleursStables[3]== combinaison[3])
  {
    Serial2.println("DIFF, Difficile");
    Serial1.println("DEL," + String(del[0]) +","+ String(del[1]) +","+ String(del[2]) +","+ String(del[3]));
    String trame = "ESSAI," + String(essais) + "," + String (couleursStables[0]) +","+ String (couleursStables[1])
    +","+ String (couleursStables[2]) +","+ String (couleursStables[3]) +","+ String (del[0]) +","+ String (del[1]) +","+
    String (del[2]) +","+ String (del[3]);
    delay(1000);
    Serial2.println (trame);
    Serial1.println("FlashVert");
    delay(1000);
    // faire jouer chanson victoire
    DanseVictoire();
    delay(1500);
    Serial1.println("OFF");
    softwareReset();

  }
  lecture = lecture + 1;
}
Serial2.println("DIFF, Difficile");
Serial1.println("DEL," + String(del[0]) +","+ String(del[1]) +","+ String(del[2]) +","+ String(del[3]));
String trame = "ESSAI," + String(essais) + "," + String (couleursStables[0]) +","+ String (couleursStables[1])
 +","+ String (couleursStables[2]) +","+ String (couleursStables[3]) +","+ String (del[0]) +","+ String (del[1]) +","+
 String (del[2]) +","+ String (del[3]);
 Serial2.println (trame);
  essais = essais + 1;
  
}
  // lorsque nb essais max atteint
  Serial2.println("WIN," + String(combinaison[0]) +","+ String(combinaison[1]) +","+ String(combinaison[2]) +","+ String(combinaison[3]));
    Serial1.println("FlashRouge");
    delay(2000);
    //faire jouer chanson defaite
  DanseDefaite();
  delay(1500);
Serial1.println("OFF");
softwareReset();
}
}
