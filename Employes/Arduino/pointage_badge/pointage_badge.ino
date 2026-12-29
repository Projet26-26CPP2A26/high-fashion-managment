#define SIMULATION 0
#define ECRAN 0
#define CAPTEUR 1

#include <SPI.h>
#if ECRAN
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#endif
#include <Servo.h>
#if !SIMULATION
#include <MFRC522.h>
#endif

const byte PIN_SS = 10;
const byte PIN_RST = 8;
const byte PIN_TFT_CS = A1;
const byte PIN_TFT_DC = 5;
const byte PIN_TFT_RST = A0;
const byte PIN_BUZZER = 7;
const byte PIN_SERVO = 6;
const byte PIN_TRIG = 2;
const byte PIN_ECHO = 3;
const byte PIN_BOUTONS[3] = {4, 9, A2};
const char *BADGES_SIMULES[3] = {"04A1B2C3", "04D4E5F6", "0BADBAD0"};

const unsigned long DELAI_REPONSE = 3000;
const unsigned long DUREE_MESSAGE = 3000;
const int PORTE_FERMEE = 0;
const int PORTE_OUVERTE = 90;
const unsigned long PORTE_MIN = 1500;
const unsigned long PORTE_MAX = 8000;
const unsigned long PORTE_SANS_CAPTEUR = 3000;
const int SEUIL_PROCHE = 70;
const int SEUIL_LOIN = 90;
const unsigned long FENETRE_SCAN = 10000;

