Ecco prima i progetti simili che ho trovato, poi la mia proposta di architettura.

## Progetti simili da studiare

- **ESP32-MiniWebRadio** (schreibfaul1) è il più vicino. Gestisce display TFT, lettore MP3, preset su SD e altro. Supporta display 480x320 (ILI9488, ST7796) e i formati mp3, aac, mp4 e flac, con il flac che richiede PSRAM. Il DAC va collegato via I2S (PCM5102A, MAX98357A, UDA1334).
- **The "I want this" ESP32-S3 Internet radio** (thieu-b55) è utile per la parte di controlli: usa 2 encoder rotativi e un solo GPIO per encoder.
- **ESP32-Webradio-PlusDLNA** (yellobyte) è utile per la gestione dei pulsanti: modalità Radio/SD/DLNA, salto brano, repeat, encoder con pulsante e debounce hardware.
- **Internet radio e player su ESP32-S3** (thread su Elektroda) usa ESP32-S3, PCM5102A, encoder e display OLED. Segnala problemi con i tag dei file FLAC rispetto agli MP3 e con i nomi file lunghi. Quindi il FLAC va testato con attenzione.
- **ESP32_MP3_Player** (Anand-Dev7) è molto semplice e adatto a un primo tutorial: ESP32, OLED, DAC UDA1334A, lettore SD e tabella dei pin completa.
- **Per l'FM** c'è la libreria **mathertel/Radio**: controlla TEA5767, RDA5807M, SI4703, SI4705 con la stessa interfaccia, quindi il chip si può cambiare. Il suo esempio usa una lista di preset di frequenze e il supporto RDS. Un'alternativa è **pu2clr/RDA5807**, che ha esempi per ESP32 con DAC I2S.

## Architettura proposta

**Cuore:** un ESP32-S3 con PSRAM (per esempio una DevKitC N16R8). La PSRAM serve per il FLAC e per il buffer del display. Il WiFi resta spento, e questo aiuta anche l'avvio rapido.

| Blocco | Componente | Bus |
|---|---|---|
| FM | RDA5807M (economico, con RDS) | I2C |
| Audio digitale | PCM5102A | I2S |
| File | Modulo SD (FAT32) | SPI |
| Display | TFT 4" 480x320 ST7796, senza touch | SPI |
| Controlli | 2 encoder con pulsante + 3-4 pulsanti | GPIO |
| Uscita | Jack line-out + mini altoparlante per debug | analogico |

**Selezione sorgente.** L'RDA5807 ha uscita analogica, mentre il PCM5102A è I2S, quindi le due sorgenti vanno commutate prima del jack. La soluzione più semplice per la breadboard è un piccolo switch analogico (tipo 74HC4053), comandato da un GPIO. Questo è un mio suggerimento e va verificato sul tuo modulo.

**Controlli.** Un encoder per volume (la pressione fa mute) e uno per sintonia o scorrimento brani (la pressione conferma). I pulsanti servono per sorgente, precedente/successivo, preset e menu.

**Avvio velocissimo e ultimo setup:**
- Appena acceso, il firmware ripristina da NVS (`Preferences`) sorgente, frequenza o percorso del brano, e volume. Poi disegna subito la schermata.
- Non si fa la scansione completa della SD all'avvio. Si legge direttamente l'ultimo percorso salvato e si indicizzano le cartelle solo quando si naviga.
- Con la sola alimentazione che si stacca non c'è un evento di spegnimento da intercettare. Conviene quindi salvare ad ogni cambio, con un ritardo di un paio di secondi (debounce) per non consumare la flash. La posizione nel brano si può salvare ogni 10-15 secondi.

**Software.** Il consiglio è di usare task FreeRTOS separati (audio, interfaccia, input) e un'interfaccia comune `Source` con due implementazioni, `FmSource` e `SdSource`. Per l'audio la libreria di riferimento è quella usata da MiniWebRadio (ESP32-audioI2S). Per il display basta una libreria grafica come LovyanGFX o TFT_eSPI. La struttura è chiara da spiegare in un tutorial, e puoi aggiungere sorgenti in seguito.

## Avvertenze per la breadboard

