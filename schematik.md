ESP32 Multi-Source Radio Recorder

A step-by-step guide to wiring LCDWiki MSP4020 4-inch SPI TFT, RDA5807M FM Radio Module, PCM5102A I2S line DAC, Adafruit MicroSD SPI/SDIO Breakout Board (3V Only), Rotary Encoder with Switch, 12 mm Tactile Push Button (Round Cap), Breadboard-friendly SPDT Slide Switch, Breadboard-friendly SPDT Slide Switch, and Panel Mount 1/8" / 3.5mm TRS Audio Jack Connector to your esp32-s3-devkitc-1-n16r8.


Radio DIY con ESP32, con funzioni FM con RDS, lettore FLAC/MP3 da MicroSD, streaming internet, display TFT ampio, controlli a encoder e registrazione programmata:
ESP32
FM con memorizzazione delle stazioni e visualizzazione RDS
Lettore MP3 e FLAC da MicroSD con visualizzazione a display delle info
Streaming Internet
Programmazione della registrazione dello streaming su MicroSD ad alta qualità
Display TFT ampio 4 o più pollici (touch non necessario)
Controlli con encoder (pomelli girevoli) e pulsanti
Realizzazione su breadboard
No amplificazione solo piccolo altoparlante per debug
Registrazione programmata streaming audio internet ad alta qualità
Progetto per tutorial di studio
Stessa uscita hardware per tutti i flussi audio



Un ESP32 può fare da base per questa radio, ma c’è un vincolo da risolvere prima di disegnare il circuito: un piccolo altoparlante passivo non va collegato direttamente all’uscita audio di linea. Per il debug, la soluzione più semplice è un piccolo altoparlante attivo: l’amplificatore è già dentro, quindi non serve aggiungerne uno sulla breadboard.

Per il tutorial sceglierei un ESP32-S3 con PSRAM, un TFT da 4″ senza touch e un modulo FM con RDS. Lo schema audio sarebbe questo:

    FM: il modulo sintonizza la radio e fornisce l’audio analogico. L’ESP32 legge il testo RDS e salva le stazioni preferite.
    MicroSD e Internet: l’ESP32 decodifica MP3 e FLAC e invia l’audio a un convertitore con uscita di linea.
    Uscita condivisa: un selettore analogico porta l’audio FM oppure quello del convertitore allo stesso jack. Non occorre digitalizzare la FM solo per ascoltarla.
    Registrazione programmata: per le radio Internet con flussi diretti MP3 o AAC, il firmware salva su MicroSD i dati audio originali, senza ricodificarli. Così conserva la qualità della sorgente, senza promettere che uno stream compresso diventi FLAC. Per il tutorial partirei con registrazioni della stazione in ascolto, non con ascolto e registrazione di due stazioni diverse.

Non ho ancora creato il progetto: con un altoparlante passivo e senza alcuna amplificazione, l’ascolto di debug non è realizzabile come richiesto.


Ho consegnato il progetto in Schematik. Il firmware compila, ma non è ancora stato provato sulla breadboard.

La radio usa un ESP32-S3 N16R8, un TFT da 4″ senza touch, un modulo FM RDA5807M e un convertitore audio PCM5102A. FM, MicroSD e Internet condividono lo stesso jack stereo: metti entrambi i selettori su A per FM o su B per MicroSD e Internet. Per il debug, collega un piccolo altoparlante attivo, non uno passivo.

    FM: ruota l’encoder per sintonizzare, premilo per salvare la frequenza. Questa versione ricorda una sola stazione e mostra il nome RDS quando disponibile.
    MicroSD: scegli con l’encoder un file MP3 o FLAC dalla cartella principale. Il display mostra il nome del file, non i tag di artista e album.
    Internet: supporta flussi diretti MP3 e AAC su HTTP, non HTTPS o playlist. La registrazione salva i byte originali ricevuti, senza ricodifica: conserva la qualità della sorgente.

Per impostare Wi-Fi e streaming, usa la console seriale a 115200 baud. Invia ssid NOME_RETE, pass PASSWORD, wifi e url http://…, un comando per riga. Dopo la sincronizzazione dell’orologio, time mostra l’ora in secondi Unix e rec <ora Unix UTC futura> <durata in secondi> programma una registrazione. All’ora prevista la radio passa allo streaming configurato; il programma non sopravvive a un riavvio.

Prima del montaggio: il TFT e il DAC non hanno un riferimento d’acquisto nel catalogo Schematik. Verifica che il TFT sia proprio MSP4020 SPI e che il DAC accetti 3,3 V e abbia le uscite di linea L/R. Schematik segnala anche GPIO16: qui serve solo a selezionare la MicroSD, non a trasportare clock o dati. Se la scheda non viene rilevata, controlla per primo il filo CS → GPIO16.

Monta il circuito a USB scollegata, inserisci una MicroSD FAT32 con un brano di prova, poi collega l’USB e premi Deploy. Prova prima la riproduzione locale: così verifichi display, scheda e uscita audio prima di aggiungere il Wi-Fi.