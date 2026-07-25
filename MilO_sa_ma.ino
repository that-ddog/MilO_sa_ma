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
// Logo di apertura (128x64), definito nel tab "uiramado.ino"
extern const unsigned char My_bitmap_uiramado[];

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
int streakSinistra = 0;                    // giri consecutivi completati a sinistra, persistono
int streakDestra = 0;                      // giri consecutivi completati a destra, persistono
// "Eleggibilità" per il reset intelligente: un contatore si azzera solo se, dopo
// almeno un giro pieno nella direzione opposta, si ritorna nella direzione originale
// per almeno 1/5 di giro (72°) — un piccolo "ripensamento" non cancella la memoria.
bool destraCompletataDopoSinistra = false; // almeno un giro pieno a destra dopo l'ultimo a sinistra
bool sinistraCompletataDopoDestra = false; // almeno un giro pieno a sinistra dopo l'ultimo a destra
float progressoResetSinistra = 0;          // gradi accumulati a sinistra, verso la soglia di reset
float progressoResetDestra = 0;            // gradi accumulati a destra, verso la soglia di reset
bool easterEgg1Attivo = false;
bool easterEgg2Attivo = false;
bool easterEgg3Attivo = false;

// =========================================================
//                      SETUP
// =========================================================
// Invia il framebuffer allo schermo, tenendo SEMPRE vuota l'ultima riga di pixel
// (y = SCREEN_HEIGHT-1). Alcuni moduli OLED SSD1306 mostrano ogni tanto quella riga
// "spostata" in cima allo schermo per un glitch del controller: lasciandola sempre
// nera, se il glitch capita non si vede comunque nulla di sbagliato.
void mostraSchermo() {
  display.drawFastHLine(0, SCREEN_HEIGHT - 1, SCREEN_WIDTH, SSD1306_BLACK);
  display.display();
}

// =========================================================
//   SEQUENZA DI APERTURA (una tantum, all'accensione)
// =========================================================
// 1) Il logo appare fermo, nella sua posizione nativa, per 3s
// 2) Scivola verso destra in 2s (fino al massimo spostamento possibile senza
//    tagliare il disegno: il contenuto reale del logo arriva fino a x=110 su
//    128, quindi si può spostare al massimo di 17px senza perdere pixel)
// 3) Nello spazio liberato a sinistra compare "uiramado" / "productions" su
//    due righe, lettera per lettera, una ogni 250ms
// 4) Resta ferma così per 2s
// 5) Schermo nero, poi "MilO sa, ma.." centrata (schermata già esistente)
void animazioneAvvio() {
  const int LOGO_W = 128;
  const int LOGO_H = 64;
  const int LOGO_SHIFT_FINALE = 17; // px — il massimo senza tagliare il disegno

  // 1) Logo fermo, posizione nativa, 3 secondi
  display.clearDisplay();
  display.drawBitmap(0, 0, My_bitmap_uiramado, LOGO_W, LOGO_H, SSD1306_WHITE);
  mostraSchermo();
  delay(3000);

  // 2) Scivola a destra in 2 secondi
  const unsigned long DURATA_SCORRIMENTO = 2000;
  const unsigned long PASSO_MS = 40;
  unsigned long inizioScorrimento = millis();
  while (true) {
    unsigned long trascorso = millis() - inizioScorrimento;
    if (trascorso > DURATA_SCORRIMENTO) trascorso = DURATA_SCORRIMENTO;
    float progresso = (float)trascorso / DURATA_SCORRIMENTO;
    int x = (int)round(progresso * LOGO_SHIFT_FINALE);

    display.clearDisplay();
    display.drawBitmap(x, 0, My_bitmap_uiramado, LOGO_W, LOGO_H, SSD1306_WHITE);
    mostraSchermo();

    if (trascorso >= DURATA_SCORRIMENTO) break;
    delay(PASSO_MS);
  }

  // 3) "uiramado" / "productions" rivelate lettera per lettera (una ogni 250ms)
  const char* riga1 = "uiramado";
  const char* riga2 = "productions";
  const unsigned long INTERVALLO_LETTERA = 250;
  int lunghezzaTotale = (int)strlen(riga1) + (int)strlen(riga2);

  const int AVANZAMENTO_RIGA1 = 6; // spaziatura normale (default per setTextSize(1))
  const int AVANZAMENTO_RIGA2 = 5; // più stretta: non esiste una taglia di testo sotto 1,
                                    // quindi "productions" appare più piccola/compatta così

  for (int i = 0; i <= lunghezzaTotale; i++) {
    display.clearDisplay();
    display.drawBitmap(LOGO_SHIFT_FINALE, 0, My_bitmap_uiramado, LOGO_W, LOGO_H, SSD1306_WHITE);

    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);

    int mostrateRiga1 = i;
    if (mostrateRiga1 > (int)strlen(riga1)) mostrateRiga1 = (int)strlen(riga1);
    int mostrateRiga2 = i - (int)strlen(riga1);
    if (mostrateRiga2 < 0) mostrateRiga2 = 0;
    if (mostrateRiga2 > (int)strlen(riga2)) mostrateRiga2 = (int)strlen(riga2);

    int cx1 = 2;
    for (int c = 0; c < mostrateRiga1; c++) {
      display.setCursor(cx1, 22);
      display.write(riga1[c]);
      cx1 += AVANZAMENTO_RIGA1;
    }

    int cx2 = 2;
    for (int c = 0; c < mostrateRiga2; c++) {
      display.setCursor(cx2, 34);
      display.write(riga2[c]);
      cx2 += AVANZAMENTO_RIGA2;
    }

    mostraSchermo();
    delay(INTERVALLO_LETTERA);
  }

  // 4) Resta ferma così per 2 secondi
  delay(2000);

  // 5) Schermo nero, poi "MilO sa, ma.." centrata
  display.clearDisplay();
  mostraSchermo();
  delay(300);

  display.clearDisplay();
  display.setTextSize(1);
  const char* titoloFinale = "MilO sa, ma..";
  int larghezzaTitolo = 6 * (int)strlen(titoloFinale);
  display.setCursor((SCREEN_WIDTH - larghezzaTitolo) / 2, (SCREEN_HEIGHT - 8) / 2);
  display.print(titoloFinale);
  mostraSchermo();
  delay(5000);
}

