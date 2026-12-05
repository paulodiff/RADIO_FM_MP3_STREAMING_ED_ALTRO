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