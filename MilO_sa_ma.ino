//Milo sa, ma..
/*
  =========================================================
  MILO SA, MA.. - Consolina minigiochi
  ESP32-C3 Mini + OLED 128x64 I2C + 2 pulsanti
  =========================================================
  Macchina a stati:
  - Ogni minigioco è uno STATO
  - Premendo i due pulsanti INSIEME si passa al minigioco successivo
  - All'accensione parte sempre dal minigioco 1
  - Ogni stato mostra "MINIGIOCO #" e poi richiama la funzione
    del gioco corrispondente (per ora vuota/placeholder)

  LIBRERIE NECESSARIE (da installare da Library Manager):
  - Adafruit GFX Library
  - Adafruit SSD1306

  COLLEGAMENTI TIPICI ESP32-C3 Mini:
  - OLED SDA  -> GPIO 8  (verifica il pinout della tua board)
  - OLED SCL  -> GPIO 9  (verifica il pinout della tua board)
  - OLED VCC  -> 3V3
  - OLED GND  -> GND
  - Pulsante 1 -> GPIO 4  e GND (INPUT_PULLUP)
  - Pulsante 2 -> GPIO 5  e GND (INPUT_PULLUP)
  =========================================================
*/

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---------- CONFIGURAZIONE SCHERMO ----------
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET    -1     // -1 se il reset è condiviso con l'ESP32
#define SCREEN_ADDRESS 0x3C  // indirizzo I2C tipico (a volte 0x3D)

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ---------- CONFIGURAZIONE PULSANTI ----------
#define BTN1_PIN 4
#define BTN2_PIN 5

// ---------- NUMERO DI MINIGIOCHI ----------
#define NUM_MINIGIOCHI 4

// ---------- MACCHINA A STATI ----------
enum StatoGioco {
  MINIGIOCO_1 = 0,
  MINIGIOCO_2 = 1,
  MINIGIOCO_3 = 2,
  MINIGIOCO_4 = 3
};

StatoGioco statoCorrente = MINIGIOCO_1;
bool statoAppenaCambiato = true;  // per mostrare "MINIGIOCO #" una volta sola

// Debounce / gestione pressione combinata
unsigned long ultimoCambioStato = 0;
const unsigned long DEBOUNCE_CAMBIO_STATO = 400; // ms

// =========================================================
//                      SETUP
// =========================================================
void setup() {
  Serial.begin(115200);

  pinMode(BTN1_PIN, INPUT_PULLUP);
  pinMode(BTN2_PIN, INPUT_PULLUP);

  if (!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println(F("Errore inizializzazione OLED"));
    while (true) { delay(1000); }
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("MilO sa, ma.."));
  display.display();
  delay(800);

  statoCorrente = MINIGIOCO_1;
  statoAppenaCambiato = true;
}

// =========================================================
//                      LOOP PRINCIPALE
// =========================================================
void loop() {
  gestisciCambioStato();

  if (statoAppenaCambiato) {
    mostraTitoloMinigioco(statoCorrente);
    statoAppenaCambiato = false;
    delay(700);
  }

  switch (statoCorrente) {
    case MINIGIOCO_1:
      loopMinigioco1();
      break;
    case MINIGIOCO_2:
      loopMinigioco2();
      break;
    case MINIGIOCO_3:
      loopMinigioco3();
      break;
    case MINIGIOCO_4:
      loopMinigioco4();
      break;
  }
}

// =========================================================
//        GESTIONE PULSANTI E CAMBIO STATO
// =========================================================

void gestisciCambioStato() {
  bool btn1Premuto = (digitalRead(BTN1_PIN) == LOW);
  bool btn2Premuto = (digitalRead(BTN2_PIN) == LOW);

  unsigned long ora = millis();

  if (btn1Premuto && btn2Premuto && (ora - ultimoCambioStato > DEBOUNCE_CAMBIO_STATO)) {
    int prossimo = (int)statoCorrente + 1;
    if (prossimo >= NUM_MINIGIOCHI) prossimo = 0;

    statoCorrente = (StatoGioco)prossimo;
    statoAppenaCambiato = true;
    ultimoCambioStato = ora;

    resetMinigiochi();
  }
}

void mostraTitoloMinigioco(StatoGioco stato) {
  display.clearDisplay();
  display.setTextSize(2);
  display.setCursor(10, 20);
  display.print(F("MINIGIOCO "));
  display.print((int)stato + 1);
  display.display();
}

void resetMinigiochi() {
  // TODO: reset variabili specifiche quando implementeremo i giochi
}

// =========================================================
//   PLACEHOLDER DEI 4 MINIGIOCHI
// =========================================================

void loopMinigioco1() {
  // TODO: logica minigioco 1
}

void loopMinigioco2() {
  // TODO: logica minigioco 2
}

void loopMinigioco3() {
  // TODO: logica minigioco 3
}

void loopMinigioco4() {
  // TODO: logica minigioco 4
}
