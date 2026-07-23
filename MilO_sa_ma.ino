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

// Bitmap dell'easter egg #1, definita nel tab "obamu.ino" (stesso sketch).
// La dichiariamo qui con "extern" per essere sicuri che sia visibile
// indipendentemente dall'ordine in cui l'IDE Arduino concatena i vari tab.
extern const unsigned char obama_obamu[];

// ---------- CONFIGURAZIONE SCHERMO ----------
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET    -1     // -1 se il reset è condiviso con l'ESP32
#define SCREEN_ADDRESS 0x3C  // indirizzo I2C tipico (a volte 0x3D)

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ---------- CONFIGURAZIONE PULSANTI ----------
#define BTN1_PIN 0
#define BTN2_PIN 21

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

// Dichiarata qui (in cima) perché usata da resetMinigiochi() più sotto;
// la logica/uso vero e proprio è nella sezione MINIGIOCO 2 - PENTAGON DIAL.
unsigned long pentagonUltimoAggiornamento = 0;

// Variabili dell'easter egg del pentagono, dichiarate qui per lo stesso motivo
// (usate da resetMinigiochi()); logica vera e propria nella sezione MINIGIOCO 2.
// streakSinistra/streakDestra NON hanno un tetto: contano quanti giri consecutivi
// sono stati fatti in quella direzione, senza mai troncarsi, così qualunque
// easter egg futuro basato su un numero preciso di giri (anche "il 10°", "il 15°"...)
// può leggerli senza perdere precisione.
int streakSinistra = 0;                    // giri consecutivi a sinistra in corso
int streakDestra = 0;                      // giri consecutivi a destra in corso
int ultimoStreakSinistraPrimaDiDestra = 0; // quanti erano i giri a sinistra appena prima che iniziasse la serie a destra
bool easterEgg1Attivo = false;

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
  delay(2500);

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

// Nomi mostrati a schermo per ogni minigioco (modifica pure qui quando li rinomini)
const char* nomiMinigiochi[NUM_MINIGIOCHI] = {
  "Minigioco 1",
  "PENTAGON DIAL",
  "BUSH HUNT",
  "PATTO SLITHERICH"
};

void mostraTitoloMinigioco(StatoGioco stato) {
  display.clearDisplay();

  // Copia il nome in un buffer modificabile e lo spezza in due righe
  // sul primo spazio (es. "PENTAGON DIAL" -> "PENTAGON" / "DIAL",
  // "MINIGIOCO 4" -> "MINIGIOCO" / "4")
  char buffer[24];
  strncpy(buffer, nomiMinigiochi[(int)stato], sizeof(buffer) - 1);
  buffer[sizeof(buffer) - 1] = '\0';

  char* riga1 = buffer;
  char* riga2 = strchr(buffer, ' ');
  if (riga2 != NULL) {
    *riga2 = '\0'; // taglia riga1 al posto dello spazio
    riga2++;        // riga2 punta a ciò che segue lo spazio
  } else {
    riga2 = buffer + strlen(buffer); // stringa vuota, se non c'è uno spazio
  }

  int lunMax = max((int)strlen(riga1), (int)strlen(riga2));
  int dimensioneTesto = (lunMax > 8) ? 1 : 2;
  display.setTextSize(dimensioneTesto);

  int larghezzaCarattere = 6 * dimensioneTesto;  // ~6px per carattere * fattore di scala
  int altezzaRiga = 8 * dimensioneTesto;         // ~8px per riga * fattore di scala

  int y1 = (dimensioneTesto == 2) ? 14 : 22;
  int y2 = y1 + altezzaRiga + 3;

  int x1 = (SCREEN_WIDTH - larghezzaCarattere * (int)strlen(riga1)) / 2;
  int x2 = (SCREEN_WIDTH - larghezzaCarattere * (int)strlen(riga2)) / 2;
  if (x1 < 0) x1 = 0;
  if (x2 < 0) x2 = 0;

  display.setCursor(x1, y1);
  display.print(riga1);
  display.setCursor(x2, y2);
  display.print(riga2);
  display.display();
}

// =========================================================
//   MINIGIOCO 1 - AEREO VS PALAZZO
// =========================================================
// Un palazzo stretto e alto sta al centro dello schermo.
// - Pulsante SINISTRO (BTN1) -> un aereo parte da sinistra, altezza random,
//   vola verso destra e si schianta contro il palazzo.
// - Pulsante DESTRO (BTN2)   -> un aereo parte da destra, altezza random,
//   vola verso sinistra e si schianta contro il palazzo.
// Il palazzo non subisce mai danni, resta sempre uguale.
// Dopo l'impatto: piccola esplosione a particelle, poi l'aereo sparisce.

