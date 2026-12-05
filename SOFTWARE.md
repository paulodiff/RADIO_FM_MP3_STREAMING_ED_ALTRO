## Architettura Radio Esp32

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


# Crea un mockup per Wokwi per la gestione della Radio con le seguenti funzioni

- Visualizzazione con caratteri ad alta leggibilità
- Splash screen di benvenuto testuale
- Salvataggio stato e avvio rapido
- FM + RDS con memorizzazione e preset stazioni su MicroSD
- Web radio con memorizzazione dei preset su MicroSD
- Registrazione programmata, creazione registrazione, e cancellazione
- Player MP3, FLAC, con copertine, info album, e modalità di riproduzione, selezione cartella
- Menu di debug per: display, touch/encoder/pulsanti, SD (lettura/scrittura/velocità), USB, Wi-Fi (RSSI, IP, DNS), NTP, FM (frequenza, segnale, RDS grezzo), codec (tono di prova 1 kHz), RAM/PSRAM libere, temperatura, versione firmware, log, riproduzione file MP3 FLAC.