class Note {
public:
    unsigned int frequence;
    unsigned int duree;
    unsigned int suivante;
};

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b)
{
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

const uint16_t FOND = rgb(27, 27, 29);
const uint16_t CARTE = rgb(35, 35, 38);
const uint16_t OR = rgb(226, 207, 159);
const uint16_t VERT = rgb(127, 192, 138);
const uint16_t ROUGE = rgb(217, 100, 90);
const uint16_t AMBRE = rgb(224, 164, 88);
const uint16_t GRIS = rgb(143, 140, 134);
const uint16_t BLANC = rgb(243, 240, 234);
const uint16_t SOMBRE = rgb(70, 68, 64);

const byte ICONE_BADGE = 0;
const byte ICONE_ATTENTE = 1;
const byte ICONE_VALIDE = 2;
const byte ICONE_REFUS = 3;
const byte ICONE_DEJA = 4;
const int ICONE_X = 62;
const int ICONE_Y = 126;

const Note SON_ARRIVEE[] = {{659, 45, 75}, {988, 70, 0}};
const Note SON_DEPART[] = {{988, 45, 75}, {659, 70, 0}};
const Note SON_REFUS[] = {{330, 60, 110}, {330, 80, 0}};
const Note SON_DEJA[] = {{659, 45, 0}};

#if ECRAN
Adafruit_ILI9341 ecranTft(PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);
#endif
Servo porte;
#if !SIMULATION
MFRC522 lecteur(PIN_SS, PIN_RST);
#else
bool etatPrecedent[3] = {false, false, false};
#endif

char ligne[48];
byte longueur = 0;
bool attente = false;
bool messageAffiche = false;
bool porteOuverte = false;
unsigned long debutAttente = 0;
unsigned long debutMessage = 0;
const Note *melodie = NULL;
byte notesRestantes = 0;
unsigned long prochaineNote = 0;
byte phase = 0;
const byte MODE_NORMAL = 0;
const byte MODE_PROG = 1;
const byte MODE_LECTURE = 2;
const byte MODE_FORMAT = 3;
byte mode = MODE_NORMAL;
char progNom[11] = "";
char progId[8] = "";
unsigned long prochainPoint = 0;
unsigned long debutPorte = 0;
bool proche = false;
byte compteProche = 0;
byte compteLoin = 0;
unsigned long prochaineMesure = 0;
unsigned long dernierProche = 0;
bool vuProche = false;
unsigned long prochainControle = 0;
unsigned long prochaineRelance = 30000;

#if ECRAN
void ecrire(const char *texte, int y, byte taille, uint16_t couleur)
{
    while (taille > 1 && strlen(texte) * 6 * taille > 192) {
        taille--;
    }
    ecranTft.setTextSize(taille);
    ecranTft.setTextColor(couleur);
    ecranTft.setCursor(104, y);
    ecranTft.print(texte);
}

void trait(int x0, int y0, int x1, int y1, uint16_t couleur)
{
    for (int e = -1; e <= 1; e++) {
        ecranTft.drawLine(x0, y0 + e, x1, y1 + e, couleur);
    }
}

void icone(byte type, uint16_t accent)
{
    const int x = ICONE_X;
    const int y = ICONE_Y;
    ecranTft.fillCircle(x, y, 28, FOND);
    ecranTft.drawCircle(x, y, 28, accent);
    ecranTft.drawCircle(x, y, 27, accent);
    if (type == ICONE_BADGE) {
        ecranTft.drawRoundRect(x - 14, y - 10, 28, 20, 3, accent);
        ecranTft.fillRoundRect(x - 10, y - 5, 8, 7, 1, accent);
        ecranTft.drawFastHLine(x + 1, y - 3, 9, accent);
        ecranTft.drawFastHLine(x + 1, y + 1, 6, accent);
        ecranTft.drawFastHLine(x - 10, y + 6, 20, accent);
    } else if (type == ICONE_VALIDE) {
        trait(x - 12, y, x - 4, y + 8, accent);
        trait(x - 4, y + 8, x + 12, y - 8, accent);
    } else if (type == ICONE_REFUS) {
        trait(x - 10, y - 10, x + 10, y + 10, accent);
        trait(x + 10, y - 10, x - 10, y + 10, accent);
    } else if (type == ICONE_DEJA) {
        ecranTft.drawCircle(x, y, 13, accent);
        ecranTft.drawCircle(x, y, 12, accent);
        trait(x, y, x, y - 8, accent);
        trait(x, y, x + 7, y + 4, accent);
    }
}

void points()
{
    for (byte i = 0; i < 3; i++) {
        ecranTft.fillCircle(ICONE_X - 12 + i * 12, ICONE_Y, 4, i == phase ? OR : SOMBRE);
    }
    phase = (phase + 1) % 3;
    prochainPoint = millis() + 220;
}

void cadre()
{
    ecranTft.fillScreen(FOND);
    ecranTft.setTextSize(3);
    ecranTft.setTextColor(OR);
    ecranTft.setCursor(16, 14);
    ecranTft.print("AUREA");
    ecranTft.setTextSize(1);
    ecranTft.setTextColor(GRIS);
    ecranTft.setCursor(116, 24);
    ecranTft.print("Atelier Velora");
    ecranTft.drawFastHLine(16, 48, 288, OR);
}

void etatPorte()
{
    const uint16_t couleur = porteOuverte ? VERT : GRIS;
    ecranTft.fillRect(0, 202, 320, 38, FOND);
    ecranTft.drawRoundRect(porteOuverte ? 22 : 18, 206, 10, 14, 5, couleur);
    ecranTft.fillRoundRect(16, 214, 14, 12, 2, couleur);
    ecranTft.setTextSize(2);
    ecranTft.setTextColor(couleur);
    ecranTft.setCursor(40, 212);
    ecranTft.print(porteOuverte ? "Porte ouverte" : "Porte fermee");
    ecranTft.fillCircle(222, 219, 3, VERT);
    ecranTft.setTextSize(1);
    ecranTft.setTextColor(GRIS);
    ecranTft.setCursor(232, 216);
    ecranTft.print("Lecteur RFID");
}

void afficher(uint16_t accent, byte type, const char *titre, const char *nom, const char *info)
{
    ecranTft.fillRoundRect(16, 60, 288, 132, 12, CARTE);
    ecranTft.drawRoundRect(16, 60, 288, 132, 12, accent);
    ecranTft.fillRect(40, 60, 240, 3, accent);
    icone(type, accent);
    ecrire(titre, 84, 2, accent);
    ecrire(nom, 108, 3, BLANC);
    ecrire(info, 146, 2, GRIS);
    etatPorte();
}
#else
void points()
{
    prochainPoint = millis() + 220;
}

void cadre()
{
}

void afficher(uint16_t accent, byte type, const char *titre, const char *nom, const char *info)
{
}
#endif

void accueil()
{
    if (mode == MODE_PROG) {
        afficher(AMBRE, ICONE_BADGE, "PROGRAMMATION", progNom, "Posez la carte");
    } else if (mode == MODE_LECTURE) {
        afficher(AMBRE, ICONE_BADGE, "LECTURE", "Badge", "Posez le badge");
    } else if (mode == MODE_FORMAT) {
        afficher(ROUGE, ICONE_BADGE, "FORMATAGE", "Badge", "Posez le badge");
    } else {
        afficher(OR, ICONE_BADGE, "POINTAGE", "Bonjour", "Badge au lecteur");
    }
    messageAffiche = false;
}

void fermer()
{
    if (!porteOuverte) {
        return;
    }
    porte.write(PORTE_FERMEE);
    porteOuverte = false;
}

void ouvrir()
{
    porte.write(PORTE_OUVERTE);
    porteOuverte = true;
    debutPorte = millis();
}

void gererPorte()
{
    if (!porteOuverte) {
        return;
    }
    const unsigned long ouvert = millis() - debutPorte;
#if CAPTEUR
    if ((ouvert > PORTE_MIN && !proche) || ouvert > PORTE_MAX) {
        fermer();
    }
#else
    if (ouvert > PORTE_SANS_CAPTEUR) {
        fermer();
    }
#endif
}

#if CAPTEUR
void changerPresence(bool present)
{
    proche = present;
    compteProche = 0;
    compteLoin = 0;
    Serial.println(present ? "PRES:1" : "PRES:0");
    if (present && !porteOuverte && !attente && !messageAffiche && notesRestantes == 0) {
        tone(PIN_BUZZER, 1319, 30);
        afficher(OR, ICONE_BADGE, "BIENVENUE", "Badge", "Presentez-le");
    } else if (!present && !attente && !messageAffiche) {
        accueil();
    }
}

void mesurer()
{
    if ((long)(millis() - prochaineMesure) < 0) {
        return;
    }
    prochaineMesure = millis() + 100;
    digitalWrite(PIN_TRIG, LOW);
    delayMicroseconds(2);
    digitalWrite(PIN_TRIG, HIGH);
    delayMicroseconds(10);
    digitalWrite(PIN_TRIG, LOW);
    const unsigned long duree = pulseIn(PIN_ECHO, HIGH, 12000);
    const int distance = duree == 0 ? 999 : int(duree / 58);
    if (distance < SEUIL_PROCHE) {
        compteLoin = 0;
        dernierProche = millis();
        vuProche = true;
        if (!proche && ++compteProche >= 1) {
            changerPresence(true);
        }
    } else if (distance > SEUIL_LOIN) {
        compteProche = 0;
        if (proche && ++compteLoin >= 8) {
            changerPresence(false);
        }
    }
}
#endif

void message(uint16_t accent, byte type, const char *titre, const char *nom, const char *info)
{
    afficher(accent, type, titre, nom, info);
    messageAffiche = true;
    debutMessage = millis();
}

void jouer(const Note *notes, byte nombre)
{
    melodie = notes;
    notesRestantes = nombre;
    prochaineNote = millis();
}

void jouerNotes()
{
    if (notesRestantes == 0 || (long)(millis() - prochaineNote) < 0) {
        return;
    }
    tone(PIN_BUZZER, melodie->frequence, melodie->duree);
    prochaineNote = millis() + melodie->suivante;
    melodie++;
    notesRestantes--;
}

void refuser(const char *titre, const char *nom, const char *info)
{
    fermer();
    jouer(SON_REFUS, 2);
    message(ROUGE, ICONE_REFUS, titre, nom, info);
}

void traiter(char *texte)
{
    char *type = strtok(texte, ";");
    char *nom = strtok(NULL, ";");
    char *info = strtok(NULL, ";");
    if (type != NULL && strcmp(type, "PROG") == 0) {
        strncpy(progNom, nom ? nom : "", sizeof(progNom) - 1);
        strncpy(progId, info ? info : "", sizeof(progId) - 1);
        mode = MODE_PROG;
        jouer(SON_DEJA, 1);
        accueil();
        return;
    }
    if (type != NULL && (strcmp(type, "READ") == 0 || strcmp(type, "FMT") == 0)) {
        mode = strcmp(type, "READ") == 0 ? MODE_LECTURE : MODE_FORMAT;
        jouer(SON_DEJA, 1);
        accueil();
        return;
    }
    if (type != NULL && strcmp(type, "PASS") == 0) {
        char detail[24];
        snprintf(detail, sizeof(detail), "Arrivee a %s", info ? info : "");
        attente = false;
        jouer(SON_ARRIVEE, 2);
        ouvrir();
        message(VERT, ICONE_VALIDE, "BIENVENUE", nom ? nom : "", detail);
        return;
    }
    if (type != NULL && strcmp(type, "BYE") == 0) {
        char detail[24];
        snprintf(detail, sizeof(detail), "Travail %s", info ? info : "");
        attente = false;
        jouer(SON_DEPART, 2);
        ouvrir();
        message(OR, ICONE_VALIDE, "A BIENTOT", nom ? nom : "", detail);
        return;
    }
    if (type != NULL && strcmp(type, "DENY") == 0) {
        attente = false;
        refuser("ACCES REFUSE", nom ? nom : "Badge inconnu", "Voir l'accueil");
        return;
    }
    if (type != NULL && strcmp(type, "STOP") == 0) {
        mode = MODE_NORMAL;
        accueil();
        return;
    }
    if (type == NULL || !attente) {
        return;
    }
    char detail[24];
    if (strcmp(type, "IN") == 0) {
        snprintf(detail, sizeof(detail), "Arrivee a %s", info ? info : "");
        jouer(SON_ARRIVEE, 2);
        ouvrir();
        message(VERT, ICONE_VALIDE, "BIENVENUE", nom ? nom : "", detail);
    } else if (strcmp(type, "OUT") == 0) {
        snprintf(detail, sizeof(detail), "Travail %s", info ? info : "");
        jouer(SON_DEPART, 2);
        ouvrir();
        message(OR, ICONE_VALIDE, "A BIENTOT", nom ? nom : "", detail);
    } else if (strcmp(type, "WAIT") == 0) {
        jouer(SON_DEJA, 1);
        message(AMBRE, ICONE_DEJA, "DEJA ENREGISTRE", nom ? nom : "", "Deja pointe");
    } else if (strcmp(type, "OPEN") == 0) {
        jouer(SON_DEJA, 1);
        message(AMBRE, ICONE_ATTENTE, "OUVERTURE", "AUREA", "Patientez");
    } else if (strcmp(type, "INSCRIT") == 0) {
        mode = MODE_NORMAL;
        jouer(SON_ARRIVEE, 2);
        message(VERT, ICONE_VALIDE, "BADGE PROGRAMME", nom ? nom : "", "Carte prete");
    } else if (strcmp(type, "LU") == 0) {
        mode = MODE_NORMAL;
        jouer(SON_ARRIVEE, 2);
        message(VERT, ICONE_VALIDE, "BADGE LU", nom ? nom : "", "Voir l'ecran PC");
    } else if (strcmp(type, "VIDE") == 0) {
        mode = MODE_NORMAL;
        jouer(SON_DEPART, 2);
        message(OR, ICONE_VALIDE, "BADGE FORMATE", "Carte vide", "Prete a associer");
    } else if (strcmp(type, "NO") == 0) {
        refuser("ACCES REFUSE", nom ? nom : "Badge inconnu", "Voir l'accueil");
    } else if (strcmp(type, "ERR") == 0) {
        refuser("BASE HORS LIGNE", "Erreur", "Reessayez");
    } else {
        return;
    }
    attente = false;
}

void envoyer(const char *uid, const char *donnees = NULL)
{
    Serial.print("BADGE:");
    Serial.print(uid);
    if (donnees != NULL) {
        Serial.print(';');
        Serial.print(donnees);
    }
    Serial.println();
    attente = true;
    debutAttente = millis();
    messageAffiche = false;
    afficher(OR, ICONE_ATTENTE, "VERIFICATION", "Un instant", "Lecture du badge");
    points();
}

void lireOrdinateur()
{
    while (Serial.available() > 0) {
        char c = Serial.read();
        if (c == '\r') {
            continue;
        }
        if (c == '\n') {
            ligne[longueur] = '\0';
            if (longueur > 0) {
                traiter(ligne);
            }
            longueur = 0;
        } else if (longueur < sizeof(ligne) - 1) {
            ligne[longueur++] = c;
        }
    }
}

#if !SIMULATION
void controlerLecteur()
{
    if (attente || (long)(millis() - prochainControle) < 0) {
        return;
    }
    prochainControle = millis() + 3000;
    const byte version = lecteur.PCD_ReadRegister(MFRC522::VersionReg);
    const bool libre = mode == MODE_NORMAL && !messageAffiche && !porteOuverte;
    if (version == 0x00 || version == 0xFF || (libre && (long)(millis() - prochaineRelance) >= 0)) {
        lecteur.PCD_Init();
        prochaineRelance = millis() + 30000;
    }
    lecteur.PCD_AntennaOn();
}

bool authentifier()
{
    MFRC522::MIFARE_Key cle;
    for (byte i = 0; i < 6; i++) {
        cle.keyByte[i] = 0xFF;
    }
    return lecteur.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_A, 7, &cle, &lecteur.uid) == MFRC522::STATUS_OK;
}