void setup() {
  Serial.begin(115200);

  pinMode(BTN1_PIN, INPUT_PULLUP);
  pinMode(BTN2_PIN, INPUT_PULLUP);

  if (!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println(F("Errore inizializzazione OLED"));
    while (true) { delay(1000); }
  }

  animazioneAvvio();

  resetMinigiochi(); // inizializza lo stato di tutti i minigiochi (es. primo bersaglio di Bush Hunt)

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
// Nomi mostrati a schermo per ogni minigioco, già divisi in due righe
// (modifica pure qui quando li rinomini — ogni titolo controlla esattamente
// dove va il taglio, utile per nomi di più di due parole tipo "HOW MANY PLANES?")
const char* nomiMinigiochiRiga1[NUM_MINIGIOCHI] = {
  "HOW MANY",
  "PENTAGON",
  "BUSH",
  "PATTO"
};
const char* nomiMinigiochiRiga2[NUM_MINIGIOCHI] = {
  "PLANES?",
  "DIAL",
  "HUNT",
  "SLITHERICH"
};

void mostraTitoloMinigioco(StatoGioco stato) {
  display.clearDisplay();

  const char* riga1 = nomiMinigiochiRiga1[(int)stato];
  const char* riga2 = nomiMinigiochiRiga2[(int)stato];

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
  mostraSchermo();
}

// =========================================================
//   MINIGIOCO 1 - HOW MANY PLANES?
// =========================================================
// Due palazzi stretti e alti, uno a sinistra e uno a destra (uguali per ora).
// - Pulsante SINISTRO (BTN1) -> un aereo parte da sinistra, altezza random,
//   vola verso destra e si schianta contro il palazzo di sinistra.
// - Pulsante DESTRO (BTN2)   -> un aereo parte da destra, altezza random,
//   vola verso sinistra e si schianta contro il palazzo di destra.
// I palazzi si danneggiano ad ogni impatto (7 righe erose intorno al punto colpito:
// le 3 centrali di più, le 2 sopra e le 2 sotto di meno). Quando in un punto lo
// spessore scende troppo, il palazzo crolla con un'animazione di ~4s (durante la
// quale non si possono lanciare aerei) e lascia macerie fumanti al suo posto.
// Dopo l'impatto: piccola esplosione a particelle, poi l'aereo sparisce.

// ---- Geometria dei palazzi (due, uguali per ora) ----
const int BUILDING_LEFT_X = 44;   // bordo sinistro del palazzo di sinistra
const int BUILDING_RIGHT_X = 74;  // bordo sinistro del palazzo di destra
const int BUILDING_Y = 14;        // bordo superiore di entrambi i palazzi
const int BUILDING_W = 10;        // larghezza (uguale per entrambi, anche a piena integrità)
const int BUILDING_H = 50;        // altezza (arriva fino in fondo allo schermo, 14+50=64)

// ---- Pavimento ----
// Riga orizzontale spessa 2px. Tenuta staccata dall'ultima riga di pixel dello
// schermo (SCREEN_HEIGHT-1), che mostraSchermo() svuota sempre per il glitch
// occasionale del controller OLED.
const int FLOOR_Y = 61;
const int FLOOR_H = 2;

// ---- Sistema di danno strutturale ----
// Ogni palazzo ha uno "spessore" per ciascuna riga di pixel (0..BUILDING_W).
// Un impatto d'aereo erode le 7 righe intorno al punto colpito (come l'altezza
// dell'aereo): le 3 centrali perdono 2px di spessore, le 2 sopra e le 2 sotto
// ne perdono 1. Se una riga qualsiasi scende sotto SPESSORE_CROLLO, il palazzo crolla.
const int NUM_PALAZZI = 2;              // 0 = sinistro, 1 = destro
const int SPESSORE_INIZIALE = BUILDING_W;
const int SPESSORE_CROLLO = 5;
const unsigned long CROLLO_DURATA = 4000; // ms dell'animazione di caduta

// ---- Antenna sul palazzo destro ----
// Semplice linea verticale sopra il tetto, elemento a parte e molto fragile:
// se viene colpita da un aereo (qualsiasi direzione), si abbatte con un effetto
// "serpentifero" invece della normale esplosione, e conta come un colpo preso
// dal palazzo destro. Non influisce sullo spessore/crollo del palazzo. Se invece
// crolla tutto il palazzo senza che l'antenna sia mai stata colpita, cade intatta
// insieme a lui (viene semplicemente disegnata assieme durante l'animazione).
const int ANTENNA_H = 10;
const int ANTENNA_X = BUILDING_RIGHT_X + BUILDING_W / 2;
bool antennaAbbattuta = false;

enum StatoPalazzo { PALAZZO_INTATTO, PALAZZO_CROLLO, PALAZZO_MACERIE };
StatoPalazzo statoPalazzo[NUM_PALAZZI] = { PALAZZO_INTATTO, PALAZZO_INTATTO };
int spessorePalazzo[NUM_PALAZZI][BUILDING_H];
unsigned long crolloInizio[NUM_PALAZZI] = { 0, 0 };

// Contatore nascosto (nessuna scritta a schermo durante il gioco): quanti aerei
// ha "preso" ciascun palazzo in totale, incluso quando ormai è già crollato.
int contaAereiPalazzo[NUM_PALAZZI] = { 0, 0 };

// Quando ENTRAMBI i palazzi sono diventati macerie, qui viene salvato l'istante
// esatto (millis) in cui è finita l'animazione di crollo del secondo dei due.
// Da quel momento, disegnaScenaAereo() calcola in tempo reale la sequenza di
// rivelazione del conteggio finale (titolo, poi i due numeri che salgono).
unsigned long secondoCrolloFine = 0;

// Ripristina entrambi i palazzi a piena integrità (chiamata da resetMinigiochi())
void iniziaPalazzi() {
  for (int i = 0; i < NUM_PALAZZI; i++) {
    statoPalazzo[i] = PALAZZO_INTATTO;
    crolloInizio[i] = 0;
    contaAereiPalazzo[i] = 0;
    for (int r = 0; r < BUILDING_H; r++) {
      spessorePalazzo[i][r] = SPESSORE_INIZIALE;
    }
  }
  secondoCrolloFine = 0;
  antennaAbbattuta = false;
}

// ---- Stato interno dell'aereo ----
enum StatoAereo { AEREO_IDLE, AEREO_VOLA, AEREO_ESPLODE };
StatoAereo statoAereo1 = AEREO_IDLE;

// Chiamata dalla macchina a stati globale ogni volta che si cambia minigioco:
// resetta l'aereo così non resta a metà volo se si torna su questo minigioco.
void resetMinigiochi() {
  statoAereo1 = AEREO_IDLE;
  iniziaPalazzi(); // entrambi i palazzi tornano intatti ad ogni cambio minigioco

  // Non azzeriamo i contatori dei giri del pentagono (pentagonGiriOrario/Antiorario):
  // devono restare validi per tutta la sessione, servono per gli easter egg futuri.
  // Azzeriamo solo il riferimento del tempo, per evitare un salto di rotazione
  // dovuto al tempo passato su un altro minigioco.
  pentagonUltimoAggiornamento = 0;

  // Easter egg: ad ogni cambio di minigioco si azzera la combo e si nascondono
  // le immagini, così tornando su Pentagon Dial si può ritentare da capo.
  streakSinistra = 0;
  streakDestra = 0;
  destraCompletataDopoSinistra = false;
  sinistraCompletataDopoDestra = false;
  progressoResetSinistra = 0;
  progressoResetDestra = 0;
  easterEgg1Attivo = false;
  easterEgg2Attivo = false;
  easterEgg3Attivo = false;

  // Bush Hunt: ad ogni cambio di minigioco (sia entrando che uscendo) parte
  // una nuova ricerca con un nuovo cespuglio bersaglio scelto a caso.
  iniziaNuovaCacciaCespugli();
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
  aggiornaCrolli(ora);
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

  bool crolloInCorso = (statoPalazzo[0] == PALAZZO_CROLLO || statoPalazzo[1] == PALAZZO_CROLLO);

  if (!entrambiPremuti && statoAereo1 == AEREO_IDLE && !crolloInCorso) {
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
  aereoY = sceglieAltezzaAereo();
  aereoUltimoMove = millis();
  statoAereo1 = AEREO_VOLA;
}

// Sceglie un'altezza casuale per il nuovo aereo. La fascia dell'antenna (dove un
// aereo potrebbe colpirla) è esclusa finché il palazzo sinistro è ancora in piedi:
// l'antenna diventa "raggiungibile" solo dopo che quella torre è crollata.
int sceglieAltezzaAereo() {
  bool torreSinistraCrollata = (statoPalazzo[0] != PALAZZO_INTATTO);
  int y;
  do {
    y = random(2, 55); // range leggermente ristretto per il nuovo pavimento
  } while (!torreSinistraCrollata && y >= (BUILDING_Y - ANTENNA_H) && y < BUILDING_Y);
  return y;
}

enum TipoEsplosione { ESPLOSIONE_NORMALE, ESPLOSIONE_SERPENTINA };
TipoEsplosione tipoEsplosioneCorrente = ESPLOSIONE_NORMALE;

void avviaEsplosione(int x, int y) {
  esplosioneX = x;
  esplosioneY = y;
  esplosioneInizio = millis();
  tipoEsplosioneCorrente = ESPLOSIONE_NORMALE;
  statoAereo1 = AEREO_ESPLODE;
}

// Antenna colpita: effetto "serpentifero" invece della normale esplosione.
// Non danneggia il palazzo (l'antenna è un elemento a parte) ma conta comunque
// come un colpo preso dal palazzo destro.
void avviaEsplosioneAntenna(int x, int y) {
  esplosioneX = x;
  esplosioneY = y;
  esplosioneInizio = millis();
  tipoEsplosioneCorrente = ESPLOSIONE_SERPENTINA;
  statoAereo1 = AEREO_ESPLODE;
}

void aggiornaAereo(unsigned long ora) {
  if (statoAereo1 == AEREO_VOLA) {
    if (ora - aereoUltimoMove < AEREO_INTERVALLO_MS) return;
    aereoUltimoMove = ora;

    aereoX += aereoDir * AEREO_VELOCITA_PX;

    if (aereoY < BUILDING_Y) {
      // Vola sopra il tetto dei palazzi: nessuna collisione con gli edifici.
      // Unica eccezione: l'antenna sul palazzo destro, che sporge in alto.
      if (!antennaAbbattuta && aereoY >= BUILDING_Y - ANTENNA_H) {
        bool raggiungeAntenna = (aereoDir == +1 && aereoX >= ANTENNA_X - 2) ||
                                 (aereoDir == -1 && aereoX <= ANTENNA_X + 2);
        if (raggiungeAntenna) {
          antennaAbbattuta = true;
          contaAereiPalazzo[1]++; // conta come un colpo preso dal palazzo destro
          avviaEsplosioneAntenna(ANTENNA_X, BUILDING_Y - ANTENNA_H / 2);
        }
      }
      if (statoAereo1 == AEREO_VOLA && (aereoX < -20 || aereoX > 148)) {
        statoAereo1 = AEREO_IDLE; // sorvolato tutto: esce di scena senza colpire nulla
      }
    } else if (aereoDir == +1) {
      // arriva da sinistra: colpisce il palazzo sinistro se è ancora in piedi,
      // altrimenti attraversa il suo spazio aereo e colpisce quello destro
      if (statoPalazzo[0] == PALAZZO_INTATTO && aereoX >= BUILDING_LEFT_X - 2) {
        danneggiaPalazzo(0, aereoY);
        avviaEsplosione(BUILDING_LEFT_X, aereoY);
        contaAereiPalazzo[0]++;
      } else if (statoPalazzo[0] != PALAZZO_INTATTO && statoPalazzo[1] == PALAZZO_INTATTO
                 && aereoX >= BUILDING_RIGHT_X - 2) {
        danneggiaPalazzo(1, aereoY);
        avviaEsplosione(BUILDING_RIGHT_X, aereoY);
        contaAereiPalazzo[1]++;
      } else if (aereoX < -20 || aereoX > 148) {
        statoAereo1 = AEREO_IDLE; // nessun palazzo in piedi da colpire: vola via
      }
    } else if (aereoDir == -1) {
      // arriva da destra: colpisce il palazzo destro se è ancora in piedi,
      // altrimenti attraversa il suo spazio aereo e colpisce quello sinistro
      if (statoPalazzo[1] == PALAZZO_INTATTO && aereoX <= BUILDING_RIGHT_X + BUILDING_W + 2) {
        danneggiaPalazzo(1, aereoY);
        avviaEsplosione(BUILDING_RIGHT_X + BUILDING_W, aereoY);
        contaAereiPalazzo[1]++;
      } else if (statoPalazzo[1] != PALAZZO_INTATTO && statoPalazzo[0] == PALAZZO_INTATTO
                 && aereoX <= BUILDING_LEFT_X + BUILDING_W + 2) {
        danneggiaPalazzo(0, aereoY);
        avviaEsplosione(BUILDING_LEFT_X + BUILDING_W, aereoY);
        contaAereiPalazzo[0]++;
      } else if (aereoX < -20 || aereoX > 148) {
        statoAereo1 = AEREO_IDLE; // nessun palazzo in piedi da colpire: vola via
      }
    }
  } else if (statoAereo1 == AEREO_ESPLODE) {
    if (ora - esplosioneInizio >= ESPLOSIONE_DURATA) {
      statoAereo1 = AEREO_IDLE;
    }
  }
}

// Erode le 7 righe intorno al punto d'impatto: le 3 centrali -2px, le 2 sopra
// e le 2 sotto -1px. Se un palazzo è già in crollo/macerie, l'impatto è ininfluente
// (l'aereo esplode comunque per l'effetto visivo, ma niente ulteriore danno strutturale).
void danneggiaPalazzo(int indice, int yImpatto) {
  if (statoPalazzo[indice] != PALAZZO_INTATTO) return;

  int rigaCentro = yImpatto - BUILDING_Y;
  for (int dr = -3; dr <= 3; dr++) {
    int riga = rigaCentro + dr;
    if (riga < 0 || riga >= BUILDING_H) continue;
    int danno = (dr >= -1 && dr <= 1) ? 2 : 1; // 3 righe centrali = 2px, 4 esterne = 1px
    spessorePalazzo[indice][riga] -= danno;
    if (spessorePalazzo[indice][riga] < 0) spessorePalazzo[indice][riga] = 0;
  }

  for (int r = 0; r < BUILDING_H; r++) {
    if (spessorePalazzo[indice][r] < SPESSORE_CROLLO) {
      avviaCrolloPalazzo(indice);
      break;
    }
  }
}

void avviaCrolloPalazzo(int indice) {
  statoPalazzo[indice] = PALAZZO_CROLLO;
  crolloInizio[indice] = millis();
}

// Fa avanzare l'animazione di crollo: dopo CROLLO_DURATA il palazzo diventa macerie.
// Quando ENTRAMBI sono ormai macerie, registro l'istante: da lì in poi
// disegnaScenaAereo() calcola in tempo reale la sequenza del conteggio finale.
void aggiornaCrolli(unsigned long ora) {
  for (int i = 0; i < NUM_PALAZZI; i++) {
    if (statoPalazzo[i] == PALAZZO_CROLLO && (ora - crolloInizio[i] >= CROLLO_DURATA)) {
      statoPalazzo[i] = PALAZZO_MACERIE;
      if (statoPalazzo[0] == PALAZZO_MACERIE && statoPalazzo[1] == PALAZZO_MACERIE) {
        secondoCrolloFine = ora; // questo è l'istante in cui il SECONDO dei due finisce
      }
    }
  }
}

void disegnaScenaAereo() {
  display.clearDisplay();

  // Pavimento: riga spessa 2px. Tenuta staccata dall'ultima riga di pixel
  // (quella sempre svuotata da mostraSchermo() per il glitch dello schermo).
  display.fillRect(0, FLOOR_Y, SCREEN_WIDTH, FLOOR_H, SSD1306_WHITE);

  disegnaPalazzo(0, BUILDING_LEFT_X);
  disegnaPalazzo(1, BUILDING_RIGHT_X);

  if (statoAereo1 == AEREO_VOLA) {
    disegnaAereo(aereoX, aereoY, aereoDir);
  } else if (statoAereo1 == AEREO_ESPLODE) {
    if (tipoEsplosioneCorrente == ESPLOSIONE_SERPENTINA) {
      disegnaEsplosioneSerpentina(esplosioneX, esplosioneY, millis() - esplosioneInizio);
    } else {
      disegnaEsplosione(esplosioneX, esplosioneY, millis() - esplosioneInizio);
    }
  }

  if (secondoCrolloFine != 0) {
    disegnaConteggioFinaleOverlay(millis() - secondoCrolloFine);
  }

  mostraSchermo();
}

void disegnaPalazzo(int indice, int xBase) {
  if (statoPalazzo[indice] == PALAZZO_INTATTO) {
    // Ogni riga disegnata con la sua larghezza residua, centrata: il danno
    // "scava" il profilo invece di essere un blocco pieno indistruttibile
    for (int r = 0; r < BUILDING_H; r++) {
      int spessore = spessorePalazzo[indice][r];
      if (spessore <= 0) continue;
      int xStart = xBase + (BUILDING_W - spessore) / 2;
      display.drawFastHLine(xStart, BUILDING_Y + r, spessore, SSD1306_WHITE);
    }
    if (indice == 1 && !antennaAbbattuta) {
      display.drawFastVLine(ANTENNA_X, BUILDING_Y - ANTENNA_H, ANTENNA_H, SSD1306_WHITE);
    }
  } else if (statoPalazzo[indice] == PALAZZO_CROLLO) {
    disegnaPalazzoInCrollo(indice, xBase);
  } else {
    disegnaMacerie(indice, xBase);
  }
}

// Il palazzo (con tutto il suo profilo danneggiato) scivola verso il basso finché
// non esce completamente dallo schermo, emettendo qualche particella di fumo
void disegnaPalazzoInCrollo(int indice, int xBase) {
  unsigned long trascorso = millis() - crolloInizio[indice];
  float progresso = (float)trascorso / CROLLO_DURATA;
  if (progresso > 1.0) progresso = 1.0;
  int discesa = (int)(progresso * (BUILDING_H + 14)); // abbastanza da uscire del tutto dallo schermo

  for (int r = 0; r < BUILDING_H; r++) {
    int spessore = spessorePalazzo[indice][r];
    if (spessore <= 0) continue;
    int y = BUILDING_Y + r + discesa;
    if (y < 0 || y >= SCREEN_HEIGHT) continue;
    int xStart = xBase + (BUILDING_W - spessore) / 2;
    display.drawFastHLine(xStart, y, spessore, SSD1306_WHITE);
  }

  if (indice == 1 && !antennaAbbattuta) {
    // L'antenna non è mai stata colpita: cade intatta insieme al palazzo
    int antennaY = BUILDING_Y - ANTENNA_H + discesa;
    display.drawFastVLine(ANTENNA_X, antennaY, ANTENNA_H, SSD1306_WHITE);
  }

  disegnaFumoCrollo(xBase + BUILDING_W / 2, BUILDING_Y + discesa, trascorso);
}

// Poche particelle che salgono dal bordo superiore del palazzo mentre cade,
// con un piccolo sfasamento temporale l'una dall'altra
void disegnaFumoCrollo(int cx, int cyTop, unsigned long trascorso) {
  for (int i = 0; i < 4; i++) {
    unsigned long fase = (trascorso + i * 400UL) % 900UL;
    int py = cyTop - (int)(fase / 15);
    int px = cx + (int)(sin((trascorso + i * 90) / 200.0) * 4) + (i - 2) * 3;
    if (px >= 0 && px < SCREEN_WIDTH && py >= 0 && py < SCREEN_HEIGHT) {
      display.drawPixel(px, py, SSD1306_WHITE);
    }
  }
}

// Cumulo di macerie fermo in basso, con un filo di fumo lento e continuo
void disegnaMacerie(int indice, int xBase) {
  int baseY = SCREEN_HEIGHT - 2; // un pixel sopra l'ultima riga (che resta sempre vuota)
  for (int j = 0; j < 5; j++) {
    int larghezza = 3 + (j % 3);
    int xStart = xBase + j * 2 - 3;
    int y = baseY - (j % 2) * 2;
    display.drawFastHLine(xStart, y, larghezza, SSD1306_WHITE);
  }

  disegnaFumoMacerie(xBase + BUILDING_W / 2, baseY - 3, millis());
}

void disegnaFumoMacerie(int cx, int cyTop, unsigned long ora) {
  for (int i = 0; i < 2; i++) {
    unsigned long fase = (ora + i * 700UL) % 1600UL; // ciclo lento, continua all'infinito
    int py = cyTop - (int)(fase / 25);
    int px = cx + (int)(sin((ora + i * 150) / 300.0) * 3);
    if (px >= 0 && px < SCREEN_WIDTH && py >= 0 && py < SCREEN_HEIGHT) {
      display.drawPixel(px, py, SSD1306_WHITE);
    }
  }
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

// Effetto "serpentifero": 5 striscioline ondulate che si allungano dal centro
// verso l'esterno, ruotando lentamente nel tempo — molto diverso dalla normale
// esplosione a particelle, pensato per gli "Easter egg completi" del progetto
// (ogni minigioco ne avrà uno, colpito nel modo giusto dà questo stesso effetto).
void disegnaEsplosioneSerpentina(int cx, int cy, unsigned long trascorso) {
  int lunghezza = 2 + (int)(trascorso / 30);
  if (lunghezza > 18) lunghezza = 18;

  for (int s = 0; s < 5; s++) {
    float angoloBase = s * 72.0 * PI / 180.0 + (trascorso / 300.0); // ruota piano nel tempo
    float dx = cos(angoloBase);
    float dy = sin(angoloBase);
    float px = -dy; // direzione perpendicolare, per l'ondulazione
    float py = dx;

    for (int t = 2; t <= lunghezza; t += 2) {
      float onda = sin(t * 0.9 + s * 1.3) * 2.5;
      int x = cx + (int)round(dx * t + px * onda);
      int y = cy + (int)round(dy * t + py * onda);
      if (x >= 0 && x < SCREEN_WIDTH && y >= 0 && y < SCREEN_HEIGHT) {
        display.drawPixel(x, y, SSD1306_WHITE);
      }
    }
  }

  if (trascorso < 100) {
    display.fillCircle(cx, cy, 3, SSD1306_WHITE); // piccolo lampo iniziale
  }
}

// Schermata finale: "planes:" in alto al centro, poi i due conteggi (sinistro e
// destro) affiancati a metà altezza schermo. Resta così finché non si cambia minigioco.
// Overlay del conteggio finale, disegnato SOPRA la scena normale (palazzi ormai
// macerie fumanti). Sequenza temporale a partire da "secondoCrolloFine":
//  - a 3s compare la scritta "planes:"
//  - a 4s parte il conteggio del palazzo 1, +1 ogni 250ms fino al totale vero
//  - appena il palazzo 1 ha finito, parte subito il conteggio del palazzo 2 (stesso ritmo)
// Le posizioni dei numeri restano fisse fin dall'inizio (calcolate sulla larghezza
// finale), così non "saltano" quando il secondo numero compare.
void disegnaConteggioFinaleOverlay(unsigned long trascorso) {
  if (trascorso >= 3000) {
    display.setTextSize(1);
    const char* titolo = "planes:";
    int larghezzaTitolo = 6 * (int)strlen(titolo);
    display.setCursor((SCREEN_WIDTH - larghezzaTitolo) / 2, 2);
    display.print(titolo);
  }

  const unsigned long INTERVALLO_CONTEGGIO = 250; // ms tra un numero e il successivo
  const unsigned long INIZIO_PALAZZO1 = 4000;      // ms dopo secondoCrolloFine

  // Larghezze calcolate sui valori finali, per tenere ferma la posizione dei numeri
  char bufSxFinale[6];
  char bufDxFinale[6];
  snprintf(bufSxFinale, sizeof(bufSxFinale), "%d", contaAereiPalazzo[0]);
  snprintf(bufDxFinale, sizeof(bufDxFinale), "%d", contaAereiPalazzo[1]);

  int larghezzaSx = 12 * (int)strlen(bufSxFinale);
  int larghezzaDx = 12 * (int)strlen(bufDxFinale);
  int spazioTraNumeri = 20;
  int larghezzaTotale = larghezzaSx + spazioTraNumeri + larghezzaDx;
  int xSx = (SCREEN_WIDTH - larghezzaTotale) / 2;
  int xDx = xSx + larghezzaSx + spazioTraNumeri;
  int y = 24;

  int valorePalazzo1 = -1; // -1 = non ancora visibile
  if (trascorso >= INIZIO_PALAZZO1) {
    unsigned long t1 = trascorso - INIZIO_PALAZZO1;
    valorePalazzo1 = (int)(t1 / INTERVALLO_CONTEGGIO);
    if (valorePalazzo1 > contaAereiPalazzo[0]) valorePalazzo1 = contaAereiPalazzo[0];
  }

  unsigned long inizioPalazzo2 = INIZIO_PALAZZO1 + (unsigned long)contaAereiPalazzo[0] * INTERVALLO_CONTEGGIO;
  int valorePalazzo2 = -1;
  if (trascorso >= inizioPalazzo2) {
    unsigned long t2 = trascorso - inizioPalazzo2;
    valorePalazzo2 = (int)(t2 / INTERVALLO_CONTEGGIO);
    if (valorePalazzo2 > contaAereiPalazzo[1]) valorePalazzo2 = contaAereiPalazzo[1];
  }

  display.setTextSize(2);
  if (valorePalazzo1 >= 0) {
    char buf[6];
    snprintf(buf, sizeof(buf), "%d", valorePalazzo1);
    display.setCursor(xSx, y);
    display.print(buf);
  }
  if (valorePalazzo2 >= 0) {
    char buf[6];
    snprintf(buf, sizeof(buf), "%d", valorePalazzo2);
    display.setCursor(xDx, y);
    display.print(buf);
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
const int PENTAGON_SPESSORE = 10; // spessore del contorno in pixel
const float PENTAGON_VELOCITA_GRADI_SEC = 270.0; // velocità di rotazione (gradi al secondo) — +50%

float pentagonAngolo = 0;                 // angolo corrente di disegno (gradi, può crescere/scendere senza limiti)
// pentagonUltimoAggiornamento è dichiarata in cima al file (serve anche a resetMinigiochi())

// ---- Contatori nascosti (per gli easter egg futuri) ----
float pentagonRotazioneParziale = 0; // accumulo gradi dall'ultimo giro completo
int pentagonGiriOrario = 0;          // numero di giri completi orari fatti finora
int pentagonGiriAntiorario = 0;      // numero di giri completi antiorari fatti finora

// ---- EASTER EGG #1: streakSinistra e streakDestra raggiungono i valori richiesti ----
// (streakSinistra, streakDestra, destraCompletataDopoSinistra, sinistraCompletataDopoDestra,
//  progressoResetSinistra/Destra, easterEgg1Attivo dichiarate in cima al file —
//  vedi registraGiro(), aggiornaMemoriaStreak() e controllaEasterEgg1() sotto)

void loopMinigioco2() {
  if (easterEgg1Attivo) {
    // Easter egg sbloccato: resta a schermo finché non si cambia minigioco
    mostraEasterEgg1();
    return;
  }
  if (easterEgg2Attivo) {
    mostraEasterEgg2();
    return;
  }
  if (easterEgg3Attivo) {
    mostraEasterEgg3();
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

  aggiornaMemoriaStreak(delta); // logica di reset "intelligente", grado per grado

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

// Logica di reset intelligente dei contatori streak, valutata ad ogni frame
// (non solo ai giri completi): un contatore si azzera solo se, dopo aver fatto
// almeno un giro pieno nella direzione opposta, si torna nella direzione originale
// per almeno 1/5 di giro (72°) di fila. Girare avanti e indietro un pochino non
// cancella mai la memoria del contatore.
const float SOGLIA_RESET_STREAK_GRADI = 72.0; // 1/5 di giro (360/5)

void aggiornaMemoriaStreak(float delta) {
  if (delta < 0) {
    // movimento a sinistra
    progressoResetDestra = 0; // muoversi a sinistra interrompe l'accumulo per il reset di destra
    if (destraCompletataDopoSinistra) {
      progressoResetSinistra += -delta;
      if (progressoResetSinistra >= SOGLIA_RESET_STREAK_GRADI) {
        streakSinistra = 0;
        destraCompletataDopoSinistra = false;
        progressoResetSinistra = 0;
      }
    }
  } else if (delta > 0) {
    // movimento a destra
    progressoResetSinistra = 0; // muoversi a destra interrompe l'accumulo per il reset di sinistra
    if (sinistraCompletataDopoDestra) {
      progressoResetDestra += delta;
      if (progressoResetDestra >= SOGLIA_RESET_STREAK_GRADI) {
        streakDestra = 0;
        sinistraCompletataDopoDestra = false;
        progressoResetDestra = 0;
      }
    }
  }
}

// Aggiorna gli streak consecutivi (senza tetto, persistono anche mentre si gira
// nell'altra direzione) ogni volta che si completa un giro pieno. Questa funzione
// è generica: qualunque easter egg futuro basato sul numero di giri in una
// direzione può leggere streakSinistra/streakDestra da qui, aggiungendo il
// proprio controllo senza toccare questa logica di base.
void registraGiro(int direzione) {
  if (direzione == -1) {
    // giro pieno a sinistra completato
    streakSinistra++;
    sinistraCompletataDopoDestra = true;   // arma l'eleggibilità di reset per streakDestra
    destraCompletataDopoSinistra = false;  // ricomincia il conteggio "eleggibilità" per streakSinistra
    progressoResetSinistra = 0;
  } else {
    // giro pieno a destra completato
    streakDestra++;
    destraCompletataDopoSinistra = true;   // arma l'eleggibilità di reset per streakSinistra
    sinistraCompletataDopoDestra = false;  // ricomincia il conteggio "eleggibilità" per streakDestra
    progressoResetDestra = 0;
  }

  controllaEasterEgg1();
  controllaEasterEgg2();
  controllaEasterEgg3();
  // TODO (futuro): eventuali altri controlli per nuovi easter egg vanno qui,
  // leggendo streakSinistra / streakDestra (ora persistenti tra una direzione e l'altra).
}

// EASTER EGG #1: si attiva con 11 giri a sinistra e 9 a destra (in qualsiasi
// ordine, dato che i due streak ora persistono l'uno mentre gira l'altro).
void controllaEasterEgg1() {
  if (streakSinistra == 11 && streakDestra == 9) {
    attivaEasterEgg1();
  }
}

// EASTER EGG #2: combinazione invertita, 9 giri a sinistra e 11 a destra.
void controllaEasterEgg2() {
  if (streakSinistra == 9 && streakDestra == 11) {
    attivaEasterEgg2();
  }
}

// EASTER EGG #3: combinazione simmetrica 2 e 2 — mostra l'effetto "serpentifero"
// (lo stesso di quando si abbatte l'antenna in HOW MANY PLANES?) al centro del pentagono.
void controllaEasterEgg3() {
  if (streakSinistra == 2 && streakDestra == 2) {
    attivaEasterEgg3();
  }
}

// Attiva la schermata easter egg: resterà finché non si cambia minigioco
// (il reset di streak/contatori e di easterEgg1Attivo avviene in resetMinigiochi())
void attivaEasterEgg1() {
  easterEgg1Attivo = true;
}

void attivaEasterEgg2() {
  easterEgg2Attivo = true;
}

unsigned long easterEgg3Inizio = 0;

void attivaEasterEgg3() {
  easterEgg3Attivo = true;
  easterEgg3Inizio = millis();
}

void mostraEasterEgg1() {
  display.clearDisplay();
  // Bitmap 127x60 definita nel tab obamu.ino (stesso sketch, stessa scope):
  // const unsigned char obama_obamu[] PROGMEM
  display.drawBitmap(0, 2, obama_obamu, 127, 60, SSD1306_WHITE);
  mostraSchermo();
}

void mostraEasterEgg2() {
  display.clearDisplay();
  // Stessa bitmap del primo easter egg (obama_obamu), ma "invertita" a runtime:
  // prima riempio l'area di bianco, poi ridisegno la bitmap in nero sopra.
  // drawBitmap disegna solo dove i bit sono accesi (il resto resta trasparente),
  // quindi il risultato è visivamente identico a un NOT bit a bit — senza dover
  // tenere una seconda immagine da 960 byte in memoria flash.
  display.fillRect(0, 2, 127, 60, SSD1306_WHITE);
  display.drawBitmap(0, 2, obama_obamu, 127, 60, SSD1306_BLACK);
  mostraSchermo();
}

// Effetto "serpentifero" al centro del pentagono — stessa funzione di disegno
// usata quando si abbatte l'antenna in HOW MANY PLANES?. È un'animazione continua
// (ruota e resta "viva" all'infinito), non un'immagine statica come gli altri due.
void mostraEasterEgg3() {
  display.clearDisplay();
  disegnaEsplosioneSerpentina(PENTAGON_CX, PENTAGON_CY, millis() - easterEgg3Inizio);
  mostraSchermo();
}

void disegnaPentagono() {
  display.clearDisplay();

  // Contorno spesso ~10px: disegno tanti pentagoni concentrici a raggio
  // decrescente, uno dentro l'altro, invece di un'unica linea sottile
  for (int strato = 0; strato < PENTAGON_SPESSORE; strato++) {
    float raggioStrato = PENTAGON_R - strato;

    int vx[5], vy[5];
    for (int i = 0; i < 5; i++) {
      float gradi = -90 + i * 72 + pentagonAngolo; // -90 = punta verso l'alto
      float rad = gradi * PI / 180.0;
      vx[i] = PENTAGON_CX + (int)round(raggioStrato * cos(rad));
      vy[i] = PENTAGON_CY + (int)round(raggioStrato * sin(rad));
    }

    for (int i = 0; i < 5; i++) {
      int successivo = (i + 1) % 5;
      display.drawLine(vx[i], vy[i], vx[successivo], vy[successivo], SSD1306_WHITE);
    }
  }

  // Contatori: giri consecutivi in corso in ciascuna direzione, mostrati a
  // vista per rendere gestibili gli easter egg (nessun dial "cieco").
  char bufSx[6];
  char bufDx[6];
  snprintf(bufSx, sizeof(bufSx), "%d", streakSinistra);
  snprintf(bufDx, sizeof(bufDx), "%d", streakDestra);

  display.setTextSize(1);
  display.setCursor(2, SCREEN_HEIGHT - 9);
  display.print(bufSx);

  int larghezzaDx = 6 * (int)strlen(bufDx);
  display.setCursor(SCREEN_WIDTH - larghezzaDx - 2, SCREEN_HEIGHT - 9);
  display.print(bufDx);

  mostraSchermo();
}

// =========================================================
//   MINIGIOCO 3 - BUSH HUNT
// =========================================================
// 6 cespugli equidistanti, tutti animati (ondeggiano insieme come per il vento).
// - Il primo pulsante premuto (sinistro o destro) fa comparire il cursore
//   sul primo cespuglio, senza compiere nessuna azione.
// - Pulsante SINISTRO (BTN1) -> muove il cursore al cespuglio successivo.
// - Pulsante DESTRO (BTN2)   -> ispeziona (mira) il cespuglio selezionato.
// Un solo cespuglio (scelto a caso ad ogni nuova ricerca) è quello giusto, e non
// cambia finché non viene trovato: si può sbagliare e riprovare nella stessa partita.
// - Se sbagli: parte un mirino lampeggiante sul cespuglio per ~1s, poi un'esplosione
//   a particelle lo smaterializza per sempre (quel cespuglio resta "vuoto" per il
//   resto della partita, il cursore lo salta automaticamente).
// - Se indovini: stesso mirino per ~1s, poi spunta una bandierina bianca sventolante
//   dietro al cespuglio per 2s, infine appare l'immagine finale, ferma finché non
//   si cambia minigioco. Tornando su Bush Hunt in seguito parte una nuova ricerca
//   (nuovo bersaglio, tutti i cespugli tornano intatti).

const int BUSH_COUNT = 6;
const int BUSH_COLS = 3;             // 3 colonne
const int BUSH_ROWS = 2;             // 2 righe
const int BUSH_ROW_Y[BUSH_ROWS] = {26, 54}; // altezza (y) di ciascuna riga, più distanziate
const int BUSH_RADIUS = 9;           // raggio base del cespuglio
const float BUSH_SWAY_SPEED = 2.2;   // velocità di ondeggiamento (rad/sec circa)
const float BUSH_SWAY_AMPLITUDE = 3; // ampiezza dell'ondeggiamento in pixel

enum StatoBush {
  BUSH_ATTESA,        // nessun cursore, in attesa del primo input
  BUSH_SELEZIONE,     // cursore attivo, ci si può muovere/mirare
  BUSH_MIRA,          // mirino lampeggiante sul cespuglio scelto (~1s)
  BUSH_ESPLOSIONE,    // esplosione a particelle (~0.75s) — usata sia per errore
                      // sia, una volta su 6, dopo la bandierina (finale alternativo)
  BUSH_BANDIERA,      // cespuglio giusto: bandierina sventolante (2s)
  BUSH_SERPENTINA,    // solo nel finale alternativo: 1s di attesa dopo l'esplosione,
                      // poi ~2s di effetto "serpentifero" sul punto del cespuglio
  BUSH_TROVATO,       // immagine finale normale, ferma fino al cambio minigioco
  BUSH_TROVATO_ALT    // finale alternativo (1 volta su 6), ferma fino al cambio minigioco
};
StatoBush statoBush3 = BUSH_ATTESA;

int bushCursore = 0;             // indice (0..5) del cespuglio evidenziato dal cursore
int bushBersaglio = 0;           // indice del cespuglio "giusto" di questa partita
bool bushDistrutto[BUSH_COUNT];  // true = cespuglio già eliminato (sbagliato in passato)
int miraCespuglio = 0;           // indice del cespuglio attualmente sotto mira

unsigned long miraInizio = 0;
const unsigned long BUSH_MIRA_DURATA = 1000;

unsigned long esplosione3Inizio = 0;
const unsigned long BUSH_ESPLOSIONE_DURATA = 750;
StatoBush statoDopoEsplosione = BUSH_SELEZIONE; // dove andare finita l'esplosione:
                                                 // BUSH_SELEZIONE (sbagliato) o
                                                 // BUSH_TROVATO_ALT (finale alternativo)

unsigned long bandieraInizio = 0;
const unsigned long BUSH_BANDIERA_DURATA = 2000;

unsigned long serpentinaInizio = 0;
const unsigned long BUSH_SERPENTINA_ATTESA = 1000;  // pausa dopo l'esplosione, prima che parta l'effetto
const unsigned long BUSH_SERPENTINA_DURATA = 2000;  // quanto dura l'effetto una volta partito

unsigned long ultimoFrameM3 = 0;
const unsigned long FRAME_INTERVAL_M3 = 30;

void loopMinigioco3() {
  unsigned long ora = millis();
  if (ora - ultimoFrameM3 < FRAME_INTERVAL_M3) return;
  ultimoFrameM3 = ora;

  switch (statoBush3) {
    case BUSH_TROVATO:
      mostraBushTrovato(); // congelato finché non si cambia minigioco
      break;

    case BUSH_TROVATO_ALT:
      mostraFinaleAlternativo(); // congelato finché non si cambia minigioco
      break;

    case BUSH_MIRA:
      disegnaScenaCespugli();
      mostraSchermo();
      if (ora - miraInizio >= BUSH_MIRA_DURATA) {
        if (miraCespuglio == bushBersaglio) {
          statoBush3 = BUSH_BANDIERA;
          bandieraInizio = ora;
        } else {
          bushDistrutto[miraCespuglio] = true; // si smaterializza da qui in poi
          statoDopoEsplosione = BUSH_SELEZIONE; // sbagliato: si torna a provare
          statoBush3 = BUSH_ESPLOSIONE;
          esplosione3Inizio = ora;
        }
      }
      break;

    case BUSH_ESPLOSIONE:
      disegnaScenaCespugli();
      mostraSchermo();
      if (ora - esplosione3Inizio >= BUSH_ESPLOSIONE_DURATA) {
        statoBush3 = statoDopoEsplosione;
        if (statoBush3 == BUSH_SERPENTINA) {
          serpentinaInizio = ora;
        }
      }
      break;

    case BUSH_SERPENTINA:
      disegnaScenaCespugli(); // il cespuglio ormai è già scomparso (bushDistrutto)
      if (ora - serpentinaInizio >= BUSH_SERPENTINA_ATTESA) {
        unsigned long trascorsoEffetto = ora - serpentinaInizio - BUSH_SERPENTINA_ATTESA;
        int cx, cy;
        posizioneCespuglio(bushBersaglio, cx, cy);
        disegnaEsplosioneSerpentina(cx, cy, trascorsoEffetto);
        if (trascorsoEffetto >= BUSH_SERPENTINA_DURATA) {
          statoBush3 = BUSH_TROVATO_ALT;
        }
      }
      mostraSchermo();
      break;

    case BUSH_BANDIERA:
      disegnaScenaCespugli();
      mostraSchermo();
      if (ora - bandieraInizio >= BUSH_BANDIERA_DURATA) {
        // Una volta su 6, finale a sorpresa: il cespuglio esplode anche dopo
        // la bandierina, poi (dopo una pausa) compare l'effetto "serpentifero"
        // sul punto del cespuglio, prima della schermata finale alternativa.
        if (random(0, 1) == 0) {
          bushDistrutto[bushBersaglio] = true;
          statoDopoEsplosione = BUSH_SERPENTINA;
          statoBush3 = BUSH_ESPLOSIONE;
          esplosione3Inizio = ora;
        } else {
          statoBush3 = BUSH_TROVATO;
        }
      }
      break;

    default: // BUSH_ATTESA o BUSH_SELEZIONE
      gestisciInputCespugli();
      disegnaScenaCespugli();
      mostraSchermo();
      break;
  }
}

void gestisciInputCespugli() {
  static bool prevBtn1 = HIGH;
  static bool prevBtn2 = HIGH;

  bool btn1 = digitalRead(BTN1_PIN); // sinistro -> muove cursore
  bool btn2 = digitalRead(BTN2_PIN); // destro -> mira/ispeziona
  bool entrambiPremuti = (btn1 == LOW && btn2 == LOW);

  if (!entrambiPremuti) {
    bool premutoSinistro = (prevBtn1 == HIGH && btn1 == LOW);
    bool premutoDestro = (prevBtn2 == HIGH && btn2 == LOW);

    if (statoBush3 == BUSH_ATTESA) {
      // il primo pulsante qualsiasi fa comparire il cursore, senza altra azione
      if (premutoSinistro || premutoDestro) {
        bushCursore = 0;
        statoBush3 = BUSH_SELEZIONE;
      }
    } else if (statoBush3 == BUSH_SELEZIONE) {
      if (premutoSinistro) {
        // sposta il cursore al prossimo cespuglio ancora intatto
        int tentativi = 0;
        do {
          bushCursore = (bushCursore + 1) % BUSH_COUNT;
          tentativi++;
        } while (bushDistrutto[bushCursore] && tentativi < BUSH_COUNT);
      } else if (premutoDestro) {
        if (!bushDistrutto[bushCursore]) {
          avviaMira();
        }
      }
    }
  }

  prevBtn1 = btn1;
  prevBtn2 = btn2;
}

void avviaMira() {
  miraCespuglio = bushCursore;
  miraInizio = millis();
  statoBush3 = BUSH_MIRA;
}

// Nuova partita: nuovo cespuglio bersaglio a caso, tutti i cespugli intatti,
// cursore nascosto. Chiamata da resetMinigiochi() ad ogni cambio minigioco.
void iniziaNuovaCacciaCespugli() {
  bushBersaglio = random(0, BUSH_COUNT);
  bushCursore = 0;
  for (int i = 0; i < BUSH_COUNT; i++) {
    bushDistrutto[i] = false;
  }
  statoBush3 = BUSH_ATTESA;
}

// Calcola la posizione a schermo (con l'ondeggiamento del vento incluso) del
// cespuglio all'indice dato — stessa formula usata in disegnaScenaCespugli(),
// utile per posizionare effetti extra (es. la serpentina del finale alternativo).
void posizioneCespuglio(int indice, int &cx, int &cy) {
  int colSpaziatura = SCREEN_WIDTH / BUSH_COLS;
  int riga = indice / BUSH_COLS;
  int colonna = indice % BUSH_COLS;

  float tempo = millis() / 1000.0;
  float sway = sin(tempo * BUSH_SWAY_SPEED) * BUSH_SWAY_AMPLITUDE;

  cx = colSpaziatura * colonna + colSpaziatura / 2 + (int)round(sway);
  cy = BUSH_ROW_Y[riga];
}

void disegnaScenaCespugli() {
  display.clearDisplay();

  float tempo = millis() / 1000.0;
  float sway = sin(tempo * BUSH_SWAY_SPEED) * BUSH_SWAY_AMPLITUDE;

  int colSpaziatura = SCREEN_WIDTH / BUSH_COLS;

  for (int i = 0; i < BUSH_COUNT; i++) {
    int riga = i / BUSH_COLS;
    int colonna = i % BUSH_COLS;

    int cx = colSpaziatura * colonna + colSpaziatura / 2;
    int cy = BUSH_ROW_Y[riga];
    int cxAnimato = cx + (int)round(sway);

    bool inMiraQui = (statoBush3 == BUSH_MIRA && i == miraCespuglio);
    bool inEsplosioneQui = (statoBush3 == BUSH_ESPLOSIONE && i == miraCespuglio);
    bool inBandieraQui = (statoBush3 == BUSH_BANDIERA && i == bushBersaglio);

    if (inBandieraQui) {
      disegnaBandiera(cxAnimato, cy); // spunta da dietro: va disegnata prima del cespuglio
    }

    if (!bushDistrutto[i]) {
      disegnaCespuglio(cxAnimato, cy);
    }

    if (statoBush3 == BUSH_SELEZIONE && i == bushCursore) {
      disegnaMirino(cxAnimato, cy);
    }

    if (inMiraQui) {
      disegnaMirino(cxAnimato, cy);
    }

    if (inEsplosioneQui) {
      disegnaEsplosioneCespuglio(cxAnimato, cy, millis() - esplosione3Inizio);
    }
  }
}

// Cespuglio disegnato come tre cerchi pieni sovrapposti (forma "a nuvoletta")
void disegnaCespuglio(int cx, int cy) {
  display.fillCircle(cx, cy, BUSH_RADIUS, SSD1306_WHITE);
  display.fillCircle(cx - BUSH_RADIUS + 3, cy + 2, BUSH_RADIUS - 3, SSD1306_WHITE);
  display.fillCircle(cx + BUSH_RADIUS - 3, cy + 2, BUSH_RADIUS - 3, SSD1306_WHITE);
}

// Mirino da fucile da caccia, lampeggiante — è anche il cursore stesso: dove sta
// il mirino è il cespuglio selezionato, ed è lui che "fa saltare in aria" se sbagli
void disegnaMirino(int cx, int cy) {
  bool visibile = ((millis() / 150) % 2 == 0);
  if (!visibile) return;

  int r = BUSH_RADIUS + 5;
  display.drawCircle(cx, cy, r, SSD1306_WHITE);
  display.drawFastVLine(cx, cy - r - 4, 4, SSD1306_WHITE);
  display.drawFastVLine(cx, cy + r, 4, SSD1306_WHITE);
  display.drawFastHLine(cx - r - 4, cy, 4, SSD1306_WHITE);
  display.drawFastHLine(cx + r, cy, 4, SSD1306_WHITE);
  display.fillCircle(cx, cy, 2, SSD1306_BLACK); // centro nero: si vede anche sopra il cespuglio bianco
}

// Esplosione grande e scenografica: onda d'urto ad anello, doppia ondata di
// scintille radiali, detriti che "cadono" leggermente nel tempo, e un triplo
// lampo iniziale per dare bene l'idea del boato
void disegnaEsplosioneCespuglio(int cx, int cy, unsigned long trascorso) {
  int raggio = 2 + (int)(trascorso / 35);
  if (raggio > 22) raggio = 22;

  // Onda d'urto: un anello che segue le scintille con un piccolo ritardo
  int raggioAnello = raggio - 5;
  if (raggioAnello > 0 && trascorso < 260) {
    display.drawCircle(cx, cy, raggioAnello, SSD1306_WHITE);
  }

  // Prima ondata: 20 scintille radiali disegnate come segmenti
  for (int i = 0; i < 20; i++) {
    float ang = i * 18.0 * PI / 180.0;
    int xOut = cx + (int)round(cos(ang) * raggio);
    int yOut = cy + (int)round(sin(ang) * raggio);
    int xIn = cx + (int)round(cos(ang) * (raggio * 0.5));
    int yIn = cy + (int)round(sin(ang) * (raggio * 0.5));
    display.drawLine(xIn, yIn, xOut, yOut, SSD1306_WHITE);
  }

  // Seconda ondata: scintille più piccole, sfalsate, che partono con un ritardo
  if (trascorso > 150) {
    int raggio2 = 1 + (int)((trascorso - 150) / 30);
    if (raggio2 > 12) raggio2 = 12;
    for (int i = 0; i < 10; i++) {
      float ang = (i * 36.0 + 18.0) * PI / 180.0;
      int px = cx + (int)round(cos(ang) * raggio2);
      int py = cy + (int)round(sin(ang) * raggio2);
      display.drawPixel(px, py, SSD1306_WHITE);
    }
  }

  // Detriti più corposi, sfalsati, che "cadono" leggermente nel tempo (gravità)
  if (trascorso < 450) {
    int raggioDetriti = (raggio > 4) ? raggio - 4 : 0;
    int caduta = (int)(trascorso / 80);
    for (int i = 0; i < 6; i++) {
      float ang = (i * 60.0 + 15.0) * PI / 180.0;
      int px = cx + (int)round(cos(ang) * raggioDetriti);
      int py = cy + (int)round(sin(ang) * raggioDetriti) + caduta;
      display.fillCircle(px, py, 1, SSD1306_WHITE);
    }
  }

  // Triplo lampo iniziale, per il boato
  if (trascorso < 70) {
    display.fillCircle(cx, cy, 7, SSD1306_WHITE);
  } else if (trascorso < 150) {
    display.fillCircle(cx, cy, 4, SSD1306_WHITE);
  } else if (trascorso < 230) {
    display.fillCircle(cx, cy, 2, SSD1306_WHITE);
  }
}

// Bandierina bianca sventolante: asta + triangolo che cambia leggermente
// larghezza nel tempo per dare l'idea del movimento nel vento
void disegnaBandiera(int cx, int cy) {
  int poleTopY = cy - BUSH_RADIUS - 10;
  int poleBottomY = cy - BUSH_RADIUS + 2; // affonda leggermente dietro al cespuglio
  display.drawFastVLine(cx, poleTopY, poleBottomY - poleTopY, SSD1306_WHITE);

  bool fase = ((millis() / 250) % 2 == 0);
  int flagW = fase ? 9 : 6;
  display.fillTriangle(cx, poleTopY, cx + flagW, poleTopY + 3, cx, poleTopY + 6, SSD1306_WHITE);
}

void mostraBushTrovato() {
  display.clearDisplay();
  // TODO: quando mi mandi il file bitmap, sostituisci queste due righe con:
  //   extern const unsigned char nome_bitmap[];  (in cima al file, come per obama_obamu)
  //   display.drawBitmap(x, y, nome_bitmap, larghezza, altezza, SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(10, 24);
  display.print(F("TROVATO!"));
  mostraSchermo();
}

// Finale a sorpresa (1 volta su 6): per ora solo testo su due righe.
// TODO: quando mi mandi il file bitmap del finale alternativo, sostituisci
// questo testo con il drawBitmap, esattamente come per mostraBushTrovato().
void mostraFinaleAlternativo() {
  display.clearDisplay();

  display.setTextSize(2);
  int larghezza1 = 6 * 2 * strlen("FINALE");
  display.setCursor((SCREEN_WIDTH - larghezza1) / 2, 16);
  display.print(F("FINALE"));

  display.setTextSize(1);
  int larghezza2 = 6 * 1 * strlen("ALTERNATIVO");
  display.setCursor((SCREEN_WIDTH - larghezza2) / 2, 40);
  display.print(F("ALTERNATIVO"));

  mostraSchermo();
}

void loopMinigioco4() {
  // TODO: logica minigioco 4
}
