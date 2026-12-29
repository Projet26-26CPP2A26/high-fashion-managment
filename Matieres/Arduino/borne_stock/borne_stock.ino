#include <Wire.h>
#include <LiquidCrystal_I2C.h>

#define PIN_BUZZER 10
LiquidCrystal_I2C lcd(0x27, 16, 2);

const char touches[4][4] = {
  {'1', '2', '3', 'A'}, {'4', '5', '6', 'B'}, {'7', '8', '9', 'C'}, {'*', '0', '#', 'D'}};
const byte lignes[4] = {9, 8, 7, 6};
const byte colonnes[4] = {5, 4, 3, 2};

String id = "", quantite = "", reponse = "";
char operation = 0;
char derniere = 0;
bool attente = false, termine = false;
unsigned long debut = 0;

char lireClavier()
{
  char lue = 0;
  for (byte l = 0; l < 4; l++) {
    digitalWrite(lignes[l], LOW);
    for (byte c = 0; c < 4; c++)
      if (digitalRead(colonnes[c]) == LOW) lue = touches[l][c];
    digitalWrite(lignes[l], HIGH);
  }
  if (lue == derniere) return 0;
  delay(25);
  derniere = lue;
  return lue;
}

void afficher(String l1, String l2)
{
  lcd.clear();
  lcd.print(l1.substring(0, 16));
  lcd.setCursor(0, 1);
  lcd.print(l2.substring(0, 16));
}

void accueil()
{
  id = "";
  quantite = "";
  operation = 0;
  attente = false;
  termine = false;
  afficher("AUREA  Stock", "ID matiere ?");
}

void ecran()
{
  if (operation == 0) afficher("ID : " + id, "A+  B-  C=voir");
  else afficher(String(operation == 'E' ? "Entree ID " : "Sortie ID ") + id, "Qte : " + quantite + "  #=OK");
}

void envoyer(String message)
{
  Serial.println(message);
  afficher("Recherche...", "");
  attente = true;
  debut = millis();
}

void traiterReponse()
{
  int a = reponse.indexOf('|'), b = reponse.lastIndexOf('|');
  if (a < 0 || a == b) return;
  afficher(reponse.substring(0, a), reponse.substring(a + 1, b));
  char etat = reponse.charAt(b + 1);
  int bips = etat == '1' ? 3 : etat == '2' ? 1 : 0;
  for (int i = 0; i < bips; i++) {
    tone(PIN_BUZZER, etat == '2' ? 300 : 1000, 200);
    delay(350);
  }
  if (reponse.startsWith("ID introuvable")) id = "";
  quantite = "";
  operation = 0;
  attente = false;
  termine = true;
}

void traiterTouche(char t)
{
  if (t == 'D') { accueil(); return; }
  if (attente) return;
  bool fini = termine;
  termine = false;

  if (t >= '0' && t <= '9') {
    if (fini) id = "";
    if (operation == 0 && id.length() < 6) id += t;
    if (operation != 0 && quantite.length() < 5) quantite += t;
  }
  else if (t == '*') {
    if (quantite.length() > 0) quantite.remove(quantite.length() - 1);
    else if (operation != 0) operation = 0;
    else if (id.length() > 0) id.remove(id.length() - 1);
    if (id.length() == 0) { accueil(); return; }
  }
  else if (id.length() == 0) { afficher("Tapez d'abord", "l'ID matiere"); return; }
  else if (t == 'A') { operation = 'E'; quantite = ""; }
  else if (t == 'B') { operation = 'S'; quantite = ""; }
  else if (t == 'C' || operation == 0) { envoyer("C" + id); return; }
  else if (quantite.length() == 0) { afficher("Quantite ?", "puis #"); return; }
  else { envoyer(String(operation) + id + ":" + quantite); return; }

  ecran();
}

void setup()
{
  Serial.begin(9600);
  pinMode(PIN_BUZZER, OUTPUT);
  for (byte i = 0; i < 4; i++) {
    pinMode(lignes[i], OUTPUT);
    digitalWrite(lignes[i], HIGH);
    pinMode(colonnes[i], INPUT_PULLUP);
  }
  lcd.init();
  lcd.backlight();
  accueil();
}

void loop()
{
  char t = lireClavier();
  if (t) traiterTouche(t);

  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') { traiterReponse(); reponse = ""; }
    else if (c != '\r' && reponse.length() < 60) reponse += c;
  }

  if (attente && millis() - debut > 5000) {
    accueil();
    afficher("AUREA ferme ?", "Pas de reponse");
  }
}