bool viderCarte()
{
    if (!authentifier()) {
        return false;
    }
    byte bloc[18];
    memset(bloc, 0, sizeof(bloc));
    for (byte b = 4; b <= 6; b++) {
        if (lecteur.MIFARE_Write(b, bloc, 16) != MFRC522::STATUS_OK) {
            return false;
        }
    }
    return true;
}

void lireCarte(char *sortie)
{
    sortie[0] = '\0';
    if (!authentifier()) {
        return;
    }
    byte n = 0;
    for (byte b = 4; b <= 5; b++) {
        byte bloc[18];
        byte taille = sizeof(bloc);
        if (lecteur.MIFARE_Read(b, bloc, &taille) != MFRC522::STATUS_OK) {
            break;
        }
        if (b == 5) {
            sortie[n++] = ';';
        }
        for (byte i = 0; i < 16 && bloc[i] != 0; i++) {
            if (bloc[i] >= 32 && bloc[i] < 127 && bloc[i] != ';') {
                sortie[n++] = bloc[i];
            }
        }
    }
    sortie[n] = '\0';
}

bool ecrireCarte()
{
    if (!viderCarte()) {
        return false;
    }
    byte bloc[18];
    memset(bloc, 0, sizeof(bloc));
    snprintf((char *)bloc, 16, "AUREA:%s", progId);
    if (lecteur.MIFARE_Write(4, bloc, 16) != MFRC522::STATUS_OK) {
        return false;
    }
    memset(bloc, 0, sizeof(bloc));
    strncpy((char *)bloc, progNom, 15);
    return lecteur.MIFARE_Write(5, bloc, 16) == MFRC522::STATUS_OK;
}
#endif

