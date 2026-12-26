// Kaffeewaage: liest das Gewicht aus der Anzeige und sendet es per WLAN (WebSocket /snapshot, Fassung 1)
// und per Bluetooth (eigener Dienst mit den Paketen aus n_waage_paket.h, dazu ein offenes Protokoll für andere Programme).
#include <WiFi.h>
#include <ESPmDNS.h>
#include <DNSServer.h>
#include "esp_http_server.h"
#include "esp_timer.h"
#include "esp_cpu.h"
#include "esp_wifi.h"
#include "soc/gpio_reg.h"
#include "modell.h"
#include "seite_gz.h"   // aus seite.h mit seite_packen.py
#include <Update.h>
#include "n_waage_paket.h"
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLE2902.h>
#include <Preferences.h>
#include <esp_mac.h>
#include <lwip/sockets.h>
#include <lwip/tcp.h>

#define FASSUNG "1.11"
struct Befehl { char cmd[8]; int fd; nwp_befehl_t p; };   // fd -1 = über USB, -2 = Bluetooth (offenes Protokoll), -3 = Paket über Bluetooth
struct Sendung { int fd; char text[260]; };   // fd -1 = an alle

QueueHandle_t befehle;
const int NB = 16;
const uint32_t US = 160;
static inline uint32_t IRAM_ATTR lies() { return REG_READ(GPIO_IN_REG); }
// Wartet auf die Übertragung mit Adressbefehl 0xC0, liefert Anzahl Bytes in b[], unsicher = Bits nahe der Schwelle
uint8_t zweifel[NB];   // je Byte: Bits nahe der Schwelle
int IRAM_ATTR empfange(uint8_t *b, int &unsicher) {
  const uint32_t C = 1u << CLK, S = 1u << STB;
  uint32_t t0 = millis();
  while (lies() & S) if (millis() - t0 > 700 || uxQueueMessagesWaiting(befehle)) return -1;   // Befehle warten nicht
  noInterrupts();
  int bits = 0; uint32_t start = esp_cpu_get_cycle_count(), ruhe = start; bool fertig = false;
  unsicher = 0; for (int i = 0; i < NB; i++) b[i] = zweifel[i] = 0;
  while (true) {
    uint32_t r = lies(), t = esp_cpu_get_cycle_count();
    if (r & S) {
      if (bits >= 16 && b[0] == 0xC0) { fertig = true; break; }
      if (bits) { bits = 0; unsicher = 0; for (int i = 0; i < NB; i++) b[i] = zweifel[i] = 0; ruhe = t; }
      if (t - ruhe > 300 * US) break;
    } else if (!(r & C)) {
      uint32_t f = t;
      while (!(lies() & C)) if (esp_cpu_get_cycle_count() - f > 1000 * US) { interrupts(); return -2; }
      uint32_t d = esp_cpu_get_cycle_count() - f;
      if (bits < NB * 8) {
        if (d > BIT_EINS * US / 100) b[bits / 8] |= 1 << (bits % 8);
        if (d > BIT_MAX * US / 100 || (d > BIT_VON * US / 100 && d < BIT_BIS * US / 100)) { unsicher++; zweifel[bits / 8] |= 1 << (bits % 8); }   // Pause durch Interrupt im Hauptchip verlängert
        bits++;
      }
    }
    if (t - start > 20000 * US) break;
  }
  interrupts();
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
const uint32_t UPDATE_FENSTER = 600000;        // Update nur in den ersten 10 min nach dem Einstecken: Wer es will, muss an der Waage sein
String alsJson(const String &s) { String e; for (char c : s) { if (c == '"' || c == '\\') e += '\\'; if ((uint8_t)c >= 32) e += c; } return e; }
void nameLaden() {
  Preferences p; p.begin("waage"); name = p.getString("name", "Waage"); p.end();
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
esp_err_t vergessenPost(httpd_req_t *r) { NUR_EIGENE; vergessen = true; return httpd_resp_sendstr(r, "ok"); }
esp_err_t updatePost(httpd_req_t *r) {
  NUR_EIGENE;
  if (millis() > UPDATE_FENSTER) return httpd_resp_send_err(r, HTTPD_403_FORBIDDEN, "Stecker kurz ziehen, dann innerhalb von 10 Minuten");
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
esp_err_t standGet(httpd_req_t *r) {
  httpd_resp_set_type(r, "application/json"); httpd_resp_set_hdr(r, "Connection", "close"); httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  bool da = WiFi.status() == WL_CONNECTED;
  String j = "{\"name\":\"" + alsJson(name) + "\",\"adresse\":\"http://" + netzname + ".local\",\"ip\":\"" + (da ? WiFi.localIP().toString() : String("")) + "\",\"wlan\":\"" + alsJson(da ? WiFi.SSID() : String("")) +
    "\",\"empfang\":" + (da ? WiFi.RSSI() : 0) + ",\"einrichtung\":" + (einrichtung ? "true" : "false") + ",\"probe\":" + (probeSeit ? (millis() - probeSeit > 20000 ? "\"fehler\"" : "\"laeuft\"") : "null") +
    ",\"fassung\":\"" FASSUNG "\",\"modell\":\"" MODELL "\",\"update\":" + (millis() < UPDATE_FENSTER ? "true" : "false") + ",\"sucht\":" + (suchen || sucht ? "true" : "false") + ",\"netze\":" + netzListe() + "}";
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
  c.max_open_sockets = 7; c.max_uri_handlers = 10; c.stack_size = 6144; c.keep_alive_enable = true; c.keep_alive_idle = 5; c.keep_alive_interval = 3; c.keep_alive_count = 3;
  if (httpd_start(&srv, &c) != ESP_OK) { Serial.println("Webserver startet nicht"); srv = nullptr; return; }
  httpd_uri_t ws = {}; ws.uri = "/snapshot"; ws.method = HTTP_GET; ws.handler = wsGet; ws.is_websocket = true;
  httpd_uri_t a = {}; a.uri = "/"; a.method = HTTP_GET; a.handler = seiteGet;
  httpd_uri_t n = {}; n.uri = "/stand"; n.method = HTTP_GET; n.handler = standGet;
  httpd_uri_t w = {}; w.uri = "/wlan"; w.method = HTTP_POST; w.handler = wlanPost;
  httpd_register_uri_handler(srv, &ws); httpd_register_uri_handler(srv, &a); httpd_register_uri_handler(srv, &n); httpd_register_uri_handler(srv, &w);
  const struct { const char *u; esp_err_t (*f)(httpd_req_t *); } po[] = {{"/name", namePost}, {"/vergessen", vergessenPost}, {"/suchen", suchenPost}, {"/update", updatePost}};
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
bool wach = false; uint32_t aktiv = 0, anVersuch = 0; float bezug = 1e9;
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
  else if (!strcmp(k.cmd, "an")) { wach = true; if (!waageAn()) { if (druecke(DRUCK_KURZ)) anVersuch = millis(); else f = "beschaeftigt"; } }   // an ist schon an: nicht drücken, das wäre Tara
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
  digitalWrite(TASTE, HIGH); pinMode(TASTE, OUTPUT_OPEN_DRAIN); digitalWrite(TASTE, HIGH);
  Serial.begin(115200); Serial.setTxTimeoutMs(5); Serial.setTimeout(20); pinMode(CLK, INPUT); pinMode(STB, INPUT);
  esp_timer_create_args_t a = {}; a.callback = loslassen; a.name = "taste"; esp_timer_create(&a, &losTimer);
  befehle = xQueueCreate(8, sizeof(Befehl));
  nameLaden(); WiFi.setHostname(netzname.c_str()); WiFi.mode(WIFI_STA); WiFi.setTxPower(FUNK_LEISTUNG); WiFi.setAutoReconnect(true);
  delay(100); wegSeit = versuch = millis();
  bool bekannt = WiFi.SSID().length() > 0;
  if (!bekannt) { wifi_config_t c; bekannt = esp_wifi_get_config(WIFI_IF_STA, &c) == ESP_OK && c.sta.ssid[0]; }
  WiFi.enableIPv6();   // sonst warten Mac und iPhone bei jedem Aufruf von waage.local 5 s auf eine IPv6-Antwort
  WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t i) { Serial.printf("WLAN getrennt, Grund %d (%s), bei %lu ms\n", i.wifi_sta_disconnected.reason, WiFi.disconnectReasonName((wifi_err_reason_t)i.wifi_sta_disconnected.reason), millis()); }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t) { Serial.printf("WLAN angemeldet bei %lu ms\n", millis()); }, ARDUINO_EVENT_WIFI_STA_CONNECTED);
  if (bekannt) WiFi.begin(); else einrichtungAn();
  while (!startNr) startNr = esp_random();   // Funk läuft schon, also echter Zufall
  serverStart(); bleStart();
  Serial.printf("Speicher frei %u, tiefster %u\n", ESP.getFreeHeap(), ESP.getMinFreeHeap());
}
void loop() {
  static uint32_t ausMeldung = 0;
  delay(1); wlanPflege();
  Befehl k;
  if (Serial.available()) { String z = Serial.readStringUntil('\n'); z.trim(); k = {}; k.fd = -1; strlcpy(k.cmd, z.c_str(), sizeof k.cmd); fuehreAus(k); }
  while (xQueueReceive(befehle, &k, 0)) if (k.fd != -3 || paketAnnehmen(k.p)) fuehreAus(k);
  if (neustartUm && (int32_t)(millis() - neustartUm) > 0) ESP.restart();
  if (updateLaeuft) { delay(20); return; }
  static bool warAn = false; bool istAn = waageAn();
  if (istAn && !warAn) aktiv = millis();
  if (warAn && !istAn && wach) {
    uint32_t still = millis() - aktiv;
    if (still < SELBST_AUS) { wach = false; melde("{\"type\":\"ereignis\",\"was\":\"aus\",\"grund\":\"taste\"}"); }   // von Hand ausgeschaltet: aus lassen
    else melde("{\"type\":\"ereignis\",\"was\":\"neustart\",\"grund\":\"selbstabschaltung\"}");
  }
  if (wach && !istAn && millis() - anVersuch > 5000 && druecke(DRUCK_KURZ)) anVersuch = millis();
  warAn = istAn;
  uint8_t b[NB]; int u = 0, n = empfange(b, u);
  uint32_t jetzt = millis();
  if (!waageAn() && jetzt > 4000 && jetzt - ausMeldung > 1000) { ausMeldung = jetzt; fehlwert("aus"); }
  if (n < 10) return;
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
  if (lesbar && !ziffern && striche > 1) { fehlwert("ueberlast"); return; }
  if (!lesbar || !ziffern || punkte > 1 || striche > 1 || (striche && g[0] != '-')) { verworfen++; fehlwert("lesefehler"); return; }
  float w = atof(g); if (fabsf(w - bezug) >= 0.3f) { bezug = w; aktiv = jetzt; }
  char t[96]; snprintf(t, sizeof t, "{\"grams\":%.1f,\"ms\":%lu,\"nr\":%lu,\"ok\":true}", w, jetzt, ++nr);
  melde(t); bleGewicht(lroundf(w * 100), jetzt, nr, true, 0);
}