- La SD è la parte più delicata. MiniWebRadio ha usato il bus SD_MMC con GPIO fissi per la stabilità. Su breadboard io userei fili corti, oppure una SPI dedicata e separata da quella del display.
- L'alimentazione dell'FM va curata. Nella libreria Pico per RDA5807 si nota che alimentare il chip direttamente dal 3V3 della scheda introduce parecchio rumore. Meglio un regolatore o un filtro RC/condensatori dedicati.
- Con le S3 con PSRAM octal evita i GPIO 26-37, che sono occupati da flash e PSRAM.

Se vuoi, il passo successivo può essere una mappa dei pin completa per l'ESP32-S3, con lo schema di cablaggio a blocchi e uno scheletro del codice con i task e il salvataggio dello stato.

## Web Radio

Le web radio si integrano bene nell'architettura, perché usano lo stesso percorso audio dell'SD. Cambiano però due cose: il WiFi non può più restare sempre spento e serve gestire l'elenco delle stazioni.

## Cosa cambia nell'architettura

**Nuova sorgente `WebSource`.** Si aggiunge accanto a `FmSource` e `SdSource` nell'interfaccia comune `Source`. Lo stream arriva via WiFi, viene decodificato dal firmware e esce dal PCM5102A via I2S, come i file della SD. Lo switch analogico resta quindi a due ingressi: FM e DAC. La libreria di riferimento è ancora ESP32-audioI2S, su cui si basa MiniWebRadio. Il progetto supporta mp3, aac, mp4 e flac, e gestisce le web radio con preset e display TFT.

**Avvio velocissimo con il WiFi.** La connessione non va fatta nel boot. La sequenza è questa:
1. Il firmware ripristina da NVS sorgente, stazione e volume e disegna subito l'interfaccia.
2. Il WiFi si accende solo se la sorgente salvata è la web radio, oppure quando la selezioni, in un task separato.
3. La schermata mostra "connessione in corso" e poi parte lo stream.

Se l'ultima sorgente era FM o SD, il WiFi resta spento e l'avvio non cambia.

**Elenco delle stazioni.** Il formato più semplice per un tutorial è un file CSV sulla SD, modificabile dal PC. MiniWebRadio fa proprio così: tiene fino a 999 preset in un file stations.csv sulla SD, modificabile anche dalla web UI. Per la tua radio basta un file con nome e URL, ad esempio fino a 50-100 righe, scorribile con l'encoder di sintonia.

**Credenziali WiFi.** Le più semplici sono SSID e password in un file di configurazione sulla SD, letto solo quando serve il WiFi. Così non sono scritte nel codice, che è comodo se pubblichi il tutorial.

**Display.** Con il TFT da 4" puoi mostrare nome stazione, titolo del brano in onda (i metadati ICY che molti stream inviano), stato del buffer e potenza del segnale. Sono informazioni utili da spiegare nel tutorial.

**Memoria e task.** Lo stream va tenuto in un buffer in PSRAM, e il task di rete e quello audio vanno separati dal task dell'interfaccia. La PSRAM dell'ESP32-S3 diventa quindi ancora più utile.

## Avvertenze

- **Rumore sul segnale audio.** Il WiFi può disturbare l'I2S. In un progetto simile si consiglia di attivare il WiFi sleep per ridurre il fruscio nell'audio. Su breadboard tieni corti i fili I2S (BCLK, LRCK, DIN) e usa un'alimentazione pulita per il DAC.
- **Possibile interferenza con l'FM.** Il WiFi acceso può disturbare la ricezione FM. Il problema si evita facilmente spegnendo il WiFi quando la sorgente è FM o SD, quindi la sequenza sopra va nella direzione giusta.
- **Stream HTTPS.** Alcune radio usano HTTPS, che richiede più RAM e più tempo di connessione. Per i primi test conviene scegliere stazioni con stream HTTP semplice e in formato MP3 o AAC.

## Pulsanti e menu

I controlli restano uguali. Il pulsante sorgente ora scorre tre posizioni (FM → SD → Web), e l'encoder di sintonia sceglie la frequenza FM, il brano o la stazione web a seconda della sorgente. I preset FM e web possono usare gli stessi pulsanti numerici o lo stesso schema di memorizzazione.

Se vuoi, preparo la mappa dei pin per l'ESP32-S3 e uno scheletro di codice con i tre `Source`, il caricamento di `stations.csv` e il salvataggio dello stato.

