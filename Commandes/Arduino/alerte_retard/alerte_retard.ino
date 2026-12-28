const int LED_ROUGE = 8;
const int LED_VERTE = 7;
const int BUZZER    = 9;
const int BOUTON    = 2;

void setup() {
  pinMode(LED_ROUGE, OUTPUT);
  pinMode(LED_VERTE, OUTPUT);
  pinMode(BUZZER, OUTPUT);
  pinMode(BOUTON, INPUT_PULLUP);
  Serial.begin(9600);
  Serial.println("Pret");
  digitalWrite(LED_VERTE, HIGH);
}

void loop() {
  if (Serial.available()) {
    String message = Serial.readStringUntil('\n');
    int etat = message.lastIndexOf('|');
    bool alerte = etat >= 0 ? message.substring(etat + 1).toInt() == 2 : message.toInt() > 0;
    if (alerte) {
      digitalWrite(LED_ROUGE, HIGH);
      digitalWrite(LED_VERTE, LOW);
      tone(BUZZER, 1000, 500);
    } else {
      digitalWrite(LED_ROUGE, LOW);
      digitalWrite(LED_VERTE, HIGH);
      noTone(BUZZER);
    }
  }

  if (digitalRead(BOUTON) == LOW) {
    Serial.println("LIVRE");
    delay(300);
  }
}
