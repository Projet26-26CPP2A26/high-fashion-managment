#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Servo.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);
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
