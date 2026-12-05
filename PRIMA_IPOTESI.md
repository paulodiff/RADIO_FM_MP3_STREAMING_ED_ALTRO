# Valutazione della prima ipotesi

**Giudizio generale:** il progetto è fattibile e ottimo come tutorial, ma così com'è è troppo ambizioso per un solo ESP32 su breadboard. Quasi tutte le criticità si risolvono con tre scelte: quale ESP32, come gestire l'USB e come costruire il percorso audio.

## Criticità principali

### 1. Scelta dell'ESP32 (la più importante)
- **ESP32 classico (WROOM):** poca RAM, niente PSRAM nei moduli base. Con display grande, decodifica FLAC, streaming HTTPS e registrazione insieme va in difficoltà.
- **ESP32-S3 con PSRAM (8 MB) e 16 MB di flash:** è la scelta consigliata. Ha USB nativo, più RAM e più potenza.
- **ESP32-S3 con USB OTG:** serve per l'host USB. L'ESP32 classico non ce l'ha.

### 2. USB come sorgente e destinazione
- Leggere/scrivere una chiavetta (USB Mass Storage host) è supportato su S3, ma è **poco maturo**, più complesso dei file su SD e con poche librerie pronte.
- Servono alimentazione 5 V adeguata e gestione dell'inserimento/rimozione a caldo.
- **Consiglio:** per la prima versione usare solo la MicroSD e aggiungere l'USB come fase 2.

### 3. Radio FM + RDS
- ESP32 non ha un ricevitore FM: serve un modulo esterno (es. **Si4703** o **Si4705**, **RDA5807**, **TEA5767**).
- Per un RDS completo conviene il **Si4703/Si4705**: il TEA5767 non decodifica l'RDS e l'RDA5807 lo fa in modo meno affidabile.
- Il modulo ha **uscita audio analogica**, quindi il flusso FM arriva come segnale analogico, non come dati digitali.
- Serve un'**antenna** (spesso il cavo delle cuffie o uno stilo): la ricezione su breadboard può essere pessima per via dei disturbi.

### 4. "Stessa uscita hardware per tutti i flussi audio"
È la criticità architetturale più importante, perché le sorgenti sono di due tipi:
- **Digitali** (MP3, FLAC, streaming): l'ESP32 decodifica e produce I2S.
- **Analogica** (FM): arriva già come audio analogico.

Soluzioni:
- **A. DAC/codec I2S con ingresso analogico (es. ES8388, WM8978):** l'FM entra nell'ADC del codec e tutto esce dalla stessa uscita. È la soluzione più elegante e adatta al tutorial.
- **B. Mixer/multiplexer analogico (es. 4066, 74HC4053):** commuta tra DAC I2S e FM. È semplice ed economico, ma meno "pulito".
- **C. ADC dell'ESP32:** da evitare, perché è rumoroso e poco lineare.

Conviene la soluzione A (**ES8388**) o un'equivalente. Se l'FM passa dal codec, il volume può essere unico e digitale.

### 5. Registrazione dello streaming "ad alta qualità"
- Non è una registrazione audio: si **salva il flusso così com'è** (MP3/AAC/Ogg dalla radio), senza ricodificare. Così la qualità è identica all'originale ed è molto più leggero per l'ESP32.
- Criticità: scrivere su SD mentre si ascolta e si aggiorna il display richiede **buffer in PSRAM** e un task dedicato.
- La scrittura su SD ha picchi di latenza (le SD economiche possono bloccarsi per centinaia di ms): servono schede di buona qualità e buffer grandi.
- La programmazione richiede un **orologio affidabile**: sincronizzazione NTP via Wi-Fi, o un modulo **RTC** (DS3231) se non c'è rete.
- Vanno gestiti: spazio disco, file spezzati a intervalli (es. un file ogni ora), riconnessioni dopo la perdita di rete, stream HTTPS.
- Ascoltare una sorgente e registrarne un'altra **contemporaneamente** va decisamente rimandato.

### 6. FLAC
- Il FLAC consuma più CPU e RAM dell'MP3 e può essere problematico a 24 bit / 96 kHz. Conviene dichiarare un limite (es. **16 bit / 44,1-48 kHz**).
- Le librerie sono meno diffuse (es. **ESP32-audioI2S**, che gestisce anche FLAC, copertine e tag, ma con limiti).
- Le copertine album ad alta risoluzione vanno ridimensionate: il decoder JPEG consuma RAM.

### 7. Display TFT da 4" o più
- Serve un display con interfaccia **parallela 8/16 bit** o **RGB**, oppure SPI veloce; con SPI un 4" a 480×320 è accettabile ma l'aggiornamento è lento.
- Un display grande **occupa molti GPIO** e sulla breadboard i fili lunghi creano problemi di segnale.
- Con tutti i moduli (display, SD, FM, codec, encoder, pulsanti, USB) **i pin non bastano**: va fatta subito una tabella dei pin.
- I conflitti più comuni: pin dello strapping di avvio, pin riservati alla PSRAM sull'S3, bus SPI condiviso tra display e SD.
- Si consiglia **LVGL** o **LovyanGFX** per la grafica; LVGL richiede più RAM ma dà una GUI molto più curata.
- Una versione con display **già integrato** su scheda ESP32-S3 (es. serie Waveshare/Elecrow/Makerfabs da 4,3"–5") semplifica molto il montaggio e riduce i fili.

