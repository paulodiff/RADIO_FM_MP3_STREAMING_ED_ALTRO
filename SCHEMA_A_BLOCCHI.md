Ecco la guida riassuntiva finale e lo schema architetturale completo per assemblare la tua **Radio DIY con ESP32**, integrando tutte le funzioni sviluppate (FM con RDS, lettore FLAC/MP3 da MicroSD, streaming internet, display TFT ampio, controlli a encoder e registrazione programmata).

---

## Schema Architetturale a Blocchi

Il sistema si basa su un'architettura modulare gestita dall'ESP32, in cui tutte le sorgenti audio convergono su un'**unica uscita hardware (DAC I2S)**:

* **Core & Persistenza:** ESP32 (con PSRAM) + Memoria NVS (per il salvataggio istantaneo dell'ultimo setup: volume, frequenza, sorgente attiva).
* **Sorgenti Audio (Unificate su bus I2S):**
* *Radio FM + RDS:* Modulo RDA5807M (via I2C) per la ricezione e la decodifica dei dati del brano/emittente.
* *File Locali:* Scheda MicroSD (via SPI) per la riproduzione di file FLAC e MP3 ad alta fedeltà.
* *Streaming & Registrazione:* Connessione Wi-Fi per Web Radio, sincronizzazione oraria NTP e salvataggio programmato su SD.


* **Interfaccia Utente (UI):**
* *Display:* TFT da 4+ pollici (SPI) con aggiornamento grafico mirato per evitare sfarfallii.
* *Controlli Fisici:* 2x Encoder rotativi (Volume e Sintonia/Menu) dotati di debounce software e pulsanti multifunzione.


* **Uscita Audio:** DAC I2S (PCM5102A) per l'uscita di linea o altoparlante di debug.

---

## Guida Rapida all'Assemblaggio su Breadboard

1. **Alimentazione e Cablaggio Base:** Fase 1.
Posiziona l'ESP32 sulla breadboard e collega i rail di alimentazione a 3.3V e GND. Assicurati di utilizzare una fonte di alimentazione stabile (es. un modulo di alimentazione per breadboard o USB dedicata) per sostenere i consumi del display e del Wi-Fi.


2. **Bus SPI Condiviso (Display e MicroSD):** Fase 2.
Collega il display TFT e il modulo MicroSD condividendo le linee del bus SPI, ma separando i pin di Chip Select (CS):

* **MOSI:** GPIO 23 | **MISO:** GPIO 19 | **SCK:** GPIO 18
* **CS Display:** GPIO 15 | **CS MicroSD:** GPIO 5


3. **Bus I2C (FM/RDS) e I2S (Audio):** Fase 3.
Collega il modulo radio FM RDA5807M al bus I2C (SDA: GPIO 21, SCL: GPIO 22) e il DAC audio PCM5102A ai pin I2S (BCLK: GPIO 27, LRC: GPIO 26, DIN: GPIO 25).


4. **Controlli e Test del Sistema:** Fase 4.
Collega gli encoder rotativi ai pin digitali configurati con pull-up interno. Carica il firmware di test per verificare la reattività dei comandi, l'avvio rapido e il corretto ripristino dello stato dalla memoria NVS.


---