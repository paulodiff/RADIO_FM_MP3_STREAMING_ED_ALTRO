Un progetto eccellente, ambizioso e perfetto per un tutorial didattico avanzato. L'utilizzo di un **ESP32** (preferibilmente nella versione con **PSRAM**, come l'ESP32-WROVER o ESP32-S3) è ideale per gestire flussi audio complessi come i file FLAC e lo streaming internet, offrendo al contempo connettività Wi-Fi e GPIO a abbondanza.

Di seguito viene proposto lo schema architetturale e la suddivisione dei moduli hardware e software per realizzare questa radio DIY.

---

### 1. Architettura Hardware

Per soddisfare tutti i requisiti senza complicazioni circuitali eccessive (mantenendo la compatibilità con la breadboard nella fase di prototipazione), la scelta dei componenti deve puntare su moduli già pronti con interfaccia SPI, I2C o I2S.

* **Microcontrollore:** **ESP32-WROVER-E** (dotato di 4MB o 8MB di PSRAM esterna, fondamentale per il buffering dei file FLAC e degli stream internet).
* **Sezione Audio (Output Unificato):**
* **Codec/DAC I2S:** **PCM5102A** (uscita di linea stereo di alta qualità) oppure **MAX98357A** (con un piccolo altoparlante da 3W 4Ω collegato solo per il debug, come da richiesta). Poiché entrambi accettano lo standard **I2S**, tutti i flussi audio (FM, MP3, FLAC, Web Radio) verranno convertiti digitalmente e convogliati sullo stesso DAC hardware.


* **Modulo FM:** **RDA5807M** o **Si4703**. Si collegano tramite bus **I2C** e offrono un'ottima ricezione con controllo digitale della sintonia e memorizzazione delle stazioni.
* **Display (4+ pollici):**
* Display TFT da **4.0 pollici** (es. driver **ILI9488** o **ST7796S**) con interfaccia **SPI a 4 fili**. Offrono un'ottima area visiva, ideale per mostrare copertine album, metadati FLAC, frequenze FM e informazioni di streaming senza bisogno del touch.


* **Controllo Utente:**
* **2x Rotary Encoder** con pulsante integrato (uno per il volume/navigazione menu, uno per la sintonia FM / cambio tracce).
* Pulsanti tattili aggiuntivi per funzioni rapide (Source, Play/Pause, Record).


* **Memoria di Massa:**
* Modulo **MicroSD** (collegato via SPI) per la lettura dei file MP3 e FLAC e per il salvataggio delle registrazioni audio programmate.



---

### 2. Gestione Software e Ottimizzazioni

#### Avvio Veloccissimo (Fast Boot)

* **Ottimizzazione del Firmware:** Utilizzare **ESP-IDF** (framework nativo) anziché l'ambiente Arduino standard (sebbene Arduino sia utilizzabile con opportune ottimizzazioni) per ridurre i tempi di inizializzazione del bootloader.
* **Disabilitazione log non necessari:** Rimuovere i log seriali (`UART debug`) in produzione per limare preziosi millisecondi all'avvio.
* **Inizializzazione parallela:** Inizializzare il display, la SD e il modulo FM in task FreeRTOS dedicati e non bloccanti.

#### Decodifica Audio e Streaming (MP3, FLAC, Internet)

* L'ESP32 utilizzerà la libreria **`Audio`** (di *schreibfaul1*) o **ESP8266Audio**, che supportano nativamente la decodifica software di MP3, AAC e FLAC (grazie alla PSRAM) e la riproduzione di flussi HTTP/ICY (Web Radio).
* Il flusso audio digitale viene inviato uniformemente tramite il bus **I2S** al chip DAC, garantendo che l'uscita hardware sia identica indipendentemente dalla sorgente (FM, SD o Internet).

#### Registrazione Programmata (Streaming a Alta Qualità)

* **Sincronizzazione Ora (NTP):** All'avvio e tramite connessione Wi-Fi, l'ESP32 sincronizza l'ora esatta.
* **Task di Registrazione:** Un timer interno attiva il download del flusso di streaming audio dalla URL internet selezionata, salvando i pacchetti binari direttamente in un file `.mp3` o `.raw` sulla scheda MicroSD, con la possibilità di pianificare l'orario di inizio e fine tramite un semplice file di configurazione o interfaccia web locale.

#### Persistenza dello Stato (Ultimo Setup)

* Utilizzo della memoria **NVS (Non-Volatile Storage)** integrata nell'ESP32.
* Ogni volta che l'utente cambia volume, stazione FM o sorgente (o allo spegnimento/timeout), lo stato corrente viene scritto rapidamente in NVS. Al riavvio successivo, il sistema legge la NVS e ripristina esattamente l'ultimo stato attivo.

---

### 3. Schema dei Collegamenti Principali (Panoramica per Breadboard)

| Componente | Protocollo / Interfaccia | Pin ESP32 (Consigliati) |
| --- | --- | --- |
| **Display TFT (ILI9488)** | SPI | MOSI (GPIO 23), MISO (GPIO 19), SCK (GPIO 18), CS (GPIO 15), DC (GPIO 2), RST (GPIO 4) |
| **Modulo MicroSD** | SPI (condivisa) | CS (GPIO 5), MOSI/MISO/SCK in comune |
| **Modulo FM (RDA5807M)** | I2C | SDA (GPIO 21), SCL (GPIO 22) |
| **DAC Audio (PCM5102A)** | I2S | BCLK (GPIO 27), LRC (GPIO 26), DIN (GPIO 25) |
| **Encoder Rotativi** | GPIO Digitali | Interrup pin (GPIO 32, 33, 34, 35) |

---