void lireBadge()
{
    if (attente || messageAffiche) {
        return;
    }
#if CAPTEUR
    if (mode == MODE_NORMAL && !proche && !(vuProche && millis() - dernierProche < FENETRE_SCAN)) {
        return;
    }
#endif
#if SIMULATION
    for (byte i = 0; i < 3; i++) {
        bool appuye = digitalRead(PIN_BOUTONS[i]) == LOW;
        if (appuye && !etatPrecedent[i]) {
            etatPrecedent[i] = true;
            envoyer(BADGES_SIMULES[i]);
            return;
        }
        etatPrecedent[i] = appuye;
    }
#else
    if (!lecteur.PICC_IsNewCardPresent() || !lecteur.PICC_ReadCardSerial()) {
        return;
    }
    char uid[21];
    byte n = 0;
    for (byte i = 0; i < lecteur.uid.size && n < 20; i++) {
        snprintf(uid + n, 3, "%02X", lecteur.uid.uidByte[i]);
        n += 2;
    }
    uid[n] = '\0';
    char donnees[36];
    donnees[0] = '\0';
    bool echec = false;
    if (mode == MODE_PROG) {
        echec = !ecrireCarte();
    } else if (mode == MODE_FORMAT) {
        echec = !viderCarte();
    } else if (mode == MODE_LECTURE) {
        lireCarte(donnees);
    }
    lecteur.PICC_HaltA();
    lecteur.PCD_StopCrypto1();
    if (echec) {
        jouer(SON_REFUS, 2);
        message(ROUGE, ICONE_REFUS, "ECRITURE IMPOSSIBLE", "Carte", "Autre carte");
        return;
    }
    envoyer(uid, mode == MODE_LECTURE ? donnees : NULL);
#endif
}