## Registrazione streaming programmata

Ho aggiunto al doc la sezione "Registrazione programmata ad alta qualità", subito dopo "Pulsanti e menu". Il resto del doc è rimasto com'era.

In sintesi, la proposta è questa:
- **Qualità.** Lo stream si salva su SD così com'è, senza ricodificarlo, quindi senza perdite. Una copia del flusso può andare anche al decoder, per ascoltare mentre registri.
- **Programmazione.** Un file `schedule.csv` sulla SD, più un modulo RTC (per esempio DS3231) che sveglia l'ESP32 dal deep sleep all'ora prevista.
- **FM.** La registrazione dell'FM richiede un ADC I2S e un file WAV, ed è una seconda fase opzionale.

Il metodo con RTC e deep sleep è una mia proposta da provare sul tuo hardware. I progetti simili che ho trovato non lo confermano: in un thread su Elektroda un utente non è riuscito a completare la registrazione al volo degli stream MP3 su una radio ESP32-S3.

Il titolo del doc parla ancora solo di web radio. Se vuoi lo rinomino, per esempio "Radio DIY ESP32 – Web radio e registrazione".

## Alimentazione e power bank, prime ipotesi

Sì, un power bank va bene per l'uso normale, con due avvertenze che spiego sotto. Il modo più semplice è alimentare l'ESP32-S3 DevKitC-1 a 5 V dalla porta USB-C. La scheda ha un regolatore che ricava i 3,3 V per il resto. Le correnti qui sotto sono mie stime, da verificare con un misuratore USB.

**Tensioni**
- **5 V:** ingresso USB della scheda, e di solito anche il display 4" (molti moduli accettano 5 V o 3,3 V, controlla quello che compri).
- **3,3 V:** ESP32-S3, scheda SD, RDA5807, PCM5102A, RTC ed encoder, e tutta la logica dei pin.
- **Alimentazione unica:** la guida Espressif dice che la scheda si alimenta in uno solo di questi tre modi, mutuamente esclusivi: USB, pin 5V, pin 3V3. Non collegarne due insieme, e non portare mai 5 V sul pin 3V3.

**Corrente (stime)**

| Blocco | Corrente indicativa |
|---|---|
| ESP32-S3 (WiFi spento / acceso) | 50-100 mA / fino a 300 mA nei picchi di trasmissione |
| Retroilluminazione del display 4" | 100-250 mA (di solito il carico maggiore) |
| Scheda SD | 20-50 mA, oltre 100 mA nelle scritture |
| RDA5807 + PCM5102A + RTC | circa 30-50 mA in totale |
| **Totale in uso** | circa 300-600 mA, con picchi verso 1 A |

Serve quindi un'alimentazione da almeno 1 A, meglio 2 A di margine. Il consiglio di Espressif per un'alimentazione unica a 3,3 V è di non scendere sotto i 500 mA. Avvisa anche che i picchi di corrente del WiFi in trasmissione possono far crollare la tensione. Sulla breadboard aggiungi quindi un condensatore da 100-470 µF vicino all'alimentazione dell'ESP32, più uno da 100 nF vicino ai moduli.

**Power bank: le due avvertenze**
1. **Si spegne con consumi bassi.** In standby o deep sleep la radio assorbe pochi mA, e molti power bank staccano l'uscita dopo qualche secondo. In quel caso la registrazione programmata non partirebbe. Per quella funzione usa un alimentatore USB 5 V 2 A da rete, oppure un power bank con modalità "bassa corrente" o "sempre acceso".
2. **Rumore.** I convertitori dei power bank e dei caricatori possono aggiungere fruscio all'audio e disturbi all'FM. Se lo senti, prova un filtro (perla di ferrite sui 5 V più condensatori), oppure alimenta il DAC da un regolatore lineare a parte. Un cavo corto e di buona qualità aiuta.

Per l'uso da tavolo, in conclusione, un buon alimentatore da rete è la scelta più robusta. Il power bank va bene per ascoltare in giro, e per la registrazione programmata solo se non si spegne da solo.

Se vuoi, preparo uno schema dell'alimentazione con i valori dei condensatori e il punto dove inserire il filtro.

## TODO Contenitore e stampa 3D

- TODO