// ---- Geometria del palazzo ----
const int BUILDING_X = 59;   // bordo sinistro del palazzo
const int BUILDING_Y = 14;   // bordo superiore del palazzo
const int BUILDING_W = 10;   // larghezza
const int BUILDING_H = 50;   // altezza (arriva fino in fondo allo schermo, 14+50=64)

// ---- Stato interno dell'aereo ----
enum StatoAereo { AEREO_IDLE, AEREO_VOLA, AEREO_ESPLODE };
StatoAereo statoAereo1 = AEREO_IDLE;

// Chiamata dalla macchina a stati globale ogni volta che si cambia minigioco:
// resetta l'aereo così non resta a metà volo se si torna su questo minigioco.
void resetMinigiochi() {
  statoAereo1 = AEREO_IDLE;

  // Non azzeriamo i contatori dei giri del pentagono (pentagonGiriOrario/Antiorario):
  // devono restare validi per tutta la sessione, servono per gli easter egg futuri.
  // Azzeriamo solo il riferimento del tempo, per evitare un salto di rotazione
  // dovuto al tempo passato su un altro minigioco.
  pentagonUltimoAggiornamento = 0;

  // Easter egg #1: ad ogni cambio di minigioco si azzera la combo e si nasconde
  // l'immagine, così tornando su Pentagon Dial si può ritentare da capo.
  streakSinistra = 0;
  streakDestra = 0;
  ultimoStreakSinistraPrimaDiDestra = 0;
  easterEgg1Attivo = false;
}

int aereoX = 0;
int aereoY = 0;
int aereoDir = 0;              // -1 = vola verso sinistra, +1 = vola verso destra
unsigned long aereoUltimoMove = 0;
const unsigned long AEREO_INTERVALLO_MS = 25; // ogni quanto si sposta l'aereo (ms)
const int AEREO_VELOCITA_PX = 4;              // pixel per spostamento

int esplosioneX = 0;
int esplosioneY = 0;
unsigned long esplosioneInizio = 0;
const unsigned long ESPLOSIONE_DURATA = 450; // ms totali di animazione esplosione

// Limite di frame-rate per il disegno del minigioco (evita di ridisegnare troppo spesso)
unsigned long ultimoFrameM1 = 0;
const unsigned long FRAME_INTERVAL_M1 = 25;

void loopMinigioco1() {
  unsigned long ora = millis();
  if (ora - ultimoFrameM1 < FRAME_INTERVAL_M1) return;
  ultimoFrameM1 = ora;

  gestisciInputAereo();
  aggiornaAereo(ora);
  disegnaScenaAereo();
}

// Legge i pulsanti e fa partire un aereo sul fronte di discesa (pressione),
// solo se non c'è già un aereo in volo/esplosione e se non sono premuti entrambi
// insieme (quel caso è gestito dalla macchina a stati globale per cambiare minigioco).
void gestisciInputAereo() {
  static bool prevBtn1 = HIGH;
  static bool prevBtn2 = HIGH;

  bool btn1 = digitalRead(BTN1_PIN); // sinistro
  bool btn2 = digitalRead(BTN2_PIN); // destro
  bool entrambiPremuti = (btn1 == LOW && btn2 == LOW);

  if (!entrambiPremuti && statoAereo1 == AEREO_IDLE) {
    if (prevBtn1 == HIGH && btn1 == LOW) {
      avviaAereo(+1); // da sinistra, vola verso destra
    } else if (prevBtn2 == HIGH && btn2 == LOW) {
      avviaAereo(-1); // da destra, vola verso sinistra
    }
  }

  prevBtn1 = btn1;
  prevBtn2 = btn2;
}

// direzione: +1 = spawna a sinistra e vola verso destra
//            -1 = spawna a destra e vola verso sinistra
void avviaAereo(int direzione) {
  aereoDir = direzione;
  aereoX = (direzione == +1) ? -6 : 133; // parte appena fuori dal bordo schermo
  aereoY = random(14, 58);                // altezza random
  aereoUltimoMove = millis();
  statoAereo1 = AEREO_VOLA;
}

void avviaEsplosione(int x, int y) {
  esplosioneX = x;
  esplosioneY = y;
  esplosioneInizio = millis();
  statoAereo1 = AEREO_ESPLODE;
}

void aggiornaAereo(unsigned long ora) {
  if (statoAereo1 == AEREO_VOLA) {
    if (ora - aereoUltimoMove < AEREO_INTERVALLO_MS) return;
    aereoUltimoMove = ora;

    aereoX += aereoDir * AEREO_VELOCITA_PX;

    if (aereoDir == +1 && aereoX >= BUILDING_X - 2) {
      // schianto sul lato sinistro del palazzo
      avviaEsplosione(BUILDING_X, aereoY);
    } else if (aereoDir == -1 && aereoX <= BUILDING_X + BUILDING_W + 2) {
      // schianto sul lato destro del palazzo
      avviaEsplosione(BUILDING_X + BUILDING_W, aereoY);
    } else if (aereoX < -20 || aereoX > 148) {
      // sicurezza: se per qualche motivo non collide, evita che resti bloccato
      statoAereo1 = AEREO_IDLE;
    }
  } else if (statoAereo1 == AEREO_ESPLODE) {
    if (ora - esplosioneInizio >= ESPLOSIONE_DURATA) {
      statoAereo1 = AEREO_IDLE;
    }
  }
}