void setup()
{
    Serial.begin(9600);
    pinMode(PIN_BUZZER, OUTPUT);
    pinMode(PIN_SS, OUTPUT);
    digitalWrite(PIN_SS, HIGH);
    porte.attach(PIN_SERVO);
    porte.write(PORTE_FERMEE);
#if ECRAN
    ecranTft.begin();
    ecranTft.setRotation(1);
#endif
    cadre();
#if SIMULATION
    for (byte i = 0; i < 3; i++) {
        pinMode(PIN_BOUTONS[i], INPUT_PULLUP);
    }
#else
    SPI.begin();
    lecteur.PCD_Init();
#endif
#if CAPTEUR
    pinMode(PIN_TRIG, OUTPUT);
    pinMode(PIN_ECHO, INPUT);
#endif
    Serial.println("HELLO");
    accueil();
}

void loop()
{
    jouerNotes();
    lireOrdinateur();
#if CAPTEUR
    mesurer();
#endif
    gererPorte();
#if !SIMULATION
    controlerLecteur();
#endif
    if (attente && (long)(millis() - prochainPoint) >= 0) {
        points();
    }
    if (attente && millis() - debutAttente >= DELAI_REPONSE) {
        attente = false;
        refuser("PC NON CONNECTE", "Hors ligne", "Reessayez");
    }
    if (messageAffiche && millis() - debutMessage >= DUREE_MESSAGE) {
        accueil();
    }
    lireBadge();
}
