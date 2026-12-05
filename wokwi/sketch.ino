/*
  RADIO DIY ESP32-S3 - MOCK PER WOKWI
  -----------------------------------
  Simula l'interfaccia e la logica del progetto, senza audio reale:
    - 3 sorgenti: FM, SD (MP3/FLAC finti), WEB radio (WiFi reale "Wokwi-GUEST", stream finto)
    - 2 encoder (volume / sintonia) + 4 pulsanti (SRC, PREV, NEXT, MENU)
    - salvataggio ultimo setup in NVS (Preferences) con ritardo di 2 s
    - avvio rapido: UI subito, WiFi acceso solo se serve
    - registrazione programmata (orologio simulato x20, nessun RTC reale)
    - standby simulato (backlight spento, la registrazione continua)

  Comandi
    Encoder VOL  : ruota = volume, click = mute, click lungo = "spegni/riaccendi" (restart)
    Encoder TUNE : ruota = frequenza FM / brano / stazione web, click = salva preset (FM)
                   o play/pausa (SD) o riconnetti (WEB)
    SRC          : cambia sorgente (FM -> SD -> WEB)
    PREV / NEXT  : preset FM / brano / stazione web
    MENU         : click = elenco registrazioni, click lungo = standby (un tasto qualsiasi = sveglia)
    Seriale      : 'r' restart, 'g' avvia subito la registrazione 1, 's' stato

  Nota: i numeri dei pin sono quelli della breadboard reale dell'ESP32-S3
  (evitati i GPIO 26-37 per la PSRAM octal).
*/

#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <Preferences.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>

// ===================== PIN =====================
static const uint8_t PIN_TFT_CS = 15, PIN_TFT_DC = 2, PIN_TFT_RST = 4;
static const uint8_t PIN_TFT_SCK = 12, PIN_TFT_MOSI = 11, PIN_TFT_MISO = 13, PIN_TFT_BL = 6;
static const uint8_t PIN_VOL_CLK = 16, PIN_VOL_DT = 17, PIN_VOL_SW = 18;
static const uint8_t PIN_TUNE_CLK = 8, PIN_TUNE_DT = 9, PIN_TUNE_SW = 10;
static const uint8_t PIN_BTN_SRC = 21, PIN_BTN_PREV = 47, PIN_BTN_NEXT = 48, PIN_BTN_MENU = 1;

// ===================== CONFIGURAZIONE =====================
static const uint32_t CLOCK_START_SEC = 7 * 3600UL + 58 * 60UL;  // l'orologio simulato parte alle 07:58
static const uint32_t CLOCK_SPEED     = 20;                      // 1 s reale = 20 s simulati
static const uint32_t LONG_PRESS_MS   = 700;
static const uint32_t SAVE_DELAY_MS   = 2000;
static const uint32_t POS_SAVE_MS     = 10000;
static const int      VOL_MAX         = 20;

// colori RGB565
static const uint16_t C_BG = 0x0000, C_FG = 0xFFFF, C_DIM = 0x7BEF, C_ACC = 0x07FF;
static const uint16_t C_OK = 0x07E0, C_WARN = 0xFD20, C_REC = 0xF800, C_PANEL = 0x2124;

// ===================== DISPLAY =====================
Adafruit_ILI9341 tft(&SPI, PIN_TFT_DC, PIN_TFT_CS, PIN_TFT_RST);

// ===================== INGRESSI =====================
struct Encoder {
  uint8_t clk, dt;
  volatile int32_t delta;
  volatile uint32_t lastUs;
};
Encoder encVol  = {PIN_VOL_CLK, PIN_VOL_DT, 0, 0};
Encoder encTune = {PIN_TUNE_CLK, PIN_TUNE_DT, 0, 0};