### 8. Avvio "rapidissimo"
- Wi-Fi, NTP, SD, display e stato salvato si possono inizializzare **in parallelo** con task diversi.
- Si avvia subito l'interfaccia e si collega il Wi-Fi in background.
- Evitare scansioni SD complete all'avvio: usare un **indice/cache** dei brani.
- L'avvio sotto ~2 secondi è realistico; con il Wi-Fi e lo streaming tipicamente servono qualche secondo in più.

### 9. Salvataggio dell'ultimo stato
- Usare **NVS/Preferences** per i parametri piccoli (fonte, volume, stazione, brano).
- **Scrivere solo quando qualcosa cambia** (con ritardo/debounce), non "allo spegnimento": su una radio senza batteria non c'è un vero segnale di spegnimento, e un taglio di corrente durante la scrittura può corrompere i dati.
- Per la posizione dentro il brano è meglio salvarla ogni tot secondi, non all'ultimo istante.

### 10. Alimentazione e rumore
- Wi-Fi, display e codec generano disturbi e picchi di corrente: servono **alimentazione stabile (5 V ≥ 1–2 A)**, condensatori di disaccoppiamento e una massa ben fatta.
- Su breadboard il rumore sull'audio e sull'FM sarà sicuramente presente: **va messo in conto** nel tutorial e non va scambiato per un errore del software.
- Un altoparlantino per debug con un piccolo amplificatore (es. PAM8403 o MAX98357A) è sufficiente. Attenzione: "senza amplificazione" significa che l'uscita principale è a livello linea, ma per il debug serve comunque un minimo di amplificazione.

### 11. Complessità del software
Tutte le funzioni insieme in un unico firmware rischiano di diventare difficili da leggere, e il progetto serve anche come **tutorial**:
- Strutturare il codice a **moduli indipendenti** (sorgente, UI, storage, rete, impostazioni).
- Usare **FreeRTOS** con compiti ben separati (audio, UI, rete, I/O storage) e priorità chiare.
- Definire una piccola **macchina a stati** per le sorgenti (FM / File / Web / Registrazione).
- Fissare **framework e versione** (ESP-IDF o Arduino core 3.x) e non cambiarli: le librerie audio cambiano molto tra versioni.

### 12. Aspetti legali
- Registrare uno streaming per uso personale va bene nella maggior parte dei casi, ma i termini di alcuni servizi vietano la registrazione e la ridistribuzione. Conviene limitarsi a web radio libere.

## Architettura consigliata

| Blocco | Componente suggerito |
|---|---|
| MCU | ESP32-S3 (PSRAM 8 MB, flash 16 MB) |
| Audio out | Codec I2S con ingresso analogico (ES8388) |
| FM/RDS | Si4703 o Si4705 → ingresso linea del codec |
| Display | TFT 4"–4,3" (meglio parallelo/RGB) |
| Storage | MicroSD (SDMMC a 4 bit se possibile); USB in fase 2 |
| Controlli | 2 encoder + 4–6 pulsanti |
| Debug | Altoparlante piccolo + mini amplificatore + log seriale |
| Orologio | NTP (+ RTC DS3231 opzionale) |
| Stato | NVS |

## Menu di debug (ottima idea)
Pagina con test indipendenti per: display, touch/encoder/pulsanti, SD (lettura/scrittura/velocità), USB, Wi-Fi (RSSI, IP, DNS), NTP, FM (frequenza, segnale, RDS grezzo), codec (tono di prova 1 kHz), RAM/PSRAM libere, temperatura, versione firmware, log.

## Funzioni evolutive
- **Fase 2:** USB host, copertine album, equalizzatore, playlist (M3U), sleep timer, sveglia.
- **Fase 3:** DAB+ (modulo dedicato, es. Si468x), interfaccia web per configurare preset e scaricare le registrazioni, aggiornamento OTA.
- **Altre idee:** Bluetooth A2DP in uscita, controllo da app/telefono (MQTT, Home Assistant, AirPlay/DLNA), scrobbling, visualizzatore spettro/VU, ricerca web radio (radio-browser.info), registrazione dell'FM tramite l'ADC del codec, ricerca automatica delle stazioni FM con memorizzazione.

## Un punto da chiarire
Nelle versioni precedenti del brief avevi indicato **DAB** e un **PCB dedicato**, mentre quest'ultima versione parla di **breadboard** e non cita il DAB. Io ho considerato il DAB come evoluzione futura e il PCB come passo successivo alla breadboard: dimmi se la priorità è cambiata.

## Ordine di sviluppo suggerito
1. Display + encoder + menu di debug
2. SD + file player MP3
3. Codec I2S e uscita unica
4. Web radio
5. FM + RDS
6. Salvataggio stato e avvio rapido
7. Registrazione programmata
8. FLAC, copertine, USB

Se vuoi, il prossimo passo può essere la **tabella dei pin** per un ESP32-S3 con questi moduli, oppure la **struttura del firmware** a moduli e task.