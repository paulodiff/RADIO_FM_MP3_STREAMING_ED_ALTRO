# Valutazione dell'architettura software con FreeRTOS

FreeRTOS è la scelta giusta per questo progetto: audio, rete, display e registrazione hanno esigenze di tempo diverse e vanno separati. Il rischio è l'eccesso opposto, cioè creare un task per ogni funzione. Per un progetto da tutorial conviene un modello **semplice, con pochi task e un solo punto di comando**.

## Principio guida: il controller al centro

Tutti i task comunicano tramite **code di eventi** con un unico "controller" (la macchina a stati). Nessun task chiama direttamente le funzioni di un altro.

```
 [Input]──┐                         ┌──► [UI/LVGL]
 [Rete]───┼──► Coda eventi ──► [Controller] ──► Coda comandi ──► [Audio]
 [Timer]──┤        (FSM)             │                         ──► [Recorder]
 [Storage]┘                          └──► [Settings/NVS]
```

- Gli input producono eventi ("encoder +1", "pulsante OK", "Wi-Fi connesso", "fine brano").
- Il controller decide, cambia stato e invia comandi.
- La UI **non** comanda l'audio: invia un evento e mostra lo stato che riceve.

Questo rende il codice leggibile, testabile (si possono simulare gli eventi dal menu di debug) e adatto a un tutorial.

## Task consigliati

| Task | Core | Priorità | Stack indicativo | Compito |
|---|---|---|---|---|
| **Audio** (decodifica + I2S) | 1 | Alta | 8–16 KB | MP3/FLAC/stream → I2S. Non deve mai restare senza dati |
| **Net/Stream** | 0 | Medio-alta | 6–8 KB | Download HTTP nel buffer, riconnessioni, metadati ICY |
| **Recorder** | 0 | Media | 4–6 KB | Svuota il buffer su file; rotazione file |
| **UI** (LVGL) | 1 | Media | 8–12 KB | Disegno e aggiornamento schermo |
| **Controller** | 1 | Medio-bassa | 4 KB | FSM, riceve eventi, invia comandi |
| **Input** | 1 | Medio-alta | 2–3 KB | Encoder (PCNT/ISR), debounce pulsanti → eventi |
| **Storage/Indice** | 0 | Bassa | 6 KB | Scansione SD, indice brani, preset, tag |
| **Scheduler** | 0 | Bassa | 3 KB | Programmazione registrazioni (NTP/RTC) |
| **Settings** | 0 | Bassa | 3 KB | Salvataggio NVS ritardato |
| **Debug** | 0 | Bassa | 4 KB | Log, statistiche, test (attivo solo se richiesto) |

I valori di priorità e stack sono punti di partenza: vanno misurati.

**Nota sull'FM:** il modulo FM non richiede un task di decodifica. Basta una piccola funzione periodica del controller (o un task molto leggero) che legge frequenza, segnale e RDS via I2C. Tra le sorgenti l'FM è la più semplice per il software.

## Punti di forza dell'impostazione
- **Separazione per criticità temporale:** l'audio ha la priorità più alta e non può essere disturbato da display o SD.
- **Rete e audio su core diversi:** il Wi-Fi sul core 0 (dove gira lo stack di sistema) e l'audio sul core 1 riducono i glitch.
- **Eventi invece di variabili globali:** evita condizioni di gara e rende chiaro cosa succede.
- **Controller unico:** il comportamento è descritto in un solo punto, e il salvataggio dell'ultimo stato diventa naturale (si salva a ogni cambio di stato).

## Criticità specifiche

### 1. Accesso concorrente alla SD (la più insidiosa)
Player, recorder, indice, preset e log usano tutti la stessa scheda. Senza coordinamento si hanno blocchi e file corrotti.
- Usare un **mutex** sul filesystem, oppure meglio un **task storage unico** che esegue le richieste ricevute da una coda.
- Se il display usa lo stesso bus SPI della SD, serve anche un mutex per il bus: meglio usare **SDMMC** (bus dedicato) e tenere il display separato.
- Le scritture del recorder vanno fatte **a blocchi grandi** (es. 16–32 KB) e mai riga per riga.

### 2. Scritture in flash/NVS e cache
Quando si scrive in NVS la cache della flash viene sospesa per brevi istanti: gli accessi alla PSRAM e il codice non in IRAM si fermano. Può causare piccoli "buchi" nell'audio.
- Il buffer di uscita I2S (DMA) deve stare in **RAM interna** e avere un margine sufficiente.
- Salvare le impostazioni **solo quando cambiano** e con un ritardo, non durante momenti critici.

### 3. LVGL non è thread-safe
Tutte le chiamate a LVGL devono avvenire dal task UI, oppure sotto mutex. Gli altri task inviano **messaggi** alla UI, non modificano i widget.