void disegnaScenaAereo() {
  display.clearDisplay();

  // Palazzo: rettangolo stretto e alto al centro
  display.fillRect(BUILDING_X, BUILDING_Y, BUILDING_W, BUILDING_H, SSD1306_WHITE);

  if (statoAereo1 == AEREO_VOLA) {
    disegnaAereo(aereoX, aereoY, aereoDir);
  } else if (statoAereo1 == AEREO_ESPLODE) {
    disegnaEsplosione(esplosioneX, esplosioneY, millis() - esplosioneInizio);
  }

  display.display();
}

// Disegna un piccolo aereo stilizzato che punta nella direzione di volo
void disegnaAereo(int x, int y, int dir) {
  if (dir > 0) {
    // punta verso destra
    display.drawFastHLine(x - 6, y, 6, SSD1306_WHITE);
    display.drawLine(x, y, x - 4, y - 3, SSD1306_WHITE);
    display.drawLine(x, y, x - 4, y + 3, SSD1306_WHITE);
  } else {
    // punta verso sinistra
    display.drawFastHLine(x, y, 6, SSD1306_WHITE);
    display.drawLine(x, y, x + 4, y - 3, SSD1306_WHITE);
    display.drawLine(x, y, x + 4, y + 3, SSD1306_WHITE);
  }
}

// Piccola esplosione a particelle che si allontanano dal punto di impatto
void disegnaEsplosione(int cx, int cy, unsigned long trascorso) {
  static const int8_t dir8[8][2] = {
    {1, 0}, {-1, 0}, {0, 1}, {0, -1},
    {1, 1}, {1, -1}, {-1, 1}, {-1, -1}
  };

  int raggio = 1 + (int)(trascorso / 60); // cresce nel tempo
  if (raggio > 9) raggio = 9;

  for (int i = 0; i < 8; i++) {
    int px = cx + dir8[i][0] * raggio;
    int py = cy + dir8[i][1] * raggio;
    if (px >= 0 && px < SCREEN_WIDTH && py >= 0 && py < SCREEN_HEIGHT) {
      display.drawPixel(px, py, SSD1306_WHITE);
    }
  }
}

// =========================================================
//   MINIGIOCO 2 - PENTAGON DIAL
// =========================================================
// Un pentagono regolare (punta verso l'alto) al centro dello schermo.
// - Tieni premuto il pulsante DESTRO (BTN2) -> ruota in senso orario.
// - Tieni premuto il pulsante SINISTRO (BTN1) -> ruota in senso antiorario.
// In apparenza è solo un'animazione, ma ogni giro completo (360°) in una
// direzione o nell'altra viene contato in silenzio (nessun numero a schermo).
// Questi contatori serviranno più avanti per gli easter egg stile "combinazione
// di cassaforte" (es. "gira N volte a destra, poi M volte a sinistra...").
// NB: i contatori NON vengono azzerati quando si cambia minigioco e si torna
// indietro: restano validi per tutta la sessione di accensione.

const int PENTAGON_CX = 64;   // centro orizzontale schermo
const int PENTAGON_CY = 36;   // leggermente sotto il centro verticale (lascia spazio al titolo iniziale)
const int PENTAGON_R = 22;    // raggio del pentagono
const float PENTAGON_VELOCITA_GRADI_SEC = 180.0; // velocità di rotazione (gradi al secondo)

float pentagonAngolo = 0;                 // angolo corrente di disegno (gradi, può crescere/scendere senza limiti)
// pentagonUltimoAggiornamento è dichiarata in cima al file (serve anche a resetMinigiochi())

// ---- Contatori nascosti (per gli easter egg futuri) ----
float pentagonRotazioneParziale = 0; // accumulo gradi dall'ultimo giro completo
int pentagonGiriOrario = 0;          // numero di giri completi orari fatti finora
int pentagonGiriAntiorario = 0;      // numero di giri completi antiorari fatti finora

// ---- EASTER EGG #1: 9 giri a sinistra di fila, poi 11 a destra di fila ----
// (streakSinistra, streakDestra, ultimoStreakSinistraPrimaDiDestra, easterEgg1Attivo
//  dichiarate in cima al file — vedi registraGiro() e controllaEasterEgg1() sotto)