Per arricchire il progetto senza stravolgere la complessità hardware (sfruttando le capacità native dell'ESP32 o librerie già esistenti), puoi considerare queste aggiunte a basso costo di complessità:

### 1. Ricevitore Bluetooth (Modalità Speaker A2DP)

* **Come funziona:** L'ESP32 possiede un modulo Bluetooth integrato. Sfruttando lo stack software nativo, puoi aggiungere una sorgente "Bluetooth" oltre a FM, SD e Web Radio.
* **Perché è semplice:** Non richiede hardware aggiuntivo; l'audio viene ricevuto via etere dallo smartphone e inviato direttamente tramite I2S al DAC esistente.

### 2. Orologio NTP e Sleep Timer (Sveglia / Spegnimento automatico)

* **Come funziona:** Sfruttando la connessione Wi-Fi per la web radio, l'ESP32 può sincronizzare automaticamente l'ora esatta tramite NTP. Puoi aggiungere una funzione di autospegnimento dopo un certo tempo o una sveglia programmata che accende la radio con la stazione preferita.
* **Perché è semplice:** Richiede solo poche righe di codice logico e sfrutta il display già presente per mostrare l'orologio quando la radio è in standby.

### 3. Web Server Locale (Controllo Remoto da Smartphone)

* **Come funziona:** L'ESP32 ospita una minuscola pagina web interna. Connettendoti dal browser del tuo smartphone (sotto la stessa rete Wi-Fi), puoi cambiare stazione, regolare il volume o gestire le playlist senza toccare i pomelli fisici.
* **Perché è semplice:** L'ESP32 gestisce il protocollo HTTP nativamente con la libreria `WebServer` di Arduino o ESP-IDF.

### 4. Supporto RDS per la Radio FM

* **Come funziona:** Visualizzare sul display il nome della stazione FM ricevuta (es. "Radio 1") o il titolo del brano in onda, se trasmesso dall'emittente.
* **Perché è semplice:** Moduli come l'RDA5807M o il Si4703 integrano già il decodificatore RDS hardware; basta leggere i registri I2C dedicati.

### 5. Controllo PWM della Retroilluminazione Display (Modalità Notturna)

* **Come funziona:** Collegare il pin di controllo della retroilluminazione (LED) del display TFT a un pin PWM dell'ESP32, permettendo di regolare la luminosità o spegnerla automaticamente la sera.
* **Perché è semplice:** Richiede solo una resistenza, un transistor base (o pilotaggio diretto se i consumi lo consentono) e un piccolo potenziometro software.

---

Bus / Interfaccia,Componenti Collegati,Pin ESP32 Consigliati,Funzione Specifica
I2C,Modulo FM (RDA5807M),"SDA (GPIO 21), SCL (GPIO 22)","Controllo frequenza, volume FM e lettura pacchetti RDS"
SPI (Condiviso),Display TFT + MicroSD,"MOSI (23), MISO (19), SCK (18), CS_Disp (15), CS_SD (5), DC_Disp (2)",Grafica fluida e accesso ai file audio/registrazioni
I2S (Unificato),DAC Audio (PCM5102A),"BCLK (27), LRC (26), DIN (25)",Uscita audio digitale comune per tutte le sorgenti
GPIO Digitali,"Encoder 1, Encoder 2, Pulsanti","GPIO 32, 33, 34, 35, 36, 39",Gestione interfaccia utente fisica e controlli rapidi

---

Integrare il **RDS (Radio Data System)** trasforma questa radio DIY da un semplice ricevitore a un sistema completo e moderno, capace di mostrare sul display il nome dell'emittente (es. *RDS*, *RTL 102.5*) e le informazioni sul brano o sul programma in onda.

Ecco la **riformulazione completa e integrata dell'architettura hardware e software**, progettata specificamente per mantenere la compatibilità con la breadboard, la massima pulizia del codice (stile didattico per tutorial) e un'uscita audio unificata.

---

### 1. Architettura Hardware Integrata

La selezione dei componenti è pensata per occupare il minor numero possibile di pin dell'ESP32, sfruttando bus condivisi (I2C e SPI) e garantendo che tutti i flussi audio confluiscano sullo stesso DAC I2S.

* **Microcontrollore:** **ESP32-WROVER-E** (o ESP32-S3 con PSRAM integrata) — *Fondamentale per il buffering di FLAC e streaming, e per gestire in multitasking la decodifica e la grafica.*
* **Sezione Audio (Uscita Unificata):**
* **DAC I2S:** **PCM5102A** (Uscita di linea stereo ad alta fedeltà) + **MAX98357A** commutabile o con piccolo altoparlante da 3W 4Ω collegato solo per il **debug**. Tutti i flussi (FM, MP3, FLAC, Web Radio) passano da qui.


* **Modulo FM con RDS:**
* **RDA5807M** o **Si4703** — Moduli radio FM stereo con **decodificatore RDS hardware integrato**, pilotabili via bus **I2C**.


* **Display (4+ pollici):**
* Display TFT da **4.0 o 4.3 pollici** (es. driver **ILI9488** o **ST7796S**), interfaccia **SPI a 4 fili** (senza touch, come richiesto).


* **Memoria e Controlli:**
* Modulo **MicroSD** (su bus SPI condiviso con il display) per file FLAC/MP3 e registrazioni.
* **2x Rotary Encoder** con pulsante (Volume/Menu + Sintonia FM / Tracce) + pulsanti fisici di navigazione.



---

### 2. Schema di Collegamento e Bus (Breadboard-Friendly)

| Bus / Interfaccia | Componenti Collegati | Pin ESP32 Consigliati | Funzione Specifica |
| --- | --- | --- | --- |
| **I2C** | Modulo FM (RDA5807M) | SDA (GPIO 21), SCL (GPIO 22) | Controllo frequenza, volume FM e lettura pacchetti RDS |
| **SPI (Condiviso)** | Display TFT + MicroSD | MOSI (23), MISO (19), SCK (18), CS_Disp (15), CS_SD (5), DC_Disp (2) | Grafica fluida e accesso ai file audio/registrazioni |
| **I2S (Unificato)** | DAC Audio (PCM5102A) | BCLK (27), LRC (26), DIN (25) | Uscita audio digitale comune per tutte le sorgenti |
| **GPIO Digitali** | Encoder 1, Encoder 2, Pulsanti | GPIO 32, 33, 34, 35, 36, 39 | Gestione interfaccia utente fisica e controlli rapidi |

---

### 3. Architettura Software: Moduli e Task FreeRTOS

Per garantire un **avvio velocissimo** e la massima reattività, il firmware è strutturato in task paralleli indipendenti basati su **FreeRTOS** (nativo nell'ESP-IDF o accessibile tramite Arduino core).

```
                      +---------------------------------------+
                      |       ESP32 (Core System / NVS)       |
                      |   - Avvio rapido & Persistenza stato  |
                      |   - Sincronizzazione Oraria NTP       |
                      +---------------------------------------+
                                         |
         +-------------------------------+-------------------------------+
         |                               |                               |
         v                               v                               v
+------------------+           +-------------------+           +-------------------+
|  Task Audio I2S  |           | Task FM + RDS     |           | Task UI / Display |
|  - Decod. MP3    |           | - Sintonia I2C    |           | - TFT 4" SPI      |
|  - Decod. FLAC   |           | - Estrazione RDS  |           | - Metadati & RDS  |
|  - Web Stream    |           |   (Station Name)  |           | - Orologio/Stato  |
+------------------+           +-------------------+           +-------------------+
         |                               |                               |
         +-------------------------------+-------------------------------+
                                         |
                                         v
                         +-------------------------------+
                         |      DAC I2S (PCM5102A)       |
                         |   (Unica uscita hardware)     |
                         +-------------------------------+

```

#### Descrizione dei Moduli Software Principali:

1. **Modulo di Persistenza (NVS):** All'avvio o allo spegnimento, salva e ripristina l'ultimo stato (volume, sorgente attiva, ultima frequenza FM memorizzata o ultimo stream web).
2. **Modulo FM & RDS Engine:**
* Gestisce la sintonia del chip RDA5807M.
* Esegue il polling periodico dei registri I2C del chip per estrarre le stringhe **PS (Program Service)** e **RT (Radio Text)** quando l'utente ascolta la radio FM, passandole al display in tempo reale.


3. **Modulo Audio Unificato (I2S):**
* Utilizza librerie ottimizzate (`Audio` di *schreibfaul1*) per gestire con lo stesso flusso I2S sia i file locali da SD (MP3/FLAC) che le web radio e la radio FM (se digitalizzata o gestita via pass-through).


4. **Modulo Registratore Programmato:**
* Sfruttando l'orario NTP sincronizzato via Wi-Fi, un timer in background avvia il download di flussi internet ad alta qualità salvandoli direttamente in formato `.mp3` o `.wav` sulla MicroSD.


5. **UI Manager (Display 4"+):**
* Disegna un'interfaccia pulita e leggibile anche a distanza: mostra copertine/tag per MP3/FLAC, frequenza e **stringa RDS** per l'FM, e bitrate/titolo per lo streaming internet.



---

Per gestire il modulo **RDA5807M** e decodificare i dati **RDS** (come il nome della stazione *Program Service - PS* e il testo radiofonico *Radio Text - RT*) su **ESP32**, la libreria più robusta e comunemente utilizzata nell'ambiente Arduino è la **`PU2CLR_RDA5807`** di Ricardo Lima Caratti.

Di seguito trovi un esempio di codice strutturato per un tutorial di studio.

### Prerequisiti

1. Installa la libreria **PU2CLR RDA5807** tramite il Library Manager di Arduino IDE.
2. Collega il modulo RDA5807M all'ESP32 tramite I2C:
* **SDA** $\rightarrow$ GPIO 21
* **SCL** $\rightarrow$ GPIO 22
* **VCC** $\rightarrow$ 3.3V
* **GND** $\rightarrow$ GND



---

### Esempio di Codice C++ (Arduino IDE / ESP32)

```cpp
#include <Wire.h>
#include <RDA5807.h>

// Istanza della libreria per il chip RDA5807
RDA5807 rx;

// Variabili per la gestione del tempo di aggiornamento RDS
unsigned long lastRdsCheck = 0;
const unsigned long rdsInterval = 500; // Controlla ogni 500ms

void setup() {
  Serial.begin(115200);
  while (!Serial);

  Serial.println("\n--- Inizializzazione Radio FM RDA5807 con RDS ---");

  // Inizializzazione del bus I2C sui pin standard di ESP32 (SDA: 21, SCL: 22)
  Wire.begin(21, 22);

  // Inizializzazione del ricevitore FM
  rx.setup();

  // Imposta frequenza iniziale (es. 105.1 MHz -> 1051) e volume (0-15)
  rx.setFrequency(1051); 
  rx.setVolume(8);

  // Abilita la decodifica RDS hardware
  rx.setRds(true);
  
  Serial.println("Radio pronta! Sintonizzato su 105.1 MHz");
}

void loop() {
  // Eseguiamo il controllo RDS a intervalli regolari per non sovraccaricare la CPU
  if (millis() - lastRdsCheck > rdsInterval) {
    lastRdsCheck = millis();

    // Verifica se sono disponibili nuovi dati RDS
    if (rx.getRdsReady()) {
      char *stationName = rx.getRdsStationName();
      char *radioText = rx.getRdsText();

      // Stampa il nome della stazione (PS - Program Service Name) se disponibile
      if (stationName != nullptr && strlen(stationName) > 0) {
        Serial.print("Stazione RDS (PS): ");
        Serial.println(stationName);
      }

      // Stampa il Radio Text (RT - Informazioni sul brano/programma) se disponibile
      if (radioText != nullptr && strlen(radioText) > 0) {
        Serial.print("Radio Text (RT): ");
        Serial.println(radioText);
      }
    }
  }

  // Qui puoi inserire la gestione dei pulsanti, encoder o altre sorgenti
}

```

---

### Spiegazione dei Punti Chiave per il Tutorial:

1. **`rx.setup()`**: Inizializza la comunicazione I2C con il modulo impostando i registri interni di base per l'audio stereo e la ricezione FM.
2. **`rx.setRds(true)`**: Attiva la ricezione e il buffering dei pacchetti RDS trasmessi sulla sottoportale a 57 kHz della radio FM.
3. **`rx.getRdsReady()`**: Funzione di polling che verifica se il chip ha decodificato correttamente un nuovo blocco di dati RDS.
4. **`rx.getRdsStationName()` e `rx.getRdsText()**`: Estraggono rispettivamente il nome statico/semi-statico dell'emittente (es. *RTL 102.5*) e le stringhe scorrevoli con il titolo del brano in riproduzione.

---

Per aggiornare un display TFT SPI (come un ILI9488 o ST7796 da 4 pollici) con i dati RDS senza causare sfarfallio (*flicker*), la libreria ideale su ESP32 è **`TFT_eSPI`**.

Il principio chiave per una buona interfaccia grafica è **aggiornare lo schermo solo quando il testo cambia effettivamente**, evitando di ridisegnare l'intera schermata a ogni ciclo di lettura.

---

### Esempio di Codice C++ (Integrazione FM, RDS e TFT)

Assicurati di configurare correttamente il file `User_Setup.h` della libreria `TFT_eSPI` per abbinarla al tuo display e ai pin SPI dell'ESP32.

```cpp
#include <Wire.h>
#include <RDA5807.h>
#include <SPI.h>
#include <TFT_eSPI.h>

// Istanze per radio e display
RDA5807 rx;
TFT_eSPI tft = TFT_eSPI();

// Variabili di cache per evitare il refresh continuo (flicker)
String lastStationName = "---";
String lastRadioText = "In attesa di dati RDS...";
unsigned long lastRdsCheck = 0;
const unsigned long rdsInterval = 500; // Controllo ogni 500ms

void setup() {
  Serial.begin(115200);

  // Inizializzazione I2C (SDA: 21, SCL: 22)
  Wire.begin(21, 22);

  // Inizializzazione Display TFT
  tft.init();
  tft.setRotation(1); // Orientamento orizzontale
  tft.fillScreen(TFT_BLACK);

  // Disegno dell'interfaccia statica iniziale
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextSize(2);
  tft.drawString("ESP32 DIY RADIO - FM", 20, 15);
  
  tft.setTextSize(1);
  tft.drawString("STAZIONE (PS):", 20, 60);
  tft.drawString("RADIO TEXT (RT):", 20, 130);

  // Inizializzazione Modulo FM
  rx.setup();
  rx.setFrequency(1051); // Frequenza di esempio: 105.1 MHz
  rx.setVolume(8);
  rx.setRds(true);
}

void loop() {
  // Gestione periodica RDS
  if (millis() - lastRdsCheck > rdsInterval) {
    lastRdsCheck = millis();

    if (rx.getRdsReady()) {
      char *station = rx.getRdsStationName();
      char *text = rx.getRdsText();

      // 1. Aggiornamento Nome Stazione (Program Service - PS)
      if (station != nullptr && strlen(station) > 0) {
        String currentStation = String(station);
        if (currentStation != lastStationName) {
          lastStationName = currentStation;
          
          // Pulisci solo l'area rettangolare del nome stazione e ridisegna
          tft.fillRect(20, 85, 400, 35, TFT_BLACK);
          tft.setTextColor(TFT_CYAN, TFT_BLACK);
          tft.setTextSize(4);
          tft.drawString(lastStationName, 20, 85);
        }
      }

      // 2. Aggiornamento Radio Text (RT - Info brano/programma)
      if (text != nullptr && strlen(text) > 0) {
        String currentText = String(text);
        if (currentText != lastRadioText) {
          lastRadioText = currentText;
          
          // Pulisci l'area del testo scorrevole e ridisegna
          tft.fillRect(20, 155, 440, 30, TFT_BLACK);
          tft.setTextColor(TFT_YELLOW, TFT_BLACK);
          tft.setTextSize(2);
          tft.drawString(lastRadioText, 20, 155);
        }
      }
    }
  }

  // Qui continuerà la gestione degli encoder rotativi e delle altre sorgenti
}

```

---

### Ottimizzazioni per il Tutorial Didattico:

1. **Uso di `tft.fillRect()` mirato:** Anziché cancellare tutto lo schermo (causando sfarfallio visivo), il codice pulisce geometricamente solo la riga in cui cambia il testo.
2. **Confronto a stringhe (`currentStation != lastStationName`):** La chiamata al display avviene *solamente* quando il pacchetto RDS ricevuto dal chip I2C è nuovo o diverso dal precedente.
3. **Colori differenziati:** L'uso di colori distinti (es. ciano per il nome del canale ed etichetta grande, giallo per il testo descrittivo) rende l'interfaccia del display da 4 pollici estremamente leggibile anche a distanza.

---

Per aggiornare un display TFT SPI (come un ILI9488 o ST7796 da 4 pollici) con i dati RDS senza causare sfarfallio (*flicker*), la libreria ideale su ESP32 è **`TFT_eSPI`**.

Il principio chiave per una buona interfaccia grafica è **aggiornare lo schermo solo quando il testo cambia effettivamente**, evitando di ridisegnare l'intera schermata a ogni ciclo di lettura.

---

### Esempio di Codice C++ (Integrazione FM, RDS e TFT)

Assicurati di configurare correttamente il file `User_Setup.h` della libreria `TFT_eSPI` per abbinarla al tuo display e ai pin SPI dell'ESP32.

```cpp
#include <Wire.h>
#include <RDA5807.h>
#include <SPI.h>
#include <TFT_eSPI.h>

// Istanze per radio e display
RDA5807 rx;
TFT_eSPI tft = TFT_eSPI();

// Variabili di cache per evitare il refresh continuo (flicker)
String lastStationName = "---";
String lastRadioText = "In attesa di dati RDS...";
unsigned long lastRdsCheck = 0;
const unsigned long rdsInterval = 500; // Controllo ogni 500ms

void setup() {
  Serial.begin(115200);

  // Inizializzazione I2C (SDA: 21, SCL: 22)
  Wire.begin(21, 22);

  // Inizializzazione Display TFT
  tft.init();
  tft.setRotation(1); // Orientamento orizzontale
  tft.fillScreen(TFT_BLACK);

  // Disegno dell'interfaccia statica iniziale
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextSize(2);
  tft.drawString("ESP32 DIY RADIO - FM", 20, 15);
  
  tft.setTextSize(1);
  tft.drawString("STAZIONE (PS):", 20, 60);
  tft.drawString("RADIO TEXT (RT):", 20, 130);

  // Inizializzazione Modulo FM
  rx.setup();
  rx.setFrequency(1051); // Frequenza di esempio: 105.1 MHz
  rx.setVolume(8);
  rx.setRds(true);
}

void loop() {
  // Gestione periodica RDS
  if (millis() - lastRdsCheck > rdsInterval) {
    lastRdsCheck = millis();

    if (rx.getRdsReady()) {
      char *station = rx.getRdsStationName();
      char *text = rx.getRdsText();

      // 1. Aggiornamento Nome Stazione (Program Service - PS)
      if (station != nullptr && strlen(station) > 0) {
        String currentStation = String(station);
        if (currentStation != lastStationName) {
          lastStationName = currentStation;
          
          // Pulisci solo l'area rettangolare del nome stazione e ridisegna
          tft.fillRect(20, 85, 400, 35, TFT_BLACK);
          tft.setTextColor(TFT_CYAN, TFT_BLACK);
          tft.setTextSize(4);
          tft.drawString(lastStationName, 20, 85);
        }
      }

      // 2. Aggiornamento Radio Text (RT - Info brano/programma)
      if (text != nullptr && strlen(text) > 0) {
        String currentText = String(text);
        if (currentText != lastRadioText) {
          lastRadioText = currentText;
          
          // Pulisci l'area del testo scorrevole e ridisegna
          tft.fillRect(20, 155, 440, 30, TFT_BLACK);
          tft.setTextColor(TFT_YELLOW, TFT_BLACK);
          tft.setTextSize(2);
          tft.drawString(lastRadioText, 20, 155);
        }
      }
    }
  }

  // Qui continuerà la gestione degli encoder rotativi e delle altre sorgenti
}

```

---

### Ottimizzazioni per il Tutorial Didattico:

1. **Uso di `tft.fillRect()` mirato:** Anziché cancellare tutto lo schermo (causando sfarfallio visivo), il codice pulisce geometricamente solo la riga in cui cambia il testo.
2. **Confronto a stringhe (`currentStation != lastStationName`):** La chiamata al display avviene *solamente* quando il pacchetto RDS ricevuto dal chip I2C è nuovo o diverso dal precedente.
3. **Colori differenziati:** L'uso di colori distinti (es. ciano per il nome del canale ed etichetta grande, giallo per il testo descrittivo) rende l'interfaccia del display da 4 pollici estremamente leggibile anche a distanza.

---

Encoder 1 (Volume),Pin ESP32,Encoder 2 (Sintonia),Pin ESP32
CLK,GPIO 32,CLK,GPIO 27
DT,GPIO 33,DT,GPIO 14
SW (Pulsante),GPIO 4,SW (Pulsante),GPIO 13
VCC / GND,3.3V / GND,VCC / GND,3.3V / GND

---

Per gestire due encoder rotativi (uno per il volume e uno per la sintonia FM) su ESP32 senza perdere impulsi e senza sovraccaricare la CPU, il metodo migliore consiste nell'utilizzare i contatori a impulsi hardware interni dell'ESP32 tramite la libreria dedicata **`ESP32Encoder`**.

---

### Step 1: Collegamento Hardware (Wiring)

Ogni encoder standard è dotato di 5 pin: **CLK** (fase A), **DT** (fase B), **SW** (pulsante), **VCC** e **GND**. Collega i pin digitali evitando i pin riservati al bus SPI (display/SD) o I2C (radio FM).

| Encoder 1 (Volume) | Pin ESP32 | Encoder 2 (Sintonia) | Pin ESP32 |
| --- | --- | --- | --- |
| **CLK** | GPIO 32 | **CLK** | GPIO 27 |
| **DT** | GPIO 33 | **DT** | GPIO 14 |
| **SW (Pulsante)** | GPIO 4 | **SW (Pulsante)** | GPIO 13 |
| **VCC / GND** | 3.3V / GND | **VCC / GND** | 3.3V / GND |

*Verifica:* Apri il monitor seriale dopo il cablaggio e muovi l'asse di un encoder; se i pin sono corretti, non si verificano blocchi o riavvii spontanei dell'ESP32 causati da cortocircuiti su pin riservati.

---

### Step 2: Installazione della Libreria

1. Apri l'Arduino IDE.
2. Vai su **Strumenti > Gestione Librerie**.
3. Cerca e installa **`ESP32Encoder`** (scritta da *Madleech* / *Kevin Harrington*).

---

### Step 3: Codice C++ per la Gestione Contemporanea

Questo codice integrare i due encoder leggendo la posizione incrementale/decrementale ed elaborando la pressione dei pulsanti integrati.

```cpp
#include <Arduino.h>
#include <ESP32Encoder.h>
#include <Wire.h>
#include <RDA5807.h>

// Istanze degli encoder
ESP32Encoder volumeEncoder;
ESP32Encoder tuningEncoder;

// Istanza radio FM (per collegare la logica)
RDA5807 rx;

// Pin dei pulsanti degli encoder
const int pinButtonVol = 4;
const int pinButtonTun = 13;

// Variabili di stato per tracciare le variazioni
int64_t lastVolumeVal = 0;
int64_t lastTuningVal = 0;

void setup() {
  Serial.begin(115200);

  // Configurazione dei pin dei pulsanti con pull-up interno
  pinMode(pinButtonVol, INPUT_PULLUP);
  pinButtonTun, pinMode(pinButtonTun, INPUT_PULLUP);

  // Inizializzazione Encoder Volume (disabilita i pull-up interni se il modulo ha resistenze esterne)
  ESP32Encoder::useInternalWeakPullResistors = puType::up;
  volumeEncoder.attachHalfQuad(32, 33);
  volumeEncoder.setCount(10); // Volume iniziale di default (es. 10)

  // Inizializzazione Encoder Sintonia
  tuningEncoder.attachHalfQuad(27, 14);
  tuningEncoder.setCount(1051); // Frequenza iniziale 105.1 MHz (rappresentata come 1051)

  Serial.println("Encoder inizializzati con successo.");
}

void loop() {
  // 1. Gestione Encoder Volume
  int64_t currentVolume = volumeEncoder.getCount();
  if (currentVolume != lastVolumeVal) {
    // Limita il volume tra 0 e 15 (standard RDA5807)
    if (currentVolume < 0) { currentVolume = 0; volumeEncoder.setCount(0); }
    if (currentVolume > 15) { currentVolume = 15; volumeEncoder.setCount(15); }
    
    lastVolumeVal = currentVolume;
    Serial.printf("Volume modificato: %lld\n", currentVolume);
    // rx.setVolume((uint8_t)currentVolume); // Decommentare per applicare alla radio
  }

  // 2. Gestione Encoder Sintonia FM
  int64_t currentTuning = tuningEncoder.getCount();
  if (currentTuning != lastTuningVal) {
    // Limita la frequenza FM tra 87.5 MHz (875) e 108.0 MHz (1080)
    if (currentTuning < 875) { currentTuning = 875; tuningEncoder.setCount(875); }
    if (currentTuning > 1080) { currentTuning = 1080; tuningEncoder.setCount(1080); }

    lastTuningVal = currentTuning;
    Serial.printf("Frequenza FM modificata: %.1f MHz\n", (float)currentTuning / 10.0);
    // rx.setFrequency((uint16_t)currentTuning); // Decommentare per applicare alla radio
  }

  // 3. Gestione Pressione Pulsante Volume (es. Mute o cambio sorgente)
  if (digitalRead(pinButtonVol) == LOW) {
    Serial.println("Pulsante Volume premuto!");
    delay(200); // Debounce semplice via software
  }

  // 4. Gestione Pulsante Sintonia (es. Auto-ricerca stazioni)
  if (digitalRead(pinButtonTun) == LOW) {
    Serial.println("Pulsante Sintonia premuto!");
    delay(200);
  }

  delay(10); // Breve pausa per alleggerire il loop
}

```

*Verifica:* Ruotando lentamente l'encoder del volume o della sintonia, il Monitor Seriale deve mostrare in tempo reale l'incremento o il decremento numerico senza salti casuali o conteggi doppi dovuti ai rimbalzi meccanici (*bouncing*).

---

Il fenomeno del **rimbalzo meccanico (*bouncing*)** si verifica quando i contatti metallici di un pulsante o di un encoder si chiudono: prima di stabilizzarsi, generano una serie di micro-aperture e chiusure rapidissime che il microcontrollore potrebbe interpretare erroneamente come pressioni multiple.

Per risolverlo in modo pulito e **non bloccante** (senza cioè usare `delay()`, che bloccherebbe il resto del programma), si utilizza un controllo basato sulla funzione temporale `millis()`.

---

### Esempio di Codice: Debounce Non-Bloccante con `millis()`

Questo approccio verifica lo stato del pin e attende che sia stabile per un intervallo prestabilito (es. 50 millisecondi) prima di confermare la pressione.

```cpp
const int pinButton = 4; // Pin del pulsante dell'encoder
int buttonState = HIGH;          // Stato attuale letto
int lastButtonState = HIGH;    // Stato precedente letto
int stableButtonState = HIGH;  // Stato stabile confermato

unsigned long lastDebounceTime = 0;  
unsigned long debounceDelay = 50;    // Tempo di filtro in millisecondi (50ms)

void setup() {
  Serial.begin(115200);
  pinMode(pinButton, INPUT_PULLUP); // Attiva la resistenza di pull-up interna
}

void loop() {
  int reading = digitalRead(pinButton);

  // Se lo stato del pin è cambiato (per rumore o pressione reale)
  if (reading != lastButtonState) {
    lastDebounceTime = millis(); // Riavvia il timer di debounce
  }

  // Se è passato abbastanza tempo dall'ultimo cambio di stato
  if ((millis() - lastDebounceTime) > debounceDelay) {
    // Se lo stato stabile è diverso dalla lettura attuale, lo aggiorniamo
    if (reading != stableButtonState) {
      stableButtonState = reading;

      // Esegui l'azione solo se il pulsante è stato premuto (passaggio da HIGH a LOW con INPUT_PULLUP)
      if (stableButtonState == LOW) {
        Serial.println("Pulsante premuto con successo (filtrato)!");
      }
    }
  }

  lastButtonState = reading; // Memorizza la lettura corrente per il prossimo ciclo
}

```

---

### Alternativa Consigliata: La Libreria `Bounce2`

Se preferisci non scrivere la logica da zero, puoi utilizzare la libreria standard **`Bounce2`** (disponibile nel gestore librerie dell'Arduino IDE), che gestisce internamente il debounce con poche righe di codice:

```cpp
#include <Bounce2.h>

const int pinButton = 4;
Bounce debouncer = Bounce();

void setup() {
  Serial.begin(115200);
  pinMode(pinButton, INPUT_PULLUP);
  
  // Associa il pin alla libreria e imposta il tempo di debounce a 50ms
  debouncer.attach(pinButton);
  debouncer.interval(50); 
}

void loop() {
  debouncer.update(); // Aggiorna lo stato del pulsante

  // Rileva il fronte di discesa (pressione)
  if (debouncer.fell()) {
    Serial.println("Pulsante premuto (tramite Bounce2)!");
  }
}

```

Per unire la gestione degli input fisici (encoder e pulsanti) con la grafica del display TFT in tempo reale ed evitare sfarfallii (*flicker*), la strategia migliore è seguire un approccio **basato su eventi e variazioni di stato (`change detection`)**: il display viene aggiornato **soltanto** quando l'utente muove fisicamente un encoder o preme un pulsante.

Di seguito trovi un esempio completo e strutturato che unisce la lettura dei due encoder, il controllo della radio FM e l'aggiornamento mirato del display TFT.

---

### Esempio di Codice C++ Integrato (ESP32 + Encoder + FM + TFT)

```cpp
#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <ESP32Encoder.h>
#include <RDA5807.h>
#include <Bounce2.h>

// Istanze delle librerie
TFT_eSPI tft = TFT_eSPI();
ESP32Encoder volumeEncoder;
ESP32Encoder tuningEncoder;
RDA5807 rx;

// Pulsanti degli encoder
const int pinButtonVol = 4;
const int pinButtonTun = 13;
Bounce debouncerVol = Bounce();
Bounce debouncerTun = Bounce();

// Variabili di cache per tracciare i cambiamenti di stato
int64_t lastVolumeVal = -1;
int64_t lastTuningVal = -1;
String lastStationName = "---";
String lastRadioText = "Pronto per l'ascolto...";
unsigned long lastRdsCheck = 0;

void setup() {
  Serial.begin(115200);

  // 1. Inizializzazione I2C (SDA: 21, SCL: 22)
  Wire.begin(21, 22);

  // 2. Inizializzazione Display TFT
  tft.init();
  tft.setRotation(1); // Orizzontale
  tft.fillScreen(TFT_BLACK);

  // Disegno interfaccia statica iniziale
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextSize(2);
  tft.drawString("ESP32 DIY RADIO", 20, 10);
  
  tft.setTextSize(1);
  tft.drawString("FREQUENZA:", 20, 50);
  tft.drawString("VOLUME:", 20, 100);
  tft.drawString("STAZIONE (RDS):", 20, 150);
  tft.drawString("RADIO TEXT:", 20, 210);

  // 3. Inizializzazione Encoder
  ESP32Encoder::useInternalWeakPullResistors = puType::up;
  volumeEncoder.attachHalfQuad(32, 33);
  volumeEncoder.setCount(8);  // Volume iniziale

  tuningEncoder.attachHalfQuad(27, 14);
  tuningEncoder.setCount(1051); // 105.1 MHz iniziali

  // 4. Inizializzazione Pulsanti con Bounce2
  pinMode(pinButtonVol, INPUT_PULLUP);
  pinMode(pinButtonTun, INPUT_PULLUP);
  debouncerVol.attach(pinButtonVol);
  debouncerVol.interval(50);
  debouncerTun.attach(pinButtonTun);
  debouncerTun.interval(50);

  // 5. Inizializzazione Modulo FM
  rx.setup();
  rx.setFrequency(1051);
  rx.setVolume(8);
  rx.setRds(true);
}

void loop() {
  // --- 1. GESTIONE ENCODER VOLUME ---
  int64_t currentVolume = volumeEncoder.getCount();
  if (currentVolume < 0) { currentVolume = 0; volumeEncoder.setCount(0); }
  if (currentVolume > 15) { currentVolume = 15; volumeEncoder.setCount(15); }

  if (currentVolume != lastVolumeVal) {
    lastVolumeVal = currentVolume;
    rx.setVolume((uint8_t)currentVolume);

    // Aggiornamento grafico mirato del volume sul TFT
    tft.fillRect(120, 95, 100, 25, TFT_BLACK);
    tft.setTextColor(TFT_GREEN, TFT_BLACK);
    tft.setTextSize(2);
    tft.drawString(String(currentVolume) + " / 15", 120, 98);
  }

  // --- 2. GESTIONE ENCODER SINTONIA ---
  int64_t currentTuning = tuningEncoder.getCount();
  if (currentTuning < 875) { currentTuning = 875; tuningEncoder.setCount(875); }
  if (currentTuning > 1080) { currentTuning = 1080; tuningEncoder.setCount(1080); }

  if (currentTuning != lastTuningVal) {
    lastTuningVal = currentTuning;
    rx.setFrequency((uint16_t)currentTuning);

    // Aggiornamento grafico mirato della frequenza sul TFT
    float freqMHz = (float)currentTuning / 10.0;
    tft.fillRect(150, 45, 150, 25, TFT_BLACK);
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.setTextSize(2);
    tft.drawString(String(freqMHz, 1) + " MHz", 150, 48);
  }

  // --- 3. GESTIONE PULSANTI ---
  debouncerVol.update();
  if (debouncerVol.fell()) {
    Serial.println("Pulsante Volume premuto: cambio sorgente o Mute");
    // Azione personalizzata (es. Mute audio)
  }

  debouncerTun.update();
  if (debouncerTun.fell()) {
    Serial.println("Pulsante Sintonia premuto: avvio ricerca automatica");
    // Azione personalizzata (es. Auto-seek)
  }

  // --- 4. GESTIONE RDS (Aggiornamento periodico non bloccante) ---
  if (millis() - lastRdsCheck > 500) {
    lastRdsCheck = millis();

    if (rx.getRdsReady()) {
      char *station = rx.getRdsStationName();
      char *text = rx.getRdsText();

      // Aggiornamento Nome Stazione RDS
      if (station != nullptr && strlen(station) > 0) {
        String currStation = String(station);
        if (currStation != lastStationName) {
          lastStationName = currStation;
          tft.fillRect(20, 175, 400, 25, TFT_BLACK);
          tft.setTextColor(TFT_YELLOW, TFT_BLACK);
          tft.setTextSize(2);
          tft.drawString(lastStationName, 20, 175);
        }
      }

      // Aggiornamento Radio Text
      if (text != nullptr && strlen(text) > 0) {
        String currText = String(text);
        if (currText != lastRadioText) {
          lastRadioText = currText;
          tft.fillRect(20, 235, 440, 25, TFT_BLACK);
          tft.setTextColor(TFT_ORANGE, TFT_BLACK);
          tft.setTextSize(1);
          tft.drawString(lastRadioText, 20, 238);
        }
      }
    }
  }
}

```

---

### Regole d'Oro per la Grafica in Tempo Reale su ESP32

1. **Mai usare `tft.fillScreen()` nel loop principale:** Causa un fastidioso sfarfallio bianco o nero a ogni ciclo. Cancella e ridisegna **solo** il piccolo rettangolo (`tft.fillRect`) contenente il valore numerico o il testo che sta cambiando.
2. **Uso della Cache (`lastValue`):** Il codice confronta il valore attuale con l'ultimo memorizzato. Se non ci sono variazioni, il blocco di disegno viene completamente saltato, azzerando il carico sulla CPU.

---

Per leggere file FLAC da una scheda MicroSD e inviare i metadati al display TFT con un ESP32, si sfrutta la libreria **`Audio`** (di *schreibfaul1*), che supporta nativamente la decodifica dei file FLAC (richiede la PSRAM) e la gestione dei tag interni. La scheda MicroSD condivide lo stesso bus SPI del display TFT, utilizzando pin di Chip Select separati.

Ecco la procedura guidata passo-passo per implementare l'integrazione hardware e software.

1. **Configurare i collegamenti SPI condivisi:** Hardware SPI.
Collega il modulo MicroSD e il display TFT sullo stesso bus SPI dell'ESP32, assegnando pin di Chip Select (CS) indipendenti per evitare conflitti di comunicazione.

* **MOSI:** GPIO 23
* **MISO:** GPIO 19
* **SCK:** GPIO 18
* **CS Display (TFT):** GPIO 15
* **CS MicroSD (SD):** GPIO 5
*Verification:* Inserendo la MicroSD formattata in FAT32, il monitor seriale conferma l'avvenuto montaggio del file system senza errori di timeout SPI.


2. **Inizializzare il File System e la Libreria Audio:** Setup Software.
Nel codice di inizializzazione (`setup`), avvia la scheda MicroSD e configura la libreria `Audio` associandola al DAC I2S (es. PCM5102A) per l'uscita sonora unificata.

* Inizializza `SD.begin(5)`.
* Configura l'uscita I2S con `audio.setPinout(BCLK, LRC, DIN)`.
* Imposta il volume iniziale con `audio.setVolume(10)`.
*Verification:* L'ESP32 si avvia correttamente e individua i file musicali presenti nella directory principale della MicroSD.


3. **Avviare la riproduzione del file FLAC:** Controllo tracce.
Richiama la funzione di lettura del file audio passando il percorso della MicroSD (es. `/brano.flac`). La libreria gestisce autonomamente il buffer di decodifica grazie alla PSRAM dell'ESP32.

* Utilizza il comando `audio.connecttoFS(SD, "/brano.flac");` all'interno del loop o alla pressione di un pulsante.
*Verification:* L'audio viene riprodotto in modo fluido attraverso il DAC I2S senza interruzioni o blocchi di sistema.


4. **Intercettare i metadati e aggiornare il TFT:** Callback Metadati.
Sfrutta le funzioni di callback integrate nella libreria `Audio` (come `audio_id3artist` e `audio_id3title`) per catturare automaticamente le informazioni del file FLAC e stamparle sul display TFT.

* Aggiorna solo l'area di testo dedicata sul display con `tft.drawString()` quando una nuova stringa viene ricevuta.
*Verification:* Il display TFT mostra istantaneamente il titolo del brano e l'artista non appena il file FLAC viene avviato.


---

### Esempio di Codice C++ (Integrazione MicroSD + Audio FLAC + TFT)

```cpp
#include <Arduino.h>
#include <WiFi.h>
#include <SD.h>
#include <SPI.h>
#include <Audio.h>
#include <TFT_eSPI.h>

// Definizione dei pin SPI e Audio
#define SD_CS     5
#define TFT_CS    15
#define I2S_BCLK  27
#define I2S_LRC   26
#define I2S_DOUT  25

// Istanze delle librerie
Audio audio;
TFT_eSPI tft = TFT_eSPI();

void setup() {
  Serial.begin(115200);

  // Disattiva il Wi-Fi per risparmiare risorse se si usa solo la SD
  WiFi.mode(WIFI_OFF);

  // Inizializzazione SPI e MicroSD
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
  if (!SD.begin(SD_CS)) {
    Serial.println("Errore: MicroSD non rilevata!");
    return;
  }

  // Inizializzazione Display TFT
  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextSize(2);
  tft.drawString("LETTORE FLAC SD", 20, 10);

  // Configurazione Audio I2S
  audio.setPinout(I2S_BCLK, I2S_LRC, I2S_DOUT);
  audio.setVolume(12); // Volume da 0 a 21

  // Avvia la riproduzione di un file FLAC di esempio dalla SD
  audio.connecttoFS(SD, "/test_audio.flac");
}

void loop() {
  // Gestione continua del buffer audio (obbligatorio per la libreria Audio)
  audio.loop();
}

// --- CALLBACK DELLA LIBRERIA AUDIO PER I METADATI ---

void audio_id3artist(const char *info) {
  Serial.printf("Artista: %s\n", info);
  tft.fillRect(20, 60, 440, 30, TFT_BLACK);
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.drawString(info, 20, 60);
}

void audio_id3title(const char *info) {
  Serial.printf("Titolo: %s\n", info);
  tft.fillRect(20, 110, 440, 30, TFT_BLACK);
  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.drawString(info, 20, 110);
}

```