static void IRAM_ATTR handleEnc(Encoder* e) {
  uint32_t now = micros();
  if (now - e->lastUs < 1000) return;            // antirimbalzo
  e->lastUs = now;
  e->delta += digitalRead(e->dt) ? 1 : -1;       // CLK in discesa: DT alto = senso orario
}
void IRAM_ATTR isrVol()  { handleEnc(&encVol); }
void IRAM_ATTR isrTune() { handleEnc(&encTune); }

int32_t takeDelta(Encoder& e) {
  noInterrupts();
  int32_t d = e.delta;
  e.delta = 0;
  interrupts();
  return d;
}

struct Button {
  uint8_t pin = 0;
  bool down = false, longSent = false;
  uint32_t since = 0;
  void begin(uint8_t p) { pin = p; pinMode(p, INPUT_PULLUP); }
  // 0 = niente, 1 = click, 2 = click lungo
  uint8_t poll() {
    bool now = digitalRead(pin) == LOW;
    uint32_t ms = millis();
    if (now && !down) { down = true; since = ms; longSent = false; return 0; }
    if (now && down && !longSent && ms - since >= LONG_PRESS_MS) { longSent = true; return 2; }
    if (!now && down) {
      down = false;
      if (!longSent && ms - since >= 25) return 1;
    }
    return 0;
  }
};
Button btnSrc, btnPrev, btnNext, btnMenu, btnVolSw, btnTuneSw;

// ===================== STATO GLOBALE =====================
Preferences prefs;
int  volume = 12;
bool muted = false;
bool standby = false;
bool showSched = false;
bool dirty = false;
uint32_t dirtyAt = 0, lastPosSave = 0;

char toastBuf[48] = "";
uint32_t toastUntil = 0;

void toast(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(toastBuf, sizeof(toastBuf), fmt, ap);
  va_end(ap);
  toastUntil = millis() + 2500;
  Serial.printf("[ui] %s\n", toastBuf);
}
void markDirty() { dirty = true; dirtyAt = millis(); }

uint32_t vNow() {  // secondi simulati dall'inizio del giorno
  uint64_t el = ((uint64_t)millis() * CLOCK_SPEED) / 1000ULL;
  return (uint32_t)((CLOCK_START_SEC + el) % 86400ULL);
}

// ===================== DATI FINTI =====================
struct Station { const char* name; const char* slug; };
const Station WEB_ST[] = {
  {"Radio Demo Uno",   "demo-uno"},
  {"Radio Demo Jazz",  "demo-jazz"},
  {"Radio Demo Rock",  "demo-rock"},
  {"Radio Demo News",  "demo-news"},
};
const int N_WEB = sizeof(WEB_ST) / sizeof(WEB_ST[0]);
const char* ICY[] = {"Gruppo Demo - Alba sul porto", "Trio Fittizio - Blue Monday Mock",
                     "Orchestra Prova - Suite n.1", "Notiziario delle 08:00"};
const int N_ICY = sizeof(ICY) / sizeof(ICY[0]);

struct FmTx { int f10; const char* rds; };
const FmTx FM_TX[] = {{889, "RADIO UNO"}, {948, "JAZZ DEMO"}, {991, "RETRO FM"},
                 {1015, "CLASSICA"}, {1042, "NEWS 24"}, {1073, "ROCK DEMO"}};
const int N_TX = sizeof(FM_TX) / sizeof(FM_TX[0]);

struct Track { const char* title; const char* artist; const char* fmt; uint16_t dur; };
const Track TRACKS[] = {
  {"Alba sul porto",   "Gruppo Demo",   "FLAC 44.1/16", 213},
  {"Marina di sera",   "Gruppo Demo",   "MP3 320k",     187},
  {"Linea d'orizzonte", "Trio Fittizio", "FLAC 48/24",   246},
  {"Notte a Rimini",   "Orchestra Prova", "MP3 256k",    198},
  {"Ultimo treno",     "Trio Fittizio", "MP3 192k",     175},
};
const int N_TRACKS = sizeof(TRACKS) / sizeof(TRACKS[0]);

// ===================== SORGENTI =====================
struct Info {
  char title[48];
  char sub[48];
  char status[48];
  int  bar;            // 0-100, -1 = nessuna barra
  char barLabel[24];
};

class Source {
public:
  virtual const char* name() = 0;
  virtual void enter() {}
  virtual void leave() {}
  virtual void tune(int d) = 0;     // encoder sintonia
  virtual void select() = 0;        // click encoder sintonia
  virtual void next() = 0;
  virtual void prev() = 0;
  virtual void tick(uint32_t ms) {}
  virtual void describe(Info& i) = 0;
};

// ---------- FM ----------
class FmSource : public Source {
public:
  int f10 = 1015;                       // 101.5 MHz
  int presets[5] = {889, 948, 1015, 1042, 1073};
  int writeSlot = 0;

  const char* name() override { return "FM"; }

  int nearestTx(int* diff) {
    int best = -1, bd = 99;
    for (int i = 0; i < N_TX; i++) {
      int d = abs(f10 - FM_TX[i].f10);
      if (d < bd) { bd = d; best = i; }
    }
    *diff = bd;
    return best;
  }
  int signalPct() {
    int d;
    nearestTx(&d);
    if (d == 0) return 95;
    if (d == 1) return 60;
    if (d == 2) return 25;
    return 5 + (millis() / 400) % 9;    // rumore
  }
  int presetIndex() {
    for (int i = 0; i < 5; i++) if (presets[i] == f10) return i;
    return -1;
  }
  void jump(int dir) {
    int best = -1;
    for (int i = 0; i < 5; i++) {
      int p = presets[i];
      if (dir > 0 && p > f10 && (best < 0 || p < best)) best = p;
      if (dir < 0 && p < f10 && (best < 0 || p > best)) best = p;
    }
    if (best < 0) {                      // giro completo
      for (int i = 0; i < 5; i++) {
        int p = presets[i];
        if (best < 0 || (dir > 0 ? p < best : p > best)) best = p;
      }
    }
    f10 = best;
    markDirty();
  }
  void tune(int d) override { f10 = constrain(f10 + d, 875, 1080); markDirty(); }
  void next() override { jump(+1); }
  void prev() override { jump(-1); }
  void select() override {
    int p = presetIndex();
    if (p >= 0) { toast("Gia' nel preset %d", p + 1); return; }
    presets[writeSlot] = f10;
    toast("Salvato nel preset %d", writeSlot + 1);
    writeSlot = (writeSlot + 1) % 5;
    markDirty();
  }
  void describe(Info& i) override {
    snprintf(i.title, sizeof(i.title), "%d.%d MHz", f10 / 10, f10 % 10);
    int d;
    int t = nearestTx(&d);
    if (d == 0) snprintf(i.sub, sizeof(i.sub), "RDS: %s", FM_TX[t].rds);
    else        snprintf(i.sub, sizeof(i.sub), "Nessun segnale RDS");
    int p = presetIndex();
    if (p >= 0) snprintf(i.status, sizeof(i.status), "Preset %d", p + 1);
    else        snprintf(i.status, sizeof(i.status), "Click = salva preset");
    i.bar = signalPct();
    snprintf(i.barLabel, sizeof(i.barLabel), "Segnale %d%%", i.bar);
  }
};

// ---------- SD ----------
class SdSource : public Source {
public:
  int idx = 0;
  uint32_t posMs = 0, lastTick = 0;
  bool playing = true;

  const char* name() override { return "SD"; }
  void enter() override { lastTick = millis(); }
  void tick(uint32_t ms) override {
    if (playing) {
      posMs += ms - lastTick;
      if (posMs / 1000 >= TRACKS[idx].dur) { idx = (idx + 1) % N_TRACKS; posMs = 0; markDirty(); }
    }
    lastTick = ms;
  }
  void tune(int d) override { idx = ((idx + d) % N_TRACKS + N_TRACKS) % N_TRACKS; posMs = 0; markDirty(); }
  void next() override { tune(+1); }
  void prev() override {
    if (posMs > 3000) { posMs = 0; markDirty(); }   // come un vero lettore: prima torna a inizio brano
    else tune(-1);
  }
  void select() override { playing = !playing; toast(playing ? "Play" : "Pausa"); }
  void describe(Info& i) override {
    const Track& t = TRACKS[idx];
    snprintf(i.title, sizeof(i.title), "%d. %s", idx + 1, t.title);
    snprintf(i.sub, sizeof(i.sub), "%s", t.artist);
    snprintf(i.status, sizeof(i.status), "%s  %s", playing ? "Play" : "Pausa", t.fmt);
    uint32_t s = posMs / 1000;
    i.bar = (int)(s * 100 / t.dur);
    snprintf(i.barLabel, sizeof(i.barLabel), "%02u:%02u / %02u:%02u",
             (unsigned)(s / 60), (unsigned)(s % 60), (unsigned)(t.dur / 60), (unsigned)(t.dur % 60));
  }
};

// ---------- WEB ----------
extern uint32_t wifiSince;
enum WebState { W_IDLE, W_CONNECTING, W_BUFFERING, W_PLAYING, W_ERROR };

class WebSource : public Source {
public:
  int idx = 0;
  WebState st = W_IDLE;
  uint32_t t0 = 0;
  int buf = 0;

  const char* name() override { return "WEB"; }
  void enter() override { st = W_CONNECTING; }          // il WiFi lo accende wifiUpdate()
  void leave() override { st = W_IDLE; }
  void restartStream() {
    if (WiFi.status() == WL_CONNECTED) { st = W_BUFFERING; t0 = millis(); buf = 0; }
    else st = W_CONNECTING;
  }
  void tick(uint32_t ms) override {
    switch (st) {
      case W_CONNECTING:
        if (WiFi.status() == WL_CONNECTED) { st = W_BUFFERING; t0 = ms; buf = 0; }
        else if (ms - wifiSince > 10000) st = W_ERROR;
        break;
      case W_BUFFERING:
        buf = (int)((ms - t0) / 15);
        if (buf >= 100) { buf = 100; st = W_PLAYING; }
        break;
      case W_PLAYING:
        buf = 88 + (ms / 700) % 11;                      // buffer che "respira"
        if (WiFi.status() != WL_CONNECTED) st = W_ERROR;
        break;
      default: break;
    }
  }
  void tune(int d) override { idx = ((idx + d) % N_WEB + N_WEB) % N_WEB; restartStream(); markDirty(); }
  void next() override { tune(+1); }
  void prev() override { tune(-1); }
  void select() override {
    if (st == W_ERROR || st == W_IDLE) { st = W_CONNECTING; wifiSince = millis(); toast("Riconnessione..."); }
    else toast("Stream attivo");
  }
  void describe(Info& i) override {
    snprintf(i.title, sizeof(i.title), "%s", WEB_ST[idx].name);
    switch (st) {
      case W_CONNECTING: snprintf(i.sub, sizeof(i.sub), "Connessione WiFi..."); break;
      case W_BUFFERING:  snprintf(i.sub, sizeof(i.sub), "Buffering..."); break;
      case W_PLAYING:    snprintf(i.sub, sizeof(i.sub), "%s", ICY[(millis() / 12000) % N_ICY]); break;
      case W_ERROR:      snprintf(i.sub, sizeof(i.sub), "WiFi non disponibile"); break;
      default:           snprintf(i.sub, sizeof(i.sub), "-"); break;
    }
    snprintf(i.status, sizeof(i.status), "%s", st == W_PLAYING ? "MP3 128k  stream OK" : "In attesa");
    i.bar = (st == W_CONNECTING || st == W_ERROR || st == W_IDLE) ? 0 : buf;
    snprintf(i.barLabel, sizeof(i.barLabel), "Buffer %d%%", i.bar);
  }
};

FmSource  fm;
SdSource  sdp;
WebSource web;
Source* sources[3] = {&fm, &sdp, &web};
int curIdx = 0;
Source* cur = &fm;

// ===================== WIFI (acceso solo quando serve) =====================
bool wifiOn = false;
uint32_t wifiSince = 0;

// ===================== REGISTRAZIONE PROGRAMMATA =====================
struct Slot { uint8_t station; uint32_t start; uint32_t dur; bool done; };
Slot SCHED[] = {
  {1, 8 * 3600UL + 1 * 60UL,  4 * 60UL,  false},    // 08:01, 4 minuti, Radio Demo Jazz
  {0, 8 * 3600UL + 30 * 60UL, 30 * 60UL, false},    // 08:30, 30 minuti, Radio Demo Uno
};
const int N_SCHED = sizeof(SCHED) / sizeof(SCHED[0]);

struct Recorder {
  bool active = false;
  int slot = -1;
  uint32_t lastMs = 0;
  uint64_t bytes = 0;
  char file[48] = "";

  void start(int s) {
    active = true; slot = s; bytes = 0; lastMs = millis();
    uint32_t n = vNow();
    snprintf(file, sizeof(file), "%s_20261204_%02u%02u.mp3", WEB_ST[SCHED[s].station].slug,
             (unsigned)(n / 3600), (unsigned)((n / 60) % 60));
    Serial.printf("[rec] START /Recorded/%s (sveglia RTC -> WiFi -> stream -> SD)\n", file);
  }
  void stop() {
    Serial.printf("[rec] STOP  /Recorded/%s  %llu KB\n", file, (unsigned long long)(bytes / 1024));
    SCHED[slot].done = true;
    active = false;
    toast("Registrazione salvata");
  }
  void tick() {
    uint32_t now = vNow();
    if (!active) {
      for (int i = 0; i < N_SCHED; i++) {
        if (SCHED[i].done) continue;
        if (now >= SCHED[i].start + SCHED[i].dur) SCHED[i].done = true;   // saltata
        else if (now >= SCHED[i].start) { start(i); break; }
      }
      return;
    }
    uint32_t ms = millis();
    if (WiFi.status() == WL_CONNECTED) bytes += (uint64_t)(ms - lastMs) * CLOCK_SPEED * 16;  // 128 kbps = 16000 B/s
    lastMs = ms;
    if (now >= SCHED[slot].start + SCHED[slot].dur) stop();
  }
};
Recorder rec;

void wifiUpdate() {
  bool want = (cur == &web && !standby) || rec.active;
  if (want && !wifiOn) {
    WiFi.mode(WIFI_STA);
    WiFi.begin("Wokwi-GUEST", "", 6);
    wifiOn = true;
    wifiSince = millis();
    Serial.println("[wifi] acceso");
  } else if (!want && wifiOn) {
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    wifiOn = false;
    Serial.println("[wifi] spento");
  }
}

// ===================== PERSISTENZA =====================
void loadState() {
  prefs.begin("radio", false);
  curIdx   = constrain((int)prefs.getUChar("src", 0), 0, 2);
  volume   = constrain((int)prefs.getUChar("vol", 12), 0, VOL_MAX);
  fm.f10   = constrain((int)prefs.getUShort("fm", 1015), 875, 1080);
  prefs.getBytes("fmp", fm.presets, sizeof(fm.presets));
  sdp.idx  = constrain((int)prefs.getUChar("sdt", 0), 0, N_TRACKS - 1);
  sdp.posMs = prefs.getUInt("sdp", 0) * 1000UL;
  web.idx  = constrain((int)prefs.getUChar("web", 0), 0, N_WEB - 1);
  cur = sources[curIdx];
}
void saveState() {
  prefs.putUChar("src", curIdx);
  prefs.putUChar("vol", volume);
  prefs.putUShort("fm", fm.f10);
  prefs.putBytes("fmp", fm.presets, sizeof(fm.presets));
  prefs.putUChar("sdt", sdp.idx);
  prefs.putUInt("sdp", sdp.posMs / 1000);
  prefs.putUChar("web", web.idx);
  dirty = false;
  Serial.println("[nvs] stato salvato");
}

// ===================== UI =====================
String fTitle, fSub, fStatus, fBarLbl, fClock, fRec, fWifi, fNext, fVol, fSched;
int cacheTab = -1, cacheBar = -2, cacheVol = -2;

void drawField(String& cache, const char* txt, int x, int y, int w, int h, uint8_t size, uint16_t fg) {
  char buf[64];
  int maxc = w / (6 * size);
  if (maxc > 62) maxc = 62;
  strncpy(buf, txt, maxc);
  buf[maxc] = 0;
  if (cache == buf) return;
  cache = buf;
  tft.fillRect(x, y, w, h, C_BG);
  tft.setTextColor(fg);
  tft.setTextSize(size);
  tft.setCursor(x, y + (h - 8 * size) / 2);
  tft.print(buf);
}

void invalidateAll() {
  fTitle = fSub = fStatus = fBarLbl = fClock = fRec = fWifi = fNext = fVol = fSched = "\x01";
  cacheTab = -1; cacheBar = -2; cacheVol = -2;
  tft.fillScreen(C_BG);
  tft.drawFastHLine(0, 26, 320, C_PANEL);
  tft.drawFastHLine(0, 180, 320, C_PANEL);
}

void drawTabs() {
  if (cacheTab == curIdx) return;
  cacheTab = curIdx;
  tft.setTextSize(2);
  for (int i = 0; i < 3; i++) {
    int x = 2 + i * 54;
    tft.fillRoundRect(x, 2, 50, 20, 4, i == curIdx ? C_ACC : C_PANEL);
    tft.setTextColor(i == curIdx ? C_BG : C_DIM);
    const char* n = sources[i]->name();
    int w = strlen(n) * 12;
    tft.setCursor(x + (50 - w) / 2, 5);
    tft.print(n);
  }
}

void drawBar(int pct) {
  if (pct == cacheBar) return;
  cacheBar = pct;
  tft.drawRect(10, 150, 300, 12, C_DIM);
  tft.fillRect(11, 151, 298, 10, C_BG);
  if (pct > 0) tft.fillRect(11, 151, (298 * constrain(pct, 0, 100)) / 100, 10, C_ACC);
}

void drawVolume() {
  int v = muted ? -1 : volume;
  if (v == cacheVol) return;
  cacheVol = v;
  tft.setTextColor(C_DIM); tft.setTextSize(2);
  tft.setCursor(4, 210); tft.print("VOL");
  tft.drawRect(50, 210, 200, 14, C_DIM);
  tft.fillRect(51, 211, 198, 12, C_BG);
  if (!muted) tft.fillRect(51, 211, (198 * volume) / VOL_MAX, 12, C_OK);
  tft.fillRect(258, 208, 60, 20, C_BG);
  tft.setTextColor(muted ? C_WARN : C_FG);
  tft.setCursor(258, 210);
  if (muted) tft.print("MUTE"); else tft.print(volume);
}

void renderMain() {
  Info in;
  cur->describe(in);
  uint32_t ms = millis();
  char b[64];

  drawTabs();

  uint32_t n = vNow();
  snprintf(b, sizeof(b), "%02u:%02u", (unsigned)(n / 3600), (unsigned)((n / 60) % 60));
  drawField(fClock, b, 258, 4, 60, 18, 2, C_FG);

  if (rec.active) drawField(fRec, ((ms / 500) % 2) ? "REC" : "   ", 206, 4, 40, 18, 2, C_REC);
  else drawField(fRec, "", 206, 4, 40, 18, 2, C_REC);

  bool conn = wifiOn && WiFi.status() == WL_CONNECTED;
  drawField(fWifi, !wifiOn ? "" : (conn ? "WiFi" : "wifi?"), 164, 8, 40, 10, 1, conn ? C_OK : C_WARN);

  drawField(fTitle, in.title, 4, 34, 312, 40, 3, C_FG);
  drawField(fSub, in.sub, 4, 84, 312, 24, 2, C_ACC);
  const char* st = (ms < toastUntil) ? toastBuf : in.status;
  drawField(fStatus, st, 4, 116, 312, 24, 2, (ms < toastUntil) ? C_WARN : C_DIM);

  if (in.bar >= 0) { drawBar(in.bar); drawField(fBarLbl, in.barLabel, 10, 164, 300, 16, 2, C_DIM); }

  if (rec.active) {
    snprintf(b, sizeof(b), "REC %s  %lu KB", rec.file, (unsigned long)(rec.bytes / 1024));
    drawField(fNext, b, 4, 186, 312, 14, 1, C_REC);
  } else {
    const Slot* nx = nullptr;
    for (int i = 0; i < N_SCHED; i++) if (!SCHED[i].done) { nx = &SCHED[i]; break; }
    if (nx) snprintf(b, sizeof(b), "Prossima REC %02u:%02u  %s  %u min", (unsigned)(nx->start / 3600),
                     (unsigned)((nx->start / 60) % 60), WEB_ST[nx->station].name, (unsigned)(nx->dur / 60));
    else snprintf(b, sizeof(b), "Nessuna registrazione in programma");
    drawField(fNext, b, 4, 186, 312, 14, 1, C_DIM);
  }
  drawVolume();
}

void renderSched() {
  char b[96], sig[96] = "";
  uint32_t n = vNow();
  for (int i = 0; i < N_SCHED; i++) {
    const char* s = SCHED[i].done ? "fatto" : (rec.active && rec.slot == i ? "REC" : "attesa");
    strncat(sig, s, 8);
  }
  snprintf(b, sizeof(b), "%s%u", sig, (unsigned)(n / 60));
  if (fSched == b) return;
  fSched = b;
  tft.fillScreen(C_BG);
  tft.setTextSize(2); tft.setTextColor(C_ACC);
  tft.setCursor(8, 8); tft.print("Registrazioni programmate");
  tft.drawFastHLine(0, 30, 320, C_PANEL);
  for (int i = 0; i < N_SCHED; i++) {
    int y = 44 + i * 30;
    const Slot& s = SCHED[i];
    const char* stt = s.done ? "fatto" : (rec.active && rec.slot == i ? "REC" : "attesa");
    uint16_t col = s.done ? C_DIM : (rec.active && rec.slot == i ? C_REC : C_FG);
    snprintf(b, sizeof(b), "%02u:%02u %-9s %2um", (unsigned)(s.start / 3600),
             (unsigned)((s.start / 60) % 60), WEB_ST[s.station].slug, (unsigned)(s.dur / 60));
    tft.setTextColor(col); tft.setCursor(8, y); tft.print(b);
    tft.setCursor(232, y); tft.print(stt);
  }
  tft.setTextSize(1); tft.setTextColor(C_DIM);
  snprintf(b, sizeof(b), "Ora simulata %02u:%02u (x%lu)   MENU = chiudi", (unsigned)(n / 3600),
           (unsigned)((n / 60) % 60), (unsigned long)CLOCK_SPEED);
  tft.setCursor(8, 222); tft.print(b);
}

// ===================== AZIONI =====================
void switchSource(int idx) {
  cur->leave();
  curIdx = idx;
  cur = sources[idx];
  cur->enter();
  markDirty();
  Serial.printf("[src] %s\n", cur->name());
}

void enterStandby() {
  standby = true;
  cur->leave();
  digitalWrite(PIN_TFT_BL, LOW);
  Serial.println("[power] standby (display spento; le registrazioni programmate proseguono)");
}
void wake() {
  standby = false;
  digitalWrite(PIN_TFT_BL, HIGH);
  cur->enter();
  invalidateAll();
  Serial.println("[power] sveglia");
}

void powerCycle() {
  saveState();
  Serial.println("[power] spegnimento simulato -> riavvio");
  delay(100);
  ESP.restart();
}

// ===================== SETUP / LOOP =====================
void setup() {
  Serial.begin(115200);
  loadState();                                  // 1) stato precedente subito

  pinMode(PIN_TFT_BL, OUTPUT);
  digitalWrite(PIN_TFT_BL, HIGH);
  SPI.begin(PIN_TFT_SCK, PIN_TFT_MISO, PIN_TFT_MOSI, PIN_TFT_CS);
  tft.begin(40000000);
  tft.setRotation(1);                           // 320x240 orizzontale
  tft.setTextWrap(false);

  btnSrc.begin(PIN_BTN_SRC); btnPrev.begin(PIN_BTN_PREV);
  btnNext.begin(PIN_BTN_NEXT); btnMenu.begin(PIN_BTN_MENU);
  btnVolSw.begin(PIN_VOL_SW); btnTuneSw.begin(PIN_TUNE_SW);
  pinMode(PIN_VOL_CLK, INPUT); pinMode(PIN_VOL_DT, INPUT);
  pinMode(PIN_TUNE_CLK, INPUT); pinMode(PIN_TUNE_DT, INPUT);
  attachInterrupt(digitalPinToInterrupt(PIN_VOL_CLK), isrVol, FALLING);
  attachInterrupt(digitalPinToInterrupt(PIN_TUNE_CLK), isrTune, FALLING);

  invalidateAll();                              // 2) interfaccia subito
  cur->enter();                                 // 3) WiFi solo se la sorgente e' WEB
  renderMain();
  toast("Pronto in %lu ms", (unsigned long)millis());
  Serial.println("Comandi seriale: r = restart, g = avvia registrazione, s = stato");
}

void handleSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == 'r') powerCycle();
    else if (c == 'g') { SCHED[0].start = vNow(); SCHED[0].done = false; Serial.println("[rec] forzata registrazione 1"); }
    else if (c == 's') {
      Serial.printf("[stato] src=%s vol=%d wifi=%s rec=%s ora=%02u:%02u\n", cur->name(), volume,
                    wifiOn ? "on" : "off", rec.active ? "si" : "no",
                    (unsigned)(vNow() / 3600), (unsigned)((vNow() / 60) % 60));
    }
  }
}

void loop() {
  uint32_t ms = millis();
  handleSerial();

  int dv = takeDelta(encVol), dt = takeDelta(encTune);
  uint8_t bSrc = btnSrc.poll(), bPrev = btnPrev.poll(), bNext = btnNext.poll();
  uint8_t bMenu = btnMenu.poll(), bVol = btnVolSw.poll(), bTune = btnTuneSw.poll();
  bool input = dv || dt || bSrc || bPrev || bNext || bMenu || bVol || bTune;

  rec.tick();
  wifiUpdate();

  if (standby) {
    if (input) wake();                           // l'input che sveglia non fa altro
    return;
  }

  cur->tick(ms);

  if (dv) { volume = constrain(volume + dv, 0, VOL_MAX); muted = false; markDirty(); }
  if (bVol == 1) { muted = !muted; }
  if (bVol == 2) powerCycle();

  if (bMenu == 1) { showSched = !showSched; invalidateAll(); fSched = "\x01"; }
  if (bMenu == 2) { enterStandby(); return; }

  if (!showSched) {
    if (dt) cur->tune(dt);
    if (bTune == 1) cur->select();
    if (bNext == 1) cur->next();
    if (bPrev == 1) cur->prev();
    if (bSrc == 1) switchSource((curIdx + 1) % 3);
  }

  if (dirty && ms - dirtyAt > SAVE_DELAY_MS) saveState();
  if (cur == &sdp && sdp.playing && ms - lastPosSave > POS_SAVE_MS) { lastPosSave = ms; markDirty(); }

  static uint32_t lastDraw = 0;
  if (ms - lastDraw >= 100) {
    lastDraw = ms;
    if (showSched) renderSched(); else renderMain();
  }
}