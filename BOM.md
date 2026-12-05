Per passare dal mockup su Wokwi alla **distinta base (BOM) fisica** per l'ESP32-S3, la strategia migliore per ridurre il cablaggio e risparmiare preziosi pin GPIO consiste nell'usare **moduli aggregati**.

Il collo di bottiglia principale dell'ESP32-S3 è infatti il numero di pin necessari se si usa un display RGB parallelo (che da solo richiede 16–20 GPIO).

---

### 1. Componenti Aggregati Consigliati (Soluzione Ottimizzata)

Scegliendo schede integrate, riduci il progetto da circa 10 moduli separati a **3-4 blocchi principali**:

| Blocco Funzionale | Soluzione Aggregata Consigliata | Cosa integra già a bordo | Vantaggio principale |
| --- | --- | --- | --- |
| **MCU + Display + Touch + SD** | **ESP32-S3-Touch-LCD-4.3** (Waveshare) oppure **Sunton ESP32-8048S043** | ESP32-S3 (16MB Flash / 8MB PSRAM), TFT 4.3" IPS RGB 800×480, Touch capacitivo I2C, Slot MicroSD, USB-C OTG | Elimina oltre 25 collegamenti manuali; PSRAM e bus RGB già sbrogliati ad alta velocità |
| **Audio Codec + Amplificatore** | **ESP32-Audio-Kit** (Ai-Thinker) *oppure* modulo **ES8388 Breakout con amp** | Codec I2S **ES8388**, ingresso Line-In (per l'FM), uscita cuffie, amplificatore stereo Classe D (2×3W) | Gestisce sia l'ingresso analogico dell'FM che il DAC I2S per MP3/FLAC |
| **Tuner FM / RDS** | Modulo **Si4703** (o **Si4705** breakout) | Ricevitore FM stereo, decodificatore RDS hardware, amplificatore cuffie/linea | Controllo via I2C (solo 2 pin condivisi col touch); uscita audio diretta verso Line-In dell'ES8388 |
| **Controlli Fisici** | **2× Encoder EC11 con pulsante** + **4× Tasti tattili** (su basetta millefori o PCB) | Rotazione + pressione integrata negli encoder | Riduce i pulsanti fisici necessari (gli encoder fanno già da *OK/Select* e *Mute/Play*) |

---

### 2. Elenco Dettagliato (BOM) per Assemblaggio Modulare

Se preferisci assemblare i singoli blocchi mantenendo la massima flessibilità (ad esempio per sostituire il display o l'amplificatore):

#### **Core & Display**

* **1× Scheda ESP32-S3-DevKitC-1 N16R8:** Versione con **16 MB Flash** e **8 MB PSRAM Octal** (fondamentale per bufferizzare flussi FLAC, decodificare copertine JPEG/PNG e gestire il framebuffer del display da 4.3").
* **1× Display TFT 4.3" IPS (800×480) con interfaccia RGB parallela:** Preferibilmente con controller **ST7262** e touch capacitivo **GT911** (I2C) + adattatore/connettore FPC 40 pin. *(Nota: se usi una scheda integrata come la Waveshare 4.3", questo punto e il precedente sono un unico pezzo).*

#### **Sezione Audio & Radio**

* **1× Modulo Codec Audio ES8388:** Dotato di bus I2S (MCLK, BCLK, WS, DOUT, DIN), controllo I2C e ingresso **LIN1/RIN1** per collegare l'uscita analogica del chip FM.
* **1× Modulo Radio FM Si4703 (o Si4705):** Collegato in I2C all'ESP32-S3. Il cavo audio jack/pinout del Si4703 funge anche da antenna FM (oppure va saldato un filo da ~75 cm sul pin antenna).
* **1× Amplificatore Stereo PAM8403 o MAX98357A:** Se usi il modulo ES8388 nudo senza stadio di potenza, un piccolo **PAM8403** (3W+3W) pilota direttamente due altoparlanti da 4Ω.
* **2× Altoparlanti Full-Range 4Ω 3W:** Con cassa armonica chiusa per una buona resa vocale.

#### **Storage, Orologio & Controlli**

* **1× Slot MicroSD SPI / SDMMC:** Già incluso nella maggior parte dei display TFT o schede dev. Usa una MicroSD Classe 10 formattata in FAT32 per reggere lo streaming FLAC e la registrazione simultanea.
* **1× Modulo RTC DS3231 + batteria CR2032:** Mantiene l'ora esatta per le **registrazioni programmate** anche in assenza di Wi-Fi/NTP. Condivide lo stesso bus I2C di Touch, ES8388 e Si4703.
* **2× Encoder rotativi EC11 (20 scatti) con pulsante integrato:**
* *Encoder 1:* Sintonia FM / Navigazione menu / Pressione = Conferma o Play/Pausa.
* *Encoder 2:* Volume / Scorrimento liste / Pressione = Mute o Tono 1 kHz in Debug.


* **4× Pulsanti tattili (12×12 mm con cappuccio):** Dedicati a `MODE`, `REC`, `PRESET`, `BACK/DEBUG` (pressione breve = Back, pressione lunga 2s = Menu Debug, risparmiando 1 pin).

#### **Alimentazione**

* **1× Convertitore Step-Down (Buck) 5V 3A:** L'ESP32-S3 con Wi-Fi attivo, retroilluminazione display 4.3" e amplificatore audio al massimo volume può avere picchi fino a **1.2A – 1.5A**. Evita di alimentare display e amplificatore dal regolatore 3.3V integrato nella devboard.

---

### 3. Mappa Ottimizzata del Bus I2C Condiviso

Per risparmiare pin sull'ESP32-S3, tutti i sensori e controller ausiliari lavorano sugli stessi **2 pin I2C** (`SDA` e `SCL`) poiché hanno indirizzi diversi:

| Dispositivo | Indirizzo I2C | Funzione |
| --- | --- | --- |
| **ES8388** | `0x10` | Configurazione volume, routing Line-In (FM) vs I2S (MP3/Web) |
| **Si4703 / Si4705** | `0x10` o `0x63` | Controllo sintonia FM e lettura registri RDS *(verificare jumper indirizzo per evitare conflitto `0x10` con ES8388)* |
| **Touch GT911** | `0x5D` o `0x14` | Coordinate touch screen |
| **RTC DS3231** | `0x68` | Orologio per timer registrazioni |

> **Nota tecnica importante:** Il chip **Si4703** usa di default l'indirizzo I2C `0x10`, che è lo stesso dell'**ES8388**. Nella versione **Si4705** puoi cambiare indirizzo tramite il pin `SEN` (`0x11` o `0x63`), oppure puoi mettere uno dei due su un secondo bus I2C dell'ESP32-S3 (che supporta due controller I2C hardware indipendenti).