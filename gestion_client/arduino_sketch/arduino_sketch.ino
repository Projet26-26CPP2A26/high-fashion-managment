// AUREA - Tableau d'alerte retouches  (Qt -> Arduino)
// Qt envoie une ligne :  A|niveau|ligne1|ligne2
//   niveau 0 = aucune retouche  -> drapeau en bas, 1 petit bip
//   niveau 1 = retouche legere  -> drapeau a mi-hauteur, 1 bip
//   niveau 2 = retouche importante -> drapeau en haut, 3 bips
//
// Branchements :
//   LCD I2C : GND->GND, VCC->5V, SDA->A4, SCL->A5
//   Servo   : marron->GND, rouge->5V, orange->pin 9
//   Buzzer  : + -> pin 8, - -> GND
//
// Bibliotheque a installer : "LiquidCrystal I2C" (Frank de Brabander)
//   Croquis > Inclure une bibliotheque > Gerer les bibliotheques

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Servo.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);   // si l'ecran reste vide, essaie l'adresse 0x3F
Servo drapeau;

const int PIN_SERVO  = 9;
const int PIN_BUZZER = 8;

void afficher(String l1, String l2) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(l1.substring(0, 16));
  lcd.setCursor(0, 1);
  lcd.print(l2.substring(0, 16));
}

void bips(int n) {
  for (int i = 0; i < n; i++) {
    tone(PIN_BUZZER, 1000, 200);
    delay(300);
  }
}

void traiter(String m) {
  if (!m.startsWith("A|")) return;
  int p1 = m.indexOf('|', 2);
  if (p1 < 0) return;
  int p2 = m.indexOf('|', p1 + 1);
  if (p2 < 0) return;

  int niveau = m.substring(2, p1).toInt();
  String l1 = m.substring(p1 + 1, p2);
  String l2 = m.substring(p2 + 1);

  afficher(l1, l2);
  if (niveau == 0) {
    drapeau.write(0);
    tone(PIN_BUZZER, 1500, 120);
  } else if (niveau == 1) {
    drapeau.write(90);
    bips(1);
  } else {
    drapeau.write(180);
    bips(3);
  }
}

void setup() {
  Serial.begin(9600);
  lcd.init();
  lcd.backlight();
  drapeau.attach(PIN_SERVO);
  drapeau.write(0);
  pinMode(PIN_BUZZER, OUTPUT);
  afficher("AUREA atelier", "En attente...");
}

void loop() {
  if (Serial.available()) {
    String ligne = Serial.readStringUntil('\n');
    ligne.trim();
    traiter(ligne);
  }
}