void loopMinigioco2() {
  if (easterEgg1Attivo) {
    // Easter egg sbloccato: resta a schermo finché non si cambia minigioco
    mostraEasterEgg1();
    return;
  }

  unsigned long ora = millis();
  if (pentagonUltimoAggiornamento == 0) pentagonUltimoAggiornamento = ora;

  float dt = (ora - pentagonUltimoAggiornamento) / 1000.0;
  pentagonUltimoAggiornamento = ora;

  gestisciInputPentagono(dt);
  disegnaPentagono();
}

void gestisciInputPentagono(float dt) {
  bool btnSinistro = (digitalRead(BTN1_PIN) == LOW);
  bool btnDestro = (digitalRead(BTN2_PIN) == LOW);
  bool entrambiPremuti = (btnSinistro && btnDestro);

  if (entrambiPremuti) return; // gestito dalla macchina a stati globale (cambio minigioco)

  float delta = PENTAGON_VELOCITA_GRADI_SEC * dt;

  if (btnDestro) {
    ruotaPentagono(delta);       // orario
  } else if (btnSinistro) {
    ruotaPentagono(-delta);      // antiorario
  }
}

// Aggiorna l'angolo di disegno e i contatori nascosti dei giri completi
void ruotaPentagono(float delta) {
  pentagonAngolo += delta;
  pentagonRotazioneParziale += delta;

  while (pentagonRotazioneParziale >= 360.0) {
    pentagonRotazioneParziale -= 360.0;
    pentagonGiriOrario++;
    registraGiro(+1); // +1 = giro completo a destra (orario)
  }
  while (pentagonRotazioneParziale <= -360.0) {
    pentagonRotazioneParziale += 360.0;
    pentagonGiriAntiorario++;
    registraGiro(-1); // -1 = giro completo a sinistra (antiorario)
  }
}

// Aggiorna gli streak consecutivi (senza tetto) ogni volta che si completa un giro.
// Questa funzione è generica: qualunque easter egg futuro basato sul numero di
// giri consecutivi in una direzione può leggere streakSinistra/streakDestra da qui,
// aggiungendo il proprio controllo senza toccare questa logica di base.
void registraGiro(int direzione) {
  if (direzione == -1) {
    // giro a sinistra
    streakDestra = 0;       // la serie a destra (se c'era) si interrompe
    streakSinistra++;       // continua a salire, senza limiti
  } else {
    // giro a destra
    if (streakSinistra > 0 && streakDestra == 0) {
      // primo giro a destra dopo una serie a sinistra: memorizzo quanti erano stati
      ultimoStreakSinistraPrimaDiDestra = streakSinistra;
    }
    streakSinistra = 0;     // la serie a sinistra si interrompe
    streakDestra++;         // continua a salire, senza limiti
  }

  controllaEasterEgg1();
  // TODO (futuro): eventuali altri controlli per nuovi easter egg vanno qui,
  // leggendo streakSinistra / streakDestra / ultimoStreakSinistraPrimaDiDestra.
}

// EASTER EGG #1: esattamente 9 giri a sinistra di fila, seguiti da esattamente
// 11 giri a destra di fila. Si attiva nel preciso istante in cui il pattern si completa.
void controllaEasterEgg1() {
  if (ultimoStreakSinistraPrimaDiDestra == 1 && streakDestra == 1) {
    attivaEasterEgg1();
  }
}

// Attiva la schermata easter egg: resterà finché non si cambia minigioco
// (il reset di streak/contatori e di easterEgg1Attivo avviene in resetMinigiochi())
void attivaEasterEgg1() {
  easterEgg1Attivo = true;
}

void mostraEasterEgg1() {
  display.clearDisplay();
  // Bitmap 127x60 definita nel tab obamu.ino (stesso sketch, stessa scope):
  // const unsigned char obama_obamu[] PROGMEM
  display.drawBitmap(0, 2, obama_obamu, 127, 60, SSD1306_WHITE);
  display.display();
}

void disegnaPentagono() {
  display.clearDisplay();

  int vx[5], vy[5];
  for (int i = 0; i < 5; i++) {
    float gradi = -90 + i * 72 + pentagonAngolo; // -90 = punta verso l'alto
    float rad = gradi * PI / 180.0;
    vx[i] = PENTAGON_CX + (int)round(PENTAGON_R * cos(rad));
    vy[i] = PENTAGON_CY + (int)round(PENTAGON_R * sin(rad));
  }

  for (int i = 0; i < 5; i++) {
    int successivo = (i + 1) % 5;
    display.drawLine(vx[i], vy[i], vx[successivo], vy[successivo], SSD1306_WHITE);
  }

  display.display();
}

void loopMinigioco3() {
  // TODO: logica minigioco 3
}

void loopMinigioco4() {
  // TODO: logica minigioco 4
}