### 4. Buffer e memoria
- Buffer di rete e recorder in **PSRAM** (ring buffer / `StreamBuffer`), ma i buffer DMA e le strutture dei task critici in RAM interna.
- Evitare allocazioni dinamiche continue (`malloc/free` nei task): frammentano l'heap e dopo ore di funzionamento causano errori. Preallocare all'avvio.
- Controllare lo stack con `uxTaskGetStackHighWaterMark()` e tenere circa il 25% di margine.

### 5. Priorità e inversione di priorità
- Evitare troppe priorità diverse: bastano 3–4 livelli.
- I mutex FreeRTOS gestiscono l'ereditarietà di priorità, ma i semafori binari no: usare i mutex per le risorse condivise.
- Nessun task a priorità alta deve restare in attesa di una risorsa tenuta da uno a bassa priorità per tempi lunghi (es. l'audio che aspetta la SD occupata dall'indicizzazione).

### 6. Watchdog e tempi di attesa
- Non usare `delay` bloccanti lunghi: attendere sulle **code con timeout**.
- Le operazioni di rete devono avere timeout espliciti, altrimenti un server che non risponde blocca il task.
- Il watchdog va lasciato attivo: segnala i task bloccati e in fase di sviluppo è un aiuto prezioso.

### 7. Interrupt
- Encoder: usare l'hardware **PCNT** (contatore a impulsi) invece di interrupt su ogni fronte, così si evitano i rimbalzi e il carico CPU.
- Nelle ISR usare solo le funzioni `...FromISR` e fare il minimo: inviare un evento e uscire.

### 8. Avvio rapido
Avvio a fasi, con task paralleli:
1. Carica lo stato da NVS e avvia display e UI (schermata subito visibile).
2. In parallelo: SD, codec, ripresa sorgente.
3. In background: Wi-Fi, NTP, indice SD, scheduler.
Il controller invia eventi "pronto" man mano che i servizi sono disponibili.

### 9. Osservabilità (utile per il tutorial)
Il task di debug può mostrare: uso CPU per task (`vTaskGetRunTimeStats`), stack residuo, heap e PSRAM liberi, riempimento dei buffer, underrun audio, errori SD, profondità delle code. Così gli studenti vedono davvero il funzionamento del sistema operativo.

## Scelte da fare presto

### Arduino o ESP-IDF
| | Arduino core (con PlatformIO) | ESP-IDF puro |
|---|---|---|
| Leggibilità | Più facile | Più verboso |
| Librerie audio/display | Molte pronte | Meno, più da scrivere |
| Controllo su task/memoria | Medio | Completo |
| Adatto al tutorial | Sì | Sì, ma più impegnativo |

Per un tutorial di studio l'opzione migliore è **Arduino core 3.x su PlatformIO** (che si basa comunque su ESP-IDF e FreeRTOS), così si possono usare liberamente anche le API FreeRTOS native.

### ESP-ADF o libreria audio più semplice
**ESP-ADF** offre una pipeline già pronta (sorgente → decoder → sink), con elementi per HTTP, SD, MP3/FLAC e registrazione, ed è basato su FreeRTOS. Ha però una curva di apprendimento ripida e la lettura del codice è meno immediata, e il supporto per ESP32-S3 e per le versioni recenti di IDF va verificato prima di adottarlo.

Una libreria come **ESP32-audioI2S** è molto più semplice e adatta al tutorial, ma meno flessibile: la registrazione dello stream e la gestione di più sorgenti vanno costruite intorno.

Il mio consiglio è di partire con una libreria semplice, nascondendola dietro una **interfaccia propria** (`AudioPlayer::play()`, `stop()`, `setVolume()`), così in futuro si può sostituire senza toccare controller e UI.

## Struttura del codice suggerita

```
src/
  main.cpp               // avvio a fasi, creazione task
  app/controller.cpp     // FSM e logica
  app/events.h           // tipi di evento e comandi
  drivers/               // display, encoder, codec, FM, SD
  services/              // audio, rete, recorder, storage, scheduler, settings
  ui/                    // schermate LVGL
  debug/                 // menu test e statistiche
```

Regola per la leggibilità: ogni modulo espone una piccola interfaccia e **non conosce gli altri**, comunica solo con `events.h`.

## Verdetto
L'impostazione a task + code + controller con FSM è solida e adeguata. Per portarla a un buon livello:
1. mantenere **8–10 task al massimo**;
2. centralizzare l'accesso alla SD;
3. isolare LVGL in un solo task;
4. tenere i buffer critici in RAM interna e quelli grandi in PSRAM;
5. definire subito l'interfaccia dell'audio per poter cambiare libreria.

Se vuoi, posso procedere con il **disegno dettagliato della FSM** (stati ed eventi) o con uno **scheletro del firmware** (creazione dei task, code ed eventi) pronto da compilare.