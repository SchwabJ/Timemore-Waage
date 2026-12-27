// Kaffeewaage: liest das Gewicht aus der Anzeige und sendet es per WLAN (WebSocket /snapshot, Fassung 1)
// und per Bluetooth (eigener Dienst mit den Paketen aus n_waage_paket.h, dazu ein offenes Protokoll für andere Programme).
#include <WiFi.h>
#include <ESPmDNS.h>
#include <DNSServer.h>
#include "esp_http_server.h"
#include "esp_timer.h"
#include "esp_cpu.h"
#include "esp_wifi.h"
#include "esp_sleep.h"
#include "esp_pm.h"
#if CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH
#include "esp_core_dump.h"
#endif
#include "driver/gpio.h"
#include "soc/gpio_reg.h"
#include "modell.h"
#include "seite_gz.h"   // aus seite.h mit seite_packen.py
#include <Update.h>
#include "esp_ota_ops.h"
#include "n_waage_paket.h"
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLE2902.h>
#include <Preferences.h>
#include <esp_mac.h>
#include <lwip/sockets.h>
#include <lwip/tcp.h>

#define FASSUNG "1.17"
void sparStart();
struct Befehl { char cmd[8]; int fd; nwp_befehl_t p; };   // fd -4 = nur wecken, -1 = über USB, -2 = Bluetooth (offenes Protokoll), -3 = Paket über Bluetooth
struct Sendung { int fd; char text[260]; };   // fd -1 = an alle

QueueHandle_t befehle;
// Sparmodus (Akku), ab Werk aus. Das WLAN bleibt immer verbunden. Ist die Waage aus, schläft der ESP zwischen den Funkfeuern des Routers
// (automatischer Light Sleep, nur im Bau mit ESP-IDF, siehe idf/). Es weckt die Taste über die Anzeigeleitungen oder ein Befehl aus dem Netz.
bool wach = false;   // "an" befohlen: nach der Selbstabschaltung wieder einschalten
bool sparen = false, schlafStoert = false, scharf = false; volatile bool weckruf = false; volatile uint32_t geschlafenMs = 0;
// Stufe 1 = Light Sleep, der Quarz bleibt an: Das IDF hält die Kernspannung dann bei 1,1 V. Mit dem üblichen Wert (0,6 V) kam der erprobte ESP nicht mehr aus dem Schlaf zurück (grund 7).
// Stufe 2 = ohne Light Sleep, nur zum Vergleichen, über /sparen mit 2
uint8_t sparStufe = 1; volatile uint32_t schlafZahl = 0;
RTC_NOINIT_ATTR uint32_t rtcMarke, rtcNr, rtcPlanMs, rtcDrin; uint32_t hingNr = 0, hingPlanMs = 0; bool hing = false;   // übersteht den Watchdog: In welcher Schlafphase hing er?
// Schutz: Die Marke steht im Flash, sobald der ESP zum ersten Mal schläft, und fällt nach 10 min Lauf. Startet er mit Marke neu, war es ein Absturz.
uint32_t starts = 0, stuerze = 0; bool schutz = false, marke = false; const uint32_t STURZ_MAX = 3, RUHIG = 600000; String absturz = "null";
uint8_t ruhePegel = 0xFF; uint32_t fehlWecken = 0;   // ruhePegel: Bit 0 Takt, Bit 1 Freigabe bei Waage aus
#if CONFIG_PM_ENABLE
esp_pm_lock_handle_t wachSperre = nullptr;
#endif
const int NB = 16;
const uint32_t US = 160;
static inline uint32_t IRAM_ATTR lies() { return REG_READ(GPIO_IN_REG); }
// Wartet auf die Übertragung mit Adressbefehl 0xC0, liefert Anzahl Bytes in b[], unsicher = Bits nahe der Schwelle
uint8_t roh[NB]; int rohN = 0; uint16_t nullMax = 0, einsMin = 0;   // Diagnose in /stand: letzte Übertragung, längste 0 und kürzeste 1 in 0,01 us
uint8_t zweifel[NB];   // je Byte: Bits nahe der Schwelle
int IRAM_ATTR empfange(uint8_t *b, int &unsicher) {
  const uint32_t C = 1u << CLK, S = 1u << STB;
  uint32_t t0 = millis();
  while (lies() & S) if (millis() - t0 > 700 || uxQueueMessagesWaiting(befehle)) return -1;   // Befehle warten nicht
  noInterrupts();
  int bits = 0; uint32_t nMax = 0, eMin = 0xFFFF; uint32_t start = esp_cpu_get_cycle_count(), ruhe = start; bool fertig = false;
  unsicher = 0; for (int i = 0; i < NB; i++) b[i] = zweifel[i] = 0;
  while (true) {
    uint32_t r = lies(), t = esp_cpu_get_cycle_count();
    if (r & S) {
      if (bits >= 16 && b[0] == 0xC0) { fertig = true; break; }
      if (bits) { bits = 0; unsicher = 0; nMax = 0; eMin = 0xFFFF; for (int i = 0; i < NB; i++) b[i] = zweifel[i] = 0; ruhe = t; }
      if (t - ruhe > 300 * US) break;
    } else if (!(r & C)) {
      uint32_t f = t;
      while (!(lies() & C)) if (esp_cpu_get_cycle_count() - f > 1000 * US) { interrupts(); return -2; }
      uint32_t d = esp_cpu_get_cycle_count() - f;
      if (bits < NB * 8) {
        if (d > BIT_EINS * US / 100) { b[bits / 8] |= 1 << (bits % 8); if (d < eMin) eMin = d; } else if (d > nMax) nMax = d;
        if (d > BIT_MAX * US / 100 || (d > BIT_VON * US / 100 && d < BIT_BIS * US / 100)) { unsicher++; zweifel[bits / 8] |= 1 << (bits % 8); }   // Pause durch Interrupt im Hauptchip verlängert
        bits++;
      }
    }
    if (t - start > 20000 * US) break;
  }
  interrupts();
  if (fertig) { rohN = bits / 8; memcpy(roh, b, NB); nullMax = nMax * 100 / US; einsMin = eMin == 0xFFFF ? 0 : eMin * 100 / US; }
  return fertig ? bits / 8 : 0;
}
char ziffer(uint8_t s) {
  const uint8_t g[] = {0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F};
  s &= 0x7F;
  if (!s) return ' '; if (s == 0x40) return '-'; if (s == 0x27) return '7';
  for (int i = 0; i < 10; i++) if (g[i] == s) return '0' + i;
  return '?';
}

// Zweifel zählen nur in den vier Gewichtsstellen. Dort gilt die Stelle, wenn genau eine Lesart ein gültiges Zeichen ergibt.
bool klaeren(uint8_t *b) {
  for (int i = 5; i < 9; i++) {
    uint8_t z = zweifel[i]; if (!z) continue;
    if (z & 0x80) return false;                    // Punkt unklar: das wäre ein Faktor 10
    uint8_t fest = b[i] & ~z, gut = 0; int n = 0; uint8_t m = z;
    while (true) { if (ziffer(fest | m) != '?') { n++; gut = fest | m; } if (!m) break; m = (m - 1) & z; }
    if (n != 1) return false;
    b[i] = gut;
  }
  return true;
}

// ---------- Taste ----------
esp_timer_handle_t losTimer;
volatile bool gedrueckt = false; volatile uint32_t losgelassen = 0;
void loslassen(void *) { digitalWrite(TASTE, HIGH); gedrueckt = false; losgelassen = millis(); }
bool druecke(int ms) {
  if (gedrueckt || (losgelassen && millis() - losgelassen < 700)) return false;
  gedrueckt = true; digitalWrite(TASTE, LOW);
  esp_timer_start_once(losTimer, ms * 1000ULL);
  return true;
}

// ---------- Webserver ----------
httpd_handle_t srv = nullptr;
volatile bool einrichtung = false, neueDaten = false;
char neuSsid[33], neuPass[65];
String name = "Waage", netzname;               // Name für Bluetooth und Oberfläche; netzname = Adresse im Heimnetz ohne .local
uint32_t neustartUm = 0, schliessUm = 0, probeSeit = 0;
volatile bool vergessen = false, updateLaeuft = false;
const uint32_t UPDATE_FENSTER = 600000;        // Update nur 10 min nach Einstecken oder Einschalten an der Taste: Wer es will, muss an der Waage sein
volatile bool fenster = false; volatile uint32_t fensterAb = 0;   // ein Neustart über das Netz öffnet es nicht
void fensterAuf() { fensterAb = millis(); fenster = true; }
bool updateOffen() { if (fenster && millis() - fensterAb > UPDATE_FENSTER) fenster = false; return fenster; }
// Freigabe ohne Taste: Knopf auf der Seite, dann zweimal kurz auf die Waage drücken. Das kann nur, wer davor steht.
volatile uint32_t freiBis = 0; volatile bool freiNeu = false;
const uint32_t FREI_ZEIT = 45000; const float FREI_AN = 100, FREI_AB = 40;   // Gramm über dem Ausgangswert
void freigabePflege(float w, bool zuSchwer) {   // je Messwert
  static float basis = 0; static bool gedr = false; static int male = 0;
  if (!freiBis) return;
  if ((int32_t)(millis() - freiBis) > 0) { freiBis = 0; return; }
  if (freiNeu) { if (zuSchwer) return; freiNeu = false; basis = w; gedr = false; male = 0; return; }
  if (!gedr && (zuSchwer || w - basis >= FREI_AN)) gedr = true;
  else if (gedr && !zuSchwer && w - basis <= FREI_AB) { gedr = false; if (++male >= 2) { freiBis = 0; fensterAuf(); } }
}
String alsJson(const String &s) { String e; for (char c : s) { if (c == '"' || c == '\\') e += '\\'; if ((uint8_t)c >= 32) e += c; } return e; }
void nameLaden() {
  Preferences p; p.begin("waage"); name = p.getString("name", "Waage"); sparen = p.getBool("sparen", false); sparStufe = p.getUChar("sparart", 1) == 2 ? 2 : 1; p.end();
  netzname = ""; String n = name; n.toLowerCase(); n.replace("ä", "ae"); n.replace("ö", "oe"); n.replace("ü", "ue"); n.replace("Ä", "ae"); n.replace("Ö", "oe"); n.replace("Ü", "ue"); n.replace("ß", "ss");
  for (char c : n) if (isalnum((uint8_t)c)) netzname += c; else if (netzname.length() && !netzname.endsWith("-")) netzname += '-';
  while (netzname.endsWith("-")) netzname.remove(netzname.length() - 1);
  if (!netzname.length()) netzname = "waage";
}
String apName() { uint8_t m[6]; esp_read_mac(m, ESP_MAC_WIFI_STA); char t[16]; snprintf(t, sizeof t, "Waage-%02X%02X", m[4], m[5]); return t; }
String netze = "[]"; SemaphoreHandle_t netzSperre = xSemaphoreCreateMutex(); volatile bool suchen = false, sucht = false;
String netzListe() { xSemaphoreTake(netzSperre, portMAX_DELAY); String k = netze; xSemaphoreGive(netzSperre); return k; }

// Nie warten: ein langsamer Empfänger wird getrennt, statt die anderen zu bremsen
int sendeSofort(httpd_handle_t, int fd, const char *b, size_t n, int flags) {
  int r = send(fd, b, n, flags | MSG_DONTWAIT);
  return r < 0 ? HTTPD_SOCK_ERR_FAIL : r;
}
// Ein Rahmen = ein Paket. httpd_ws_send_frame_async schickt Kopf und Inhalt getrennt, der Inhalt wartet dann auf die Bestätigung des Kopfs.
bool rahmen(int fd, uint8_t art, const char *text, size_t n) {
  uint8_t b[272]; size_t k = 2; b[0] = 0x80 | art;
  if (n < 126) b[1] = n; else { b[1] = 126; b[2] = n >> 8; b[3] = n; k = 4; }
  if (k + n > sizeof b) return false;
  memcpy(b + k, text, n);
  return httpd_socket_send(srv, fd, (const char *)b, k + n, 0) == (int)(k + n);
}
void sendeArbeit(void *p) {
  Sendung *s = (Sendung *)p;
  int fds[8]; size_t n = 8;
  if (httpd_get_client_list(srv, &n, fds) == ESP_OK)
    for (size_t i = 0; i < n; i++)
      if ((s->fd < 0 || s->fd == fds[i]) && httpd_ws_get_fd_info(srv, fds[i]) == HTTPD_WS_CLIENT_WEBSOCKET)
        if (!rahmen(fds[i], HTTPD_WS_TYPE_TEXT, s->text, strlen(s->text))) httpd_sess_trigger_close(srv, fds[i]);
  free(s);
}
void sende(int fd, const char *text) {
  if (!srv) return;
  Sendung *s = (Sendung *)malloc(sizeof(Sendung)); if (!s) return;
  s->fd = fd; strlcpy(s->text, text, sizeof(s->text));
  if (httpd_queue_work(srv, sendeArbeit, s) != ESP_OK) free(s);
}
esp_err_t wsGet(httpd_req_t *r) {
  int fd = httpd_req_to_sockfd(r);
  if (r->method == HTTP_GET) {   // Aufbau: fremde Webseiten im Browser abweisen
    char o[80] = "", h[72] = "";
    if (httpd_req_get_hdr_value_len(r, "Origin")) {
      if (httpd_req_get_hdr_value_str(r, "Origin", o, sizeof o) != ESP_OK || httpd_req_get_hdr_value_str(r, "Host", h, sizeof h) != ESP_OK ||
          strncmp(o, "http://", 7) || strcasecmp(o + 7, h)) return ESP_FAIL;
    }
    httpd_sess_set_send_override(srv, fd, sendeSofort); int eins = 1; setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &eins, sizeof eins);
    return ESP_OK;
  }
  uint8_t b[32] = {0}; httpd_ws_frame_t f = {}; f.payload = b;
  if (httpd_ws_recv_frame(r, &f, sizeof(b) - 1) != ESP_OK) return ESP_FAIL;
  if (f.type != HTTPD_WS_TYPE_TEXT) return ESP_OK;
  Befehl k = {}; k.fd = fd; strlcpy(k.cmd, (char *)b, sizeof k.cmd);
  if (strlen((char *)b) >= sizeof k.cmd) strcpy(k.cmd, "?");
  xQueueSend(befehle, &k, 0);
  return ESP_OK;
}
// Änderungen nur von der eigenen Seite: fremde Webseiten im Browser und umgebogene Namen abweisen
bool eigeneSeite(httpd_req_t *r) {
  char o[80] = "", h[72] = "";
  if (httpd_req_get_hdr_value_str(r, "Host", h, sizeof h) != ESP_OK) return false;
  String z = h; int d = z.indexOf(':'); if (d >= 0) z = z.substring(0, d);
  IPAddress ip; if (!z.endsWith(".local") && !ip.fromString(z)) return false;
  if (!httpd_req_get_hdr_value_len(r, "Origin")) return true;
  return httpd_req_get_hdr_value_str(r, "Origin", o, sizeof o) == ESP_OK && !strncmp(o, "http://", 7) && !strcasecmp(o + 7, h);
}
bool rumpf(httpd_req_t *r, char *b, size_t max) {
  int n = 0; if (!r->content_len || r->content_len >= max) return false;
  while (n < (int)r->content_len) { int k = httpd_req_recv(r, b + n, r->content_len - n); if (k <= 0) return false; n += k; }
  b[n] = 0; return true;
}
#define NUR_EIGENE if (!eigeneSeite(r)) return httpd_resp_send_err(r, HTTPD_403_FORBIDDEN, "fremde Seite")
esp_err_t namePost(httpd_req_t *r) {
  NUR_EIGENE; char b[40];
  if (!rumpf(r, b, 25)) return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "1 bis 24 Zeichen");
  for (char *c = b; *c; c++) if ((uint8_t)*c < 32) return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "Zeichen");
  String n = b; n.trim(); if (!n.length()) return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "leer");
  Preferences p; p.begin("waage"); p.putString("name", n); p.end(); neustartUm = millis() + 800;
  return httpd_resp_sendstr(r, "ok");
}
esp_err_t freigebenPost(httpd_req_t *r) {
  NUR_EIGENE; freiNeu = true; freiBis = millis() + FREI_ZEIT; if (!freiBis) freiBis = 1;
  Befehl k = {}; k.fd = -2; strcpy(k.cmd, "an"); xQueueSend(befehle, &k, 0);   // zum Drücken muss sie an sein; ist sie an, passiert nichts
  return httpd_resp_sendstr(r, "ok");
}
esp_err_t sparenPost(httpd_req_t *r) {   // Rumpf: 1 oder 0
  NUR_EIGENE; char b[4];
  if (!rumpf(r, b, 3) || b[1] || b[0] < '0' || b[0] > '2') return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "0, 1 oder 2");
  Preferences p; p.begin("waage"); p.putBool("sparen", b[0] != '0'); p.putUChar("sparart", b[0] == '2' ? 2 : 1); p.putUInt("stuerze", 0); p.putBool("marke", false); p.putBool("schutz", false); p.end(); neustartUm = millis() + 800;   // Bluetooth lässt sich nur beim Start weglassen
  return httpd_resp_sendstr(r, "ok");
}
esp_err_t vergessenPost(httpd_req_t *r) { NUR_EIGENE; vergessen = true; return httpd_resp_sendstr(r, "ok"); }
esp_err_t updatePost(httpd_req_t *r) {
  NUR_EIGENE;
  if (!updateOffen()) return httpd_resp_send_err(r, HTTPD_403_FORBIDDEN, "Erst freigeben: Knopf auf der Seite, dann zweimal kurz auf die Waage drücken");
  if (updateLaeuft || r->content_len < 100000 || !Update.begin(r->content_len)) return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "Datei passt nicht");
  updateLaeuft = true; static uint8_t b[1024]; size_t rest = r->content_len; int still = 0;
  while (rest) {
    int k = httpd_req_recv(r, (char *)b, min(rest, sizeof b));
    if (k == HTTPD_SOCK_ERR_TIMEOUT && ++still < 4) continue;
    if (k <= 0 || Update.write(b, k) != (size_t)k) { Update.abort(); updateLaeuft = false; return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "abgebrochen, alte Fassung bleibt"); }
    still = 0; rest -= k;
  }
  bool gut = Update.end(true); updateLaeuft = false;
  if (!gut) return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "Datei beschädigt, alte Fassung bleibt");
  neustartUm = millis() + 800; return httpd_resp_sendstr(r, "ok");
}
esp_err_t seiteGet(httpd_req_t *r) {
  httpd_resp_set_type(r, "text/html; charset=utf-8"); httpd_resp_set_hdr(r, "Connection", "close"); httpd_resp_set_hdr(r, "Cache-Control", "no-cache"); httpd_resp_set_hdr(r, "ETag", "\"" FASSUNG "\"");
  char h[24]; if (httpd_req_get_hdr_value_str(r, "If-None-Match", h, sizeof h) == ESP_OK && strstr(h, "\"" FASSUNG "\"")) { httpd_resp_set_status(r, "304 Not Modified"); return httpd_resp_send(r, nullptr, 0); }   // schon im Browser: nichts übertragen
  httpd_resp_set_hdr(r, "Content-Encoding", "gzip");
  return httpd_resp_send(r, (const char *)SEITE_GZ, sizeof SEITE_GZ);
}
// Akkuzeichen: b[9], Bit 1 bis 3 vermutlich drei Balken, beim Laden laufen sie durch. Ziffern ganz leer = Waage aus, auch wenn die Anzeige wegen des Ladens weiterläuft.
uint8_t akkuBild = 0; uint32_t akkuNeu = 0, leerBild = 0;
bool nurAkkuzeichen(const uint8_t *b, int n, uint32_t j) {
  if (n >= 10) { if (akkuBild && b[9] && b[9] != akkuBild) akkuNeu = j; if (b[9]) akkuBild = b[9]; }
  for (int i = 1; i < 9; i++) if (b[i]) return false;
  leerBild = j; return true;
}
bool laedt() { return akkuNeu && millis() - akkuNeu < 5000; }
bool nurLaden() { return laedt() && leerBild && millis() - leerBild < 2000; }
String akkuJson() {
  char t[80]; snprintf(t, sizeof t, ",\"akku\":{\"zeichen\":\"%02X\",\"balken\":%d,\"laedt\":%s}", akkuBild, akkuBild ? __builtin_popcount(akkuBild & 0x0E) : -1, laedt() ? "true" : "false"); return t;
}
String diagnose() {
  String t = ",\"anzeige\":{\"roh\":\""; char h[4]; for (int i = 0; i < rohN; i++) { snprintf(h, sizeof h, "%02X", roh[i]); t += h; }
  return t + "\",\"null_max\":" + nullMax + ",\"eins_min\":" + einsMin + ",\"wach\":" + (wach ? "true" : "false") + "}";
}
// Letzter Absturz aus dem Flash. Nur Adressen, nie Speicherinhalt: Dort könnte das WLAN-Kennwort stehen.
void absturzLesen() {
#if CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH && CONFIG_ESP_COREDUMP_DATA_FORMAT_ELF
  esp_core_dump_summary_t *z = (esp_core_dump_summary_t *)malloc(sizeof *z); if (!z) return;
  if (esp_core_dump_get_summary(z) == ESP_OK) {
    char t[160]; snprintf(t, sizeof t, "{\"elf\":\"%.8s\",\"task\":\"%.15s\",\"pc\":\"%08lX\",\"ra\":\"%08lX\",\"grund\":%lu,\"wert\":\"%08lX\",\"stapel\":\"", (const char *)z->app_elf_sha256, z->exc_task,
      (unsigned long)z->exc_pc, (unsigned long)z->ex_info.ra, (unsigned long)z->ex_info.mcause, (unsigned long)z->ex_info.mtval);
    absturz = t; int n = 0;
    for (uint32_t i = 0; i + 4 <= z->exc_bt_info.dump_size && i + 4 <= sizeof z->exc_bt_info.stackdump && n < 24; i += 4) {
      uint32_t a; memcpy(&a, z->exc_bt_info.stackdump + i, 4);
      if ((a >= 0x42000000 && a < 0x42200000) || (a >= 0x40380000 && a < 0x403E0000)) { snprintf(t, sizeof t, n++ ? " %08lX" : "%08lX", (unsigned long)a); absturz += t; }
    }
    absturz += "\"}";
  }
  free(z);
#endif
}
void schutzStart() {
  if (rtcMarke == 0x57414147 && esp_reset_reason() != ESP_RST_POWERON && rtcDrin == 1) { hing = true; hingNr = rtcNr; hingPlanMs = rtcPlanMs; }
  rtcMarke = 0x57414147; rtcDrin = 0; rtcNr = rtcPlanMs = 0;
  Preferences p; p.begin("waage"); starts = p.getUInt("starts", 0) + 1; p.putUInt("starts", starts); stuerze = p.getUInt("stuerze", 0); schutz = p.getBool("schutz", false);
  if (p.getBool("marke", false)) {
    p.putBool("marke", false); if (esp_reset_reason() != ESP_RST_SW) p.putUInt("stuerze", ++stuerze);
    if (sparen && stuerze >= STURZ_MAX) { sparen = false; schutz = true; p.putBool("sparen", false); p.putBool("schutz", true); }
  }
  p.end(); absturzLesen();
}
void schutzMarke() { if (marke || Serial.isPlugged()) return;   // am Rechner schläft er nicht, Umstecken ist dann kein Absturz
  marke = true; Preferences p; p.begin("waage"); p.putBool("marke", true); p.end(); }
void schutzPflege() {   // 10 min mit Schlaf überstanden: Zähler zurück
  static uint32_t seit = 0; static bool gut = false; if (!marke) { seit = millis(); return; } if (gut || millis() - seit < RUHIG) return;
  gut = true; stuerze = 0; Preferences p; p.begin("waage"); p.putBool("marke", false); p.putUInt("stuerze", 0); p.end();
}
String neustartJson() {
  return String(",\"neustart\":{\"grund\":") + (int)esp_reset_reason() + ",\"starts\":" + starts + ",\"stuerze\":" + stuerze + ",\"schutz\":" + (schutz ? "true" : "false") + ",\"stufe\":" + sparStufe + ",\"absturz\":" + absturz + "}";
}
esp_err_t standGet(httpd_req_t *r) {
  httpd_resp_set_type(r, "application/json"); httpd_resp_set_hdr(r, "Connection", "close"); httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  bool da = WiFi.status() == WL_CONNECTED;
  String j = "{\"name\":\"" + alsJson(name) + "\",\"adresse\":\"http://" + netzname + ".local\",\"ip\":\"" + (da ? WiFi.localIP().toString() : String("")) + "\",\"wlan\":\"" + alsJson(da ? WiFi.SSID() : String("")) +
    "\",\"empfang\":" + (da ? WiFi.RSSI() : 0) + ",\"einrichtung\":" + (einrichtung ? "true" : "false") + ",\"probe\":" + (probeSeit ? (millis() - probeSeit > 20000 ? "\"fehler\"" : "\"laeuft\"") : "null") +
    ",\"fassung\":\"" FASSUNG "\",\"modell\":\"" MODELL "\",\"update\":" + (updateOffen() ? "true" : "false") + ",\"freigabe\":" + (freiBis && (int32_t)(millis() - freiBis) <= 0 ? "true" : "false") + ",\"sparen\":" + (sparen ? "true" : "false") + ",\"schlaf\":{\"stoert\":" + (schlafStoert ? "true" : "false") + ",\"fehlwecken\":" + fehlWecken + ",\"pegel\":" + (ruhePegel == 0xFF ? -1 : ruhePegel) + ",\"lauf_ms\":" + millis() + ",\"geschlafen_ms\":" + geschlafenMs + ",\"phasen\":" + schlafZahl + (hing ? String(",\"hing\":{\"phase\":") + hingNr + ",\"plan_ms\":" + hingPlanMs + "}" : String("")) + "}" + diagnose() + akkuJson() + neustartJson() + ",\"sucht\":" + (suchen || sucht ? "true" : "false") + ",\"netze\":" + netzListe() + "}";
  return httpd_resp_send(r, j.c_str(), j.length());
}
esp_err_t wlanPost(httpd_req_t *r) {   // Rumpf: Name \n Kennwort. 
  NUR_EIGENE; char b[100];
  if (!rumpf(r, b, sizeof b)) return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "Laenge");
  char *p = strchr(b, '\n');
  if (!p || p == b || p - b > 32 || strlen(p + 1) > 64 || (strlen(p + 1) && strlen(p + 1) < 8)) return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "Eingabe");
  *p = 0; strlcpy(neuSsid, b, sizeof neuSsid); strlcpy(neuPass, p + 1, sizeof neuPass); memset(b, 0, sizeof b);
  neueDaten = true;
  return httpd_resp_sendstr(r, "ok");
}
esp_err_t suchenPost(httpd_req_t *r) {
  NUR_EIGENE; suchen = true; return httpd_resp_sendstr(r, "ok");
}
esp_err_t umleiten(httpd_req_t *r, httpd_err_code_t) {
  if (!einrichtung) return httpd_resp_send_err(r, HTTPD_404_NOT_FOUND, "gibt es nicht");
  httpd_resp_set_status(r, "302 Found"); httpd_resp_set_hdr(r, "Location", "http://192.168.4.1/"); httpd_resp_set_hdr(r, "Connection", "close");
  return httpd_resp_send(r, "", 0);
}
void serverStart() {
  httpd_config_t c = HTTPD_DEFAULT_CONFIG();
  c.max_open_sockets = 7; c.max_uri_handlers = 10; c.stack_size = 6144; c.keep_alive_enable = true; c.keep_alive_idle = sparen ? 30 : 5; c.keep_alive_interval = 3; c.keep_alive_count = 3;
  if (httpd_start(&srv, &c) != ESP_OK) { Serial.println("Webserver startet nicht"); srv = nullptr; return; }
  httpd_uri_t ws = {}; ws.uri = "/snapshot"; ws.method = HTTP_GET; ws.handler = wsGet; ws.is_websocket = true;
  httpd_uri_t a = {}; a.uri = "/"; a.method = HTTP_GET; a.handler = seiteGet;
  httpd_uri_t n = {}; n.uri = "/stand"; n.method = HTTP_GET; n.handler = standGet;
  httpd_uri_t w = {}; w.uri = "/wlan"; w.method = HTTP_POST; w.handler = wlanPost;
  httpd_register_uri_handler(srv, &ws); httpd_register_uri_handler(srv, &a); httpd_register_uri_handler(srv, &n); httpd_register_uri_handler(srv, &w);
  const struct { const char *u; esp_err_t (*f)(httpd_req_t *); } po[] = {{"/name", namePost}, {"/vergessen", vergessenPost}, {"/suchen", suchenPost}, {"/update", updatePost}, {"/sparen", sparenPost}, {"/freigeben", freigebenPost}};
  for (auto &x : po) { httpd_uri_t q = {}; q.uri = x.u; q.method = HTTP_POST; q.handler = x.f; httpd_register_uri_handler(srv, &q); }
  httpd_register_err_handler(srv, HTTPD_404_NOT_FOUND, umleiten);
}

// ---------- WLAN ----------
DNSServer dns; uint32_t wegSeit = 0, versuch = 0; bool war = false;
int gesehenNetze = 0;
void merkeNetze(int n) {
  gesehenNetze = n; if (n < 0) return; String netze = "[";
  for (int i = 0; i < n && i < 20; i++) {
    String s = WiFi.SSID(i), e; if (!s.length()) continue;
    for (char c : s) { if (c == '"' || c == '\\') e += '\\'; if ((uint8_t)c >= 32) e += c; }
    if (netze.indexOf("\"" + e + "\"") >= 0) continue;
    if (netze.length() > 1) netze += ','; netze += "\"" + e + "\"";
  }
  netze += "]"; WiFi.scanDelete();
  xSemaphoreTake(netzSperre, portMAX_DELAY); ::netze = netze; xSemaphoreGive(netzSperre);
}
void einrichtungAn() {
  WiFi.mode(WIFI_AP_STA); merkeNetze(WiFi.scanNetworks());
  bool auf = WiFi.softAP(apName().c_str(), "kaffeewaage", 6); delay(100); WiFi.setTxPower(FUNK_LEISTUNG);
  dns.start(53, "*", WiFi.softAPIP()); einrichtung = true;
  Serial.printf("Einrichtung %s: WLAN %s, Kanal %d, Leistung %d, %d Netze gesehen\n", auf ? "offen" : "FEHLER", WiFi.softAPSSID().c_str(), WiFi.channel(), WiFi.getTxPower(), gesehenNetze);
}
void wlanPflege() {
  if (suchen && !sucht) { suchen = false; sucht = WiFi.scanNetworks(true) == WIFI_SCAN_RUNNING; }   // läuft nebenher, das Gewicht geht weiter
  if (sucht) { int n = WiFi.scanComplete(); if (n != WIFI_SCAN_RUNNING) { sucht = false; merkeNetze(n); } }
  if (vergessen) { vergessen = false; delay(300); WiFi.disconnect(true, true); delay(200); ESP.restart(); }
  if (neueDaten && !sucht) {
    neueDaten = false; delay(300); Serial.println("WLAN-Daten erhalten, verbinde");
    WiFi.persistent(true); WiFi.begin(neuSsid, neuPass); memset(neuPass, 0, sizeof neuPass); versuch = wegSeit = probeSeit = millis();
  }
  bool da = WiFi.status() == WL_CONNECTED;
  if (da && !war) {
    war = true; probeSeit = 0; if (einrichtung) schliessUm = millis() + 20000;   // so lange zeigt die Seite noch die neue Adresse
    MDNS.end();   // Stromsparen bleibt an: neben Bluetooth ist es Pflicht
    if (MDNS.begin(netzname.c_str())) { MDNS.addService("_rocketwaage", "_tcp", 80); MDNS.addServiceTxt("_rocketwaage", "_tcp", "v", "1"); }
    Serial.printf("WLAN verbunden, %s, %d dBm\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
  }
  if (da && einrichtung) {
    dns.processNextRequest();
    if ((int32_t)(millis() - schliessUm) > 0) { einrichtung = false; dns.stop(); WiFi.softAPdisconnect(true); WiFi.mode(WIFI_STA); }
  }
  if (!da) {
    if (war) { war = false; wegSeit = versuch = millis(); Serial.println("WLAN weg"); }
    if (einrichtung) dns.processNextRequest();
    else if (millis() - wegSeit > 180000) einrichtungAn();
    if (WiFi.SSID().length() == 0 && !neuSsid[0]) return;
    if (millis() - versuch > 30000 && !(einrichtung && WiFi.softAPgetStationNum())) { versuch = millis(); WiFi.reconnect(); }
  }
}

// ---------- Ablauf ----------
volatile int bleZahl = 0; volatile bool bleWerben = false;
uint32_t gesehen = 0, nr = 0, verworfen = 0, startNr = 0;   // startNr: zufällig je Einschalten
// Die Waage geht 3 min nach der letzten Gewichtsänderung aus, Tippen verlängert das nicht. "an" heißt: soll an bleiben, dann wieder einschalten.
bool gewichtDa = false; uint32_t aktiv = 0, anVersuch = 0; float bezug = 1e9;
bool waageAn() { return gesehen && millis() - gesehen < 2000; }
void melde(const char *t, int fd = -1) { Serial.println(t); sende(fd, t); }
void bleGewicht(int32_t cg, uint32_t ms, uint32_t n, bool ok, uint8_t grund);
void fehlwert(const char *grund) {
  char t[96]; snprintf(t, sizeof t, "{\"grams\":null,\"ms\":%lu,\"nr\":%lu,\"ok\":false,\"grund\":\"%s\"}", millis(), ++nr, grund); melde(t);
  bleGewicht(0, millis(), nr, false, !strcmp(grund, "aus") ? NWP_G_AUS : !strcmp(grund, "ueberlast") ? NWP_G_UEBERLAST : NWP_G_LESEFEHLER);
}
void antwortPaket(const nwp_befehl_t &b, const char *f);
void fuehreAus(const Befehl &k) {
  char t[260]; const char *f = nullptr; const bool lief = waageAn();
  if (!strcmp(k.cmd, "info")) {
    snprintf(t, sizeof t, "{\"type\":\"info\",\"cmd\":\"info\",\"v\":1,\"fassung\":\"" FASSUNG "\",\"modell\":\"" MODELL "\",\"start\":%lu,\"rssi\":%d,\"ms\":%lu,\"an\":%s,\"verworfen\":%lu,\"ble\":%d,\"speicher\":%u,\"tiefster\":%u}",
             startNr, WiFi.RSSI(), millis(), waageAn() ? "true" : "false", verworfen, bleZahl, ESP.getFreeHeap(), ESP.getMinFreeHeap());
    if (k.fd == -1) Serial.println(t); else if (k.fd >= 0) sende(k.fd, t);
    return;
  }
  if (!strcmp(k.cmd, "tare")) { if (!waageAn()) f = "aus"; else if (!druecke(DRUCK_KURZ)) f = "beschaeftigt"; }
  else if (!strcmp(k.cmd, "an")) { wach = !sparen; if (!waageAn()) { if (druecke(DRUCK_KURZ)) anVersuch = millis(); else f = "beschaeftigt"; } }   // an ist schon an: nicht drücken, das wäre Tara
  else if (!strcmp(k.cmd, "aus")) { wach = false; if (waageAn() && !druecke(DRUCK_LANG)) f = "beschaeftigt"; }
  else if (k.fd == -1 && k.cmd[0] == 'd' && atoi(k.cmd + 1) >= 20 && atoi(k.cmd + 1) <= 1500) { if (!druecke(atoi(k.cmd + 1))) f = "beschaeftigt"; }   // Versuch über USB
  else f = "unbekannt";
  if (k.fd == -3) { antwortPaket(k.p, f); return; }
  if (f) snprintf(t, sizeof t, "{\"type\":\"error\",\"cmd\":\"%s\",\"grund\":\"%s\"}", f[0] == 'u' ? "?" : k.cmd, f);
  else if (!strcmp(k.cmd, "an")) {   // neustart: war aus, erstes Gewicht in rund 3 s; rest_s: geht ohne Gewichtsänderung frühestens dann von selbst aus
    uint32_t still = (millis() - aktiv) / 1000, rest = lief ? (still < SELBST_AUS / 1000 ? SELBST_AUS / 1000 - still : 0) : SELBST_AUS / 1000;
    snprintf(t, sizeof t, "{\"type\":\"ok\",\"cmd\":\"an\",\"neustart\":%s,\"rest_s\":%lu}", lief ? "false" : "true", rest);
  }
  else snprintf(t, sizeof t, "{\"type\":\"ok\",\"cmd\":\"%s\"}", k.cmd);
  if (k.fd < 0) Serial.println(t); else sende(k.fd, t);
}

// ---------- Bluetooth ----------
// Dienst FFF0 / FFF4 / 36F5: eigene Umsetzung nach der Beschreibung https://decentespresso.com/decentscale_api (keine Verbindung zu Decent).
#define DIENST "8b1f0001-6a5c-4d0e-9c1b-7a6f5e4d3c2b"
#define WERT   "8b1f0002-6a5c-4d0e-9c1b-7a6f5e4d3c2b"
#define BEFEHL "8b1f0003-6a5c-4d0e-9c1b-7a6f5e4d3c2b"
BLECharacteristic *offen = nullptr, *paket = nullptr;
nwp_antwort_t letzteAntwort = {}; bool letzteDa = false;
void antwortSenden() {
  uint8_t p[NWP_L_ANTWORT]; nwp_antwort_bauen(p, &letzteAntwort);
  if (bleZahl) { paket->setValue(p, sizeof p); paket->notify(); }
}
void antwortPaket(const nwp_befehl_t &b, const char *f) {
  uint8_t g = !f ? NWP_G_KEINER : !strcmp(f, "aus") ? NWP_G_AUS : !strcmp(f, "beschaeftigt") ? NWP_G_BESCHAEFTIGT : NWP_G_UNBEKANNT;
  letzteAntwort = {startNr, b.maschine, b.nr, b.cmd, (uint8_t)(f ? 0 : 1), g}; letzteDa = true; antwortSenden();
}
// Wiederholter Befehl: nur die Antwort noch einmal, nie zweimal drücken
bool paketAnnehmen(const nwp_befehl_t &b) {
  if (b.waage != startNr) { nwp_antwort_t v = letzteAntwort; letzteAntwort = {startNr, b.maschine, b.nr, b.cmd, 0, NWP_G_START}; antwortSenden(); letzteAntwort = v; return false; }
  if (letzteDa && b.maschine == letzteAntwort.maschine) {
    if (b.nr == letzteAntwort.nr) { antwortSenden(); return false; }
    if ((int32_t)(b.nr - letzteAntwort.nr) < 0) { nwp_antwort_t v = letzteAntwort; letzteAntwort = {startNr, b.maschine, b.nr, b.cmd, 0, NWP_G_ALT}; antwortSenden(); letzteAntwort = v; return false; }
  }
  return true;
}
class BleServer : public BLEServerCallbacks {
  void onConnect(BLEServer *) override { bleZahl = bleZahl + 1; bleWerben = true; }
  void onDisconnect(BLEServer *) override { if (bleZahl > 0) bleZahl = bleZahl - 1; bleWerben = true; }
};
class BleOffen : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) override {
    uint8_t *d = c->getData(); size_t n = c->getLength(); Befehl k = {}; k.fd = -2;
    if (n < 3 || d[0] != 0x03) return;
    if (d[1] == 0x0F) strcpy(k.cmd, "tare");
    else if (d[1] == 0x0A && d[2] == 0x02) strcpy(k.cmd, "aus");
    else if (d[1] == 0x0A && d[2] == 0x01) strcpy(k.cmd, "an");
    else return;
    xQueueSend(befehle, &k, 0);
  }
};
class BlePaket : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) override {
    Befehl k = {}; k.fd = -3; if (!nwp_befehl_lesen(c->getData(), c->getLength(), &k.p)) return;
    strcpy(k.cmd, k.p.cmd == NWP_TARE ? "tare" : k.p.cmd == NWP_AN ? "an" : k.p.cmd == NWP_AUS ? "aus" : "?");
    xQueueSend(befehle, &k, 0);
  }
};
void bleStart() {
  BLEDevice::init(name.c_str()); BLEDevice::setMTU(64);
  BLEServer *b = BLEDevice::createServer(); b->setCallbacks(new BleServer());
  BLEService *d = b->createService(BLEUUID((uint16_t)0xFFF0));
  offen = d->createCharacteristic(BLEUUID((uint16_t)0xFFF4), BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY); offen->addDescriptor(new BLE2902());
  d->createCharacteristic(BLEUUID((uint16_t)0x36F5), BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR)->setCallbacks(new BleOffen()); d->start();
  BLEService *e = b->createService(DIENST);
  paket = e->createCharacteristic(WERT, BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY); paket->addDescriptor(new BLE2902());
  e->createCharacteristic(BEFEHL, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR)->setCallbacks(new BlePaket()); e->start();
  BLEAdvertising *a = BLEDevice::getAdvertising(); a->addServiceUUID(BLEUUID(DIENST)); a->setScanResponse(true); BLEDevice::startAdvertising();
  Serial.println("Bluetooth bereit");
}
void bleGewicht(int32_t cg, uint32_t ms, uint32_t n, bool ok, uint8_t grund) {
  static int alt = 0;
  if (bleWerben) { bleWerben = false; if (bleZahl < 3) BLEDevice::startAdvertising(); }
  if (!bleZahl) return;
  nwp_gewicht_t g = {startNr, n, ms, cg, (uint8_t)ok, grund}; uint8_t p[NWP_L_GEWICHT]; nwp_gewicht_bauen(p, &g);
  paket->setValue(p, sizeof p); paket->notify();
  if (!ok) return;
  int z = cg / 10; uint8_t q[7] = {0x03, (uint8_t)(z == alt ? 0xCE : 0xCA), (uint8_t)(z >> 8), (uint8_t)z, 0, 0, 0}; alt = z;
  for (int i = 0; i < 6; i++) q[6] ^= q[i];
  offen->setValue(q, 7); offen->notify();
}
void setup() {
  gpio_set_level((gpio_num_t)TASTE, 1); pinMode(TASTE, OUTPUT_OPEN_DRAIN);   // Pegel vor dem Ausgang, sonst liegt die Taste beim Start kurz auf Masse
  Serial.begin(115200); Serial.setTxTimeoutMs(5); Serial.setTimeout(20); pinMode(CLK, INPUT); pinMode(STB, INPUT);
  esp_timer_create_args_t a = {}; a.callback = loslassen; a.name = "taste"; esp_timer_create(&a, &losTimer);
  befehle = xQueueCreate(8, sizeof(Befehl));
  nameLaden(); schutzStart(); esp_reset_reason_t g = esp_reset_reason();
  if (g == ESP_RST_POWERON) fensterAuf();
  WiFi.setHostname(netzname.c_str()); WiFi.mode(WIFI_STA); WiFi.setTxPower(FUNK_LEISTUNG); WiFi.setAutoReconnect(true);
  delay(100); wegSeit = versuch = millis();
  bool bekannt = WiFi.SSID().length() > 0;
  if (!bekannt) { wifi_config_t c; bekannt = esp_wifi_get_config(WIFI_IF_STA, &c) == ESP_OK && c.sta.ssid[0]; }
  WiFi.enableIPv6();   // sonst warten Mac und iPhone bei jedem Aufruf von waage.local 5 s auf eine IPv6-Antwort
  WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t i) { Serial.printf("WLAN getrennt, Grund %d (%s), bei %lu ms\n", i.wifi_sta_disconnected.reason, WiFi.disconnectReasonName((wifi_err_reason_t)i.wifi_sta_disconnected.reason), millis()); }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t) { Serial.printf("WLAN angemeldet bei %lu ms\n", millis()); }, ARDUINO_EVENT_WIFI_STA_CONNECTED);
  if (bekannt) WiFi.begin(); else einrichtungAn();
  while (!startNr) startNr = esp_random();   // Funk läuft schon, also echter Zufall
  serverStart(); if (sparen) sparStart(); else bleStart();
  Serial.printf("Speicher frei %u, tiefster %u\n", ESP.getFreeHeap(), ESP.getMinFreeHeap());
}
// Ruhepegel beider Leitungen mit passendem Zug prüfen. Nur wenn sie 2 s still stehen, taugt der andere Pegel zum Wecken.
bool ruhigePegel(uint8_t &p) {
  gpio_set_pull_mode((gpio_num_t)CLK, GPIO_FLOATING); gpio_set_pull_mode((gpio_num_t)STB, GPIO_FLOATING); delay(5);
  p = digitalRead(CLK) | digitalRead(STB) << 1;
  gpio_set_pull_mode((gpio_num_t)CLK, p & 1 ? GPIO_PULLUP_ONLY : GPIO_PULLDOWN_ONLY); gpio_set_pull_mode((gpio_num_t)STB, p & 2 ? GPIO_PULLUP_ONLY : GPIO_PULLDOWN_ONLY); delay(5);
  bool still = true;
  for (uint32_t t = millis(); still && millis() - t < 2000;) { for (int i = 0; i < 2000 && still; i++) { uint32_t r = lies(); still = ((r >> CLK & 1) | (r >> STB & 1) << 1) == p; } delay(1); }
  if (!still) { gpio_set_pull_mode((gpio_num_t)CLK, GPIO_FLOATING); gpio_set_pull_mode((gpio_num_t)STB, GPIO_FLOATING); }
  return still;
}
void wachHalten(bool an) {   // solange die Waage an ist: voller Takt und kein Schlaf, sonst stimmen die Bitlängen nicht
  static bool ist = false; if (an == ist) return; ist = an;
#if CONFIG_PM_ENABLE
  if (wachSperre) { if (an) esp_pm_lock_acquire(wachSperre); else esp_pm_lock_release(wachSperre); }
#endif
  esp_wifi_set_ps(an ? WIFI_PS_MIN_MODEM : WIFI_PS_MAX_MODEM);   // MAX: hört nur jedes dritte Funkfeuer, rund 0,3 s Verzug
}
void leitungWeckt(void *) {   // Pegelunterbrechung: sofort abschalten, sonst käme sie ohne Ende
  gpio_intr_disable((gpio_num_t)CLK); gpio_intr_disable((gpio_num_t)STB); weckruf = true;
  Befehl k = {}; k.fd = -4; BaseType_t h = pdFALSE; xQueueSendFromISR(befehle, &k, &h); if (h) portYIELD_FROM_ISR();
}
void scharfStellen(uint8_t p) {
  weckruf = false; scharf = true;
  for (int i = 0; i < 2; i++) { gpio_num_t g = (gpio_num_t)(i ? STB : CLK); gpio_int_type_t a = p >> i & 1 ? GPIO_INTR_LOW_LEVEL : GPIO_INTR_HIGH_LEVEL; gpio_wakeup_enable(g, a); }
  gpio_intr_enable((gpio_num_t)CLK); gpio_intr_enable((gpio_num_t)STB);
}
void entschaerfen() {
  if (!scharf) return; scharf = false;
  for (gpio_num_t g : {(gpio_num_t)CLK, (gpio_num_t)STB}) { gpio_intr_disable(g); gpio_wakeup_disable(g); gpio_sleep_sel_dis(g); gpio_set_pull_mode(g, GPIO_FLOATING); }
}
#if CONFIG_PM_LIGHT_SLEEP_CALLBACKS
esp_err_t schlaeftEin(int64_t us, void *) { rtcNr = schlafZahl + 1; rtcPlanMs = us / 1000; rtcDrin = 1; return ESP_OK; }
esp_err_t geschlafen(int64_t us, void *) { static uint32_t rest = 0; rtcDrin = 0; if (us > 0) schlafZahl = schlafZahl + 1; rest += us; geschlafenMs = geschlafenMs + rest / 1000; rest %= 1000; return ESP_OK; }
#endif
void sparStart() {
  gpio_install_isr_service(0);
  for (gpio_num_t g : {(gpio_num_t)CLK, (gpio_num_t)STB}) { gpio_intr_disable(g); gpio_isr_handler_add(g, leitungWeckt, nullptr); gpio_intr_disable(g); gpio_sleep_sel_dis(g); }
  gpio_sleep_sel_dis((gpio_num_t)TASTE); esp_sleep_enable_gpio_wakeup();
  bool quarz = esp_sleep_pd_config(ESP_PD_DOMAIN_XTAL, ESP_PD_OPTION_ON) == ESP_OK;   // ohne das hängt er, dann lieber gar nicht schlafen
#if CONFIG_PM_ENABLE
  esp_pm_lock_create(ESP_PM_CPU_FREQ_MAX, 0, "waage", &wachSperre); wachHalten(true);
#if CONFIG_PM_LIGHT_SLEEP_CALLBACKS
  esp_pm_sleep_cbs_register_config_t c = {}; c.enter_cb = schlaeftEin; c.exit_cb = geschlafen; esp_pm_light_sleep_register_cbs(&c);
#endif
  esp_pm_config_t p = {}; p.max_freq_mhz = 160; p.min_freq_mhz = 40; p.light_sleep_enable = sparStufe == 1 && quarz;
  if (esp_pm_configure(&p) != ESP_OK) Serial.println("Light Sleep geht nicht");
#else
  wachHalten(true);
#endif
}
// Sparmodus, Waage aus: wartet schlafend bis zu 1 s auf Befehl oder Taste. false = jetzt die Anzeige lesen
bool ruhen() {
  static uint32_t ausSeit = 0, horchBis = 0, pause = 0; static bool horcht = false; uint32_t j = millis();
  if (!sparen) return false;
  if (waageAn() || gedrueckt || einrichtung || updateLaeuft || (anVersuch && j - anVersuch < 6000)) { ausSeit = j; horcht = false; if (waageAn()) schlafStoert = false; entschaerfen(); wachHalten(true); return false; }
  if (j - ausSeit < 3000) return false;                                             // kurze Lücke in der Anzeige ist noch kein Aus
  if (horcht) { if ((int32_t)(horchBis - j) > 0) return false; horcht = false; if (!schlafStoert) { fehlWecken++; pause = j + 5000; } }
  if (!scharf && (int32_t)(j - pause) >= 0) {
    if (ruhigePegel(ruhePegel)) { schlafStoert = false; scharfStellen(ruhePegel); }
    else { schlafStoert = true; pause = millis() + 60000; }
  }
  schutzMarke(); wachHalten(false); Befehl v; xQueuePeek(befehle, &v, pdMS_TO_TICKS(1000));
  if (weckruf || schlafStoert) { bool w = weckruf; weckruf = false; entschaerfen(); wachHalten(true); horcht = true; horchBis = millis() + (w ? 3000 : 400); if (w) schlafStoert = false; }   // ohne brauchbaren Ruhepegel: jede Sekunde kurz selbst nachsehen
  return true;
}
// "an" vom ESP selbst zählt nicht: Nur wer an der Taste einschaltet, öffnet das Update
void tasteErkennen(bool an) {
  static uint32_t aus = 0; static bool war = true; uint32_t j = millis();
  if (an && !war && aus && j - aus > 1500 && (!anVersuch || j - anVersuch > 8000)) fensterAuf();
  if (an) aus = 0; else if (!aus && j > 4000) aus = j;
  war = an;
}
// Neue Fassung gilt erst, wenn sie 20 s lang läuft und im WLAN oder in der Einrichtung ist. Startet sie vorher neu, kehrt der Bootlader zur alten zurück.
extern "C" bool verifyRollbackLater() { return true; }
void fassungBestaetigen() {
  static bool fertig = false; if (fertig || millis() < 20000 || !srv || (!einrichtung && WiFi.status() != WL_CONNECTED)) return;
  fertig = true; esp_ota_mark_app_valid_cancel_rollback();
}
void loop() {
  static uint32_t ausMeldung = 0;
  delay(1); wlanPflege(); fassungBestaetigen(); schutzPflege();
  Befehl k;
  if (Serial.available()) { String z = Serial.readStringUntil('\n'); z.trim(); k = {}; k.fd = -1; strlcpy(k.cmd, z.c_str(), sizeof k.cmd); fuehreAus(k); }
  while (xQueueReceive(befehle, &k, 0)) if (k.fd != -4 && (k.fd != -3 || paketAnnehmen(k.p))) fuehreAus(k);
  if (neustartUm && (int32_t)(millis() - neustartUm) > 0) ESP.restart();
  if (updateLaeuft) { delay(20); return; }
  static bool warAn = false; bool istAn = waageAn(); tasteErkennen(istAn);
  if (istAn && !warAn) { aktiv = millis(); gewichtDa = false; }
  if (warAn && !istAn && wach) {
    uint32_t still = millis() - aktiv;
    if (!gewichtDa) { wach = false; melde("{\"type\":\"ereignis\",\"was\":\"aus\",\"grund\":\"kein_gewicht\"}"); }   // Akku leer oder Fehlerbild: nicht endlos wieder einschalten
    else if (still < SELBST_AUS) { wach = false; melde("{\"type\":\"ereignis\",\"was\":\"aus\",\"grund\":\"taste\"}"); }   // von Hand ausgeschaltet: aus lassen
    else melde("{\"type\":\"ereignis\",\"was\":\"neustart\",\"grund\":\"selbstabschaltung\"}");
  }
  if (wach && !istAn && !nurLaden() && millis() - anVersuch > 5000 && druecke(DRUCK_KURZ)) anVersuch = millis();
  warAn = istAn;
  if (ruhen()) { if (millis() - ausMeldung > 2500) { ausMeldung = millis(); fehlwert("aus"); } return; }
  if (sparen && gesehen && millis() - gesehen < 150) { Befehl v; xQueuePeek(befehle, &v, pdMS_TO_TICKS(150 - (millis() - gesehen))); return; }   // Rechner ruht bis kurz vor der nächsten Übertragung (alle 250 ms)
  uint8_t b[NB]; int u = 0, n = empfange(b, u);
  uint32_t jetzt = millis();
  if (!waageAn() && jetzt > 4000 && jetzt - ausMeldung > 1000) { ausMeldung = jetzt; fehlwert("aus"); }
  if (n < 10) return;
  if (nurAkkuzeichen(b, n, jetzt)) return;                   // Waage aus, lädt nur
  gesehen = jetzt;
  if (u && !klaeren(b)) { verworfen++; return; }
  char g[12]; int m = 0, punkte = 0, ziffern = 0, striche = 0; bool lesbar = true;
  for (int i = 5; i < 9; i++) {
    char z = ziffer(b[i]);
    if (z == '?') lesbar = false; if (z >= '0' && z <= '9') ziffern++; if (z == '-') striche++;
    if (z != ' ') g[m++] = z; if (b[i] & 0x80) { g[m++] = '.'; punkte++; }
  }
  g[m] = 0;
  if (punkte == 4) return;                                   // Einschaltbild 8.8.8.8.
  if (lesbar && !ziffern && striche > 1) { freigabePflege(0, true); fehlwert("ueberlast"); return; }
  if (!lesbar || !ziffern || punkte > 1 || striche > 1 || (striche && g[0] != '-')) { verworfen++; fehlwert("lesefehler"); return; }
  gewichtDa = true; float w = atof(g); freigabePflege(w, false); if (fabsf(w - bezug) >= 0.3f) { bezug = w; aktiv = jetzt; }
  char t[96]; snprintf(t, sizeof t, "{\"grams\":%.1f,\"ms\":%lu,\"nr\":%lu,\"ok\":true}", w, jetzt, ++nr);
  melde(t); bleGewicht(lroundf(w * 100), jetzt, nr, true, 0);
}
