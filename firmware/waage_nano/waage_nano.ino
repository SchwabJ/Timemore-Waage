// Kaffeewaage: liest das Gewicht aus der Anzeige und sendet es per WLAN (WebSocket /snapshot, Fassung 1)
// und per Bluetooth (eigener Dienst mit den Paketen aus n_waage_paket.h, dazu ein offenes Protokoll für andere Programme).
#include <WiFi.h>
#include <ESPmDNS.h>
#include <DNSServer.h>
#include "esp_http_server.h"
#include "esp_timer.h"
#include "esp_cpu.h"
#include "esp_wifi.h"
#include "esp_now.h"
// LEISTUNG_MESSEN 1: Messfassung, jeder Befehl „an“ schaltet die Sendeleistung weiter: 8,5, 15, 19,5 dBm, wieder von vorn
#ifndef LEISTUNG_MESSEN
#define LEISTUNG_MESSEN 0
#endif
#if LEISTUNG_MESSEN
#define MESS_ZUSATZ "m"
#else
#define MESS_ZUSATZ ""
#endif
#include "driver/spi_slave.h"
volatile uint32_t wlanAbrisse = 0; volatile int wlanGrund = 0;   // Diagnose in /stand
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

#define FASSUNG "1.18n3" MESS_ZUSATZ
struct Befehl { char cmd[8]; int fd; nwp_befehl_t p; uint32_t um; };   // fd -1 = über USB, -2 = Bluetooth (offenes Protokoll), -3 = Paket über Bluetooth
struct Sendung { int fd; char text[260]; };   // fd -1 = an alle

QueueHandle_t befehle;
const int NB = 17;
static inline uint32_t IRAM_ATTR lies() { return REG_READ(GPIO_IN_REG); }
// Der Anzeigebus ist SPI-artig (Freigabe = CS, Ruhetakt 0, gültig bei steigender Flanke, LSB zuerst): Die SPI-Hardware liest mit,
// ohne den Prozessor zu blockieren und ohne dass das WLAN Bilder verdrängt. Je Bild drei Übertragungen: [40] [C0 + 16] [8F]
const int LESER = 6;
spi_slave_transaction_t lesung[LESER]; WORD_ALIGNED_ATTR uint8_t lesePuffer[LESER][20];
volatile uint32_t leseZeit[LESER], leseBilder = 0, leseKaputt = 0; esp_err_t leseStart = ESP_FAIL;
void IRAM_ATTR leseFertig(spi_slave_transaction_t *t) { leseZeit[(int)(intptr_t)t->user] = (uint32_t)(esp_timer_get_time() / 1000); }
void leserAn() {
  spi_bus_config_t b = {}; b.mosi_io_num = DAT; b.miso_io_num = -1; b.sclk_io_num = CLK; b.quadwp_io_num = -1; b.quadhd_io_num = -1; b.max_transfer_sz = 20;
  spi_slave_interface_config_t c = {}; c.spics_io_num = STB; c.flags = SPI_SLAVE_RXBIT_LSBFIRST; c.queue_size = LESER; c.mode = 0; c.post_trans_cb = leseFertig;
  leseStart = spi_slave_initialize(SPI2_HOST, &b, &c, SPI_DMA_DISABLED);
  if (leseStart != ESP_OK) { Serial.printf("Leser FEHLER %s\n", esp_err_to_name(leseStart)); return; }
  for (int i = 0; i < LESER; i++) { lesung[i] = {}; lesung[i].length = 160; lesung[i].rx_buffer = lesePuffer[i]; lesung[i].user = (void *)(intptr_t)i; spi_slave_queue_trans(SPI2_HOST, &lesung[i], 0); }
}
// Bild mit Adressbefehl 0xC0 nach b[], zeit = Ende der Übertragung. Kurz warten, damit Befehle und WLAN drankommen.
int empfange(uint8_t *b, uint32_t &zeit) {
  if (leseStart != ESP_OK) return -2;
  spi_slave_transaction_t *t;
  if (spi_slave_get_trans_result(SPI2_HOST, &t, pdMS_TO_TICKS(10)) != ESP_OK) return -1;
  int n = t->trans_len / 8; const uint8_t *p = (const uint8_t *)t->rx_buffer; bool bild = n == NB && t->trans_len % 8 == 0 && p[0] == 0xC0;
  if (bild) { memcpy(b, p, NB); zeit = leseZeit[(int)(intptr_t)t->user]; leseBilder = leseBilder + 1; } else if (n != 1) leseKaputt = leseKaputt + 1;
  t->trans_len = 0; spi_slave_queue_trans(SPI2_HOST, t, 0);
  return bild ? NB : 0;
}
char ziffer(uint8_t s) {
  const uint8_t g[] = {0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F};
  s &= 0x7F;
  if (!s) return ' '; if (s == 0x40) return '-'; if (s == 0x27) return '7';
  for (int i = 0; i < 10; i++) if (g[i] == s) return '0' + i;
  return '?';
}

// ---------- Taste ----------
esp_timer_handle_t losTimer;
volatile bool gedrueckt = false; volatile uint32_t losgelassen = 0;
void loslassen(void *) { if (TASTE >= 0) digitalWrite(TASTE, HIGH); gedrueckt = false; losgelassen = millis(); }
bool druecke(int ms) {
  if (TASTE < 0) return false;                     // Taste noch nicht angeschlossen
  if (gedrueckt || (losgelassen && millis() - losgelassen < 700)) return false;
  gedrueckt = true; digitalWrite(TASTE, LOW);
  esp_timer_start_once(losTimer, ms * 1000ULL);
  return true;
}

// ---------- Direktfunk zur Maschine (ESP-NOW, docs/schnittstelle.md), Zustand ----------
uint8_t funkMac[6]; bool funkPaar = false; uint8_t funkKanal = 1;                // gebundene Maschine, ihr letzter Kanal
volatile bool funkDa = false, funkLoesen = false; volatile uint32_t funkStumm = 0, funkGesendet = 0, funkOhne = 0;
extern uint32_t funkNochmalZahl; uint32_t funkGesendetMin = 0, funkOhneMin = 0, funkWegSeit = 0;                    // Zähler der letzten vollen Minute
esp_err_t funkStart = ESP_FAIL;
volatile bool koppelWunsch = false; uint32_t koppelBis = 0;                        // Koppeln: so lange ohne WLAN alle Kanäle absuchen, die Maschine hängt oft an einem anderen
uint32_t bewegtUm = 0;                                                            // letzte Gewichtsänderung

// ---------- Webserver ----------
httpd_handle_t srv = nullptr;
volatile bool einrichtung = false, neueDaten = false;
char neuSsid[33], neuPass[65];
String name = WERKSNAME, netzname;               // Name für Bluetooth und Oberfläche; netzname = Adresse im Heimnetz ohne .local
uint32_t neustartUm = 0, schliessUm = 0, probeSeit = 0;
volatile bool vergessen = false, updateLaeuft = false;
const uint32_t UPDATE_FENSTER = 600000;        // Update nur in den ersten 10 min nach dem Einstecken: Wer es will, muss an der Waage sein
String alsJson(const String &s) { String e; for (char c : s) { if (c == '"' || c == '\\') e += '\\'; if ((uint8_t)c >= 32) e += c; } return e; }
void nameLaden() {
  Preferences p; p.begin("waage"); name = p.getString("name", WERKSNAME); p.end();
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
    ",\"fassung\":\"" FASSUNG "\",\"modell\":\"" MODELL "\",\"update\":" + (millis() < UPDATE_FENSTER ? "true" : "false") + ",\"sucht\":" + (suchen || sucht ? "true" : "false") + ",\"maschine\":{\"gebunden\":" + (funkPaar ? "true" : "false") + ",\"da\":" + (funkDa ? "true" : "false") + ",\"kanal\":" + funkKanal + ",\"start\":" + (int)funkStart +
    ",\"gesendet_min\":" + funkGesendetMin + ",\"unbestaetigt_min\":" + funkOhneMin + ",\"wiederholt\":" + funkNochmalZahl + "}" +
    ",\"diagnose\":{\"lauf_s\":" + millis() / 1000 + ",\"neustartgrund\":" + (int)esp_reset_reason() + ",\"abrisse\":" + wlanAbrisse + ",\"grund\":" + wlanGrund +
    ",\"ap\":\"" + (da ? WiFi.BSSIDstr() : String("")) + "\",\"kanal\":" + WiFi.channel() + ",\"leser\":" + (int)leseStart + ",\"bilder\":" + leseBilder + ",\"kaputt\":" + leseKaputt + "}" +
    ",\"netze\":" + netzListe() + "}";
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
esp_err_t koppelnPost(httpd_req_t *r) { NUR_EIGENE; koppelWunsch = true; return httpd_resp_sendstr(r, "ok"); }
esp_err_t loesenPost(httpd_req_t *r) { NUR_EIGENE; funkLoesen = true; return httpd_resp_sendstr(r, "ok"); }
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
  const struct { const char *u; esp_err_t (*f)(httpd_req_t *); } po[] = {{"/name", namePost}, {"/vergessen", vergessenPost}, {"/suchen", suchenPost}, {"/loesen", loesenPost}, {"/koppeln", koppelnPost}, {"/update", updatePost}};
  for (auto &x : po) { httpd_uri_t q = {}; q.uri = x.u; q.method = HTTP_POST; q.handler = x.f; httpd_register_uri_handler(srv, &q); }
  httpd_register_err_handler(srv, HTTPD_404_NOT_FOUND, umleiten);
}

// ---------- WLAN ----------
volatile int bleZahl = 0; volatile bool bleWerben = false; volatile uint16_t bleNeu = 0xFFFF; volatile uint32_t bleNeuUm = 0;
uint32_t gesehen = 0; bool waageAn() { return gesehen && millis() - gesehen < 2000; }   // letztes Anzeigebild
bool bekannt = false;                              // WLAN-Daten gespeichert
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
  WiFi.mode(WIFI_AP_STA); if (!funkDa) merkeNetze(WiFi.scanNetworks());           // Suche würde den Direktfunk unterbrechen
  bool auf = WiFi.softAP(apName().c_str(), "kaffeewaage", funkDa ? funkKanal : 6); delay(100); WiFi.setTxPower(FUNK_LEISTUNG);
  dns.start(53, "*", WiFi.softAPIP()); einrichtung = true;
  Serial.printf("Einrichtung %s: WLAN %s, Kanal %d, Leistung %d, %d Netze gesehen\n", auf ? "offen" : "FEHLER", WiFi.softAPSSID().c_str(), WiFi.channel(), WiFi.getTxPower(), gesehenNetze);
}
// kanal 0: alle Kanäle, stärkster Zugangspunkt. Sonst nur dieser, damit der Direktfunk dort weiterläuft. Gespeichert wird das nicht.
void wlanVersuch(uint8_t kanal) {
  wifi_config_t c; if (esp_wifi_get_config(WIFI_IF_STA, &c) != ESP_OK || !c.sta.ssid[0]) return;
  c.sta.channel = kanal; c.sta.scan_method = kanal ? WIFI_FAST_SCAN : WIFI_ALL_CHANNEL_SCAN; c.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
  esp_wifi_set_storage(WIFI_STORAGE_RAM); esp_wifi_disconnect(); esp_wifi_set_config(WIFI_IF_STA, &c); esp_wifi_connect(); esp_wifi_set_storage(WIFI_STORAGE_FLASH);
}
void wlanPflege() {
  if (suchen && !sucht) { suchen = false; sucht = WiFi.scanNetworks(true) == WIFI_SCAN_RUNNING; }   // läuft nebenher, das Gewicht geht weiter
  if (sucht) { int n = WiFi.scanComplete(); if (n != WIFI_SCAN_RUNNING) { sucht = false; merkeNetze(n); } }
  if (vergessen) { vergessen = false; delay(300); WiFi.disconnect(true, true); delay(200); ESP.restart(); }
  if (neueDaten && !sucht) {
    neueDaten = false; delay(300); Serial.println("WLAN-Daten erhalten, verbinde");
    WiFi.persistent(true); WiFi.begin(neuSsid, neuPass); bekannt = true; memset(neuPass, 0, sizeof neuPass); versuch = wegSeit = probeSeit = millis();
  }
  if (koppelWunsch) { koppelWunsch = false; if (!funkPaar) { delay(300); koppelBis = millis() + 60000; WiFi.disconnect(); } }   // Zugangsdaten bleiben gespeichert
  if (koppelBis && (funkPaar || (int32_t)(millis() - koppelBis) > 0)) { koppelBis = 0; wegSeit = millis(); if (!funkPaar) { versuch = millis(); wlanVersuch(0); } }
  bool da = WiFi.status() == WL_CONNECTED;
  if (da && !war) {
    war = true; probeSeit = 0; if (einrichtung) schliessUm = millis() + 20000;   // so lange zeigt die Seite noch die neue Adresse
    MDNS.end();   // Stromsparen bleibt an: neben Bluetooth ist es Pflicht
    if (MDNS.begin(netzname.c_str())) { MDNS.addService("_rocketwaage", "_tcp", 80); MDNS.addServiceTxt("_rocketwaage", "_tcp", "v", "1"); }
    Serial.printf("WLAN verbunden, %s, %d dBm\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
  }
  if (da && funkDa && millis() > UPDATE_FENSTER && WiFi.RSSI() < -78) WiFi.disconnect();   // schwaches WLAN kostet nur Funkzeit
  if (da && einrichtung) {
    dns.processNextRequest();
    if ((int32_t)(millis() - schliessUm) > 0) { einrichtung = false; dns.stop(); WiFi.softAPdisconnect(true); WiFi.mode(WIFI_STA); }
  }
  if (!da) {
    if (war) { war = false; wegSeit = millis(); versuch = wegSeit - 7500; Serial.println("WLAN weg"); }
    if (koppelBis) return;
    if (einrichtung) dns.processNextRequest();
    else if (funkDa ? !waageAn() && millis() - wegSeit > 20000 && millis() < UPDATE_FENSTER : millis() - wegSeit > 180000 && !bleZahl) einrichtungAn();
    if (funkDa && !probeSeit) {                              // Direktfunk hat Vorrang: An der Waage im Betrieb kosteten WLAN-Versuche je rund 17 Gewichte (gemessen). Fürs Update bleiben Hotspot und WLAN auf demselben Kanal erreichbar, nur anfangs und bei ausgeschalteter Waage
      if (millis() > UPDATE_FENSTER || waageAn()) { if (einrichtung && !WiFi.softAPgetStationNum()) { einrichtung = false; dns.stop(); WiFi.softAPdisconnect(true); WiFi.mode(WIFI_STA); } }
      else if (millis() - versuch > 60000 && !waageAn() && !WiFi.softAPgetStationNum()) { versuch = millis(); wlanVersuch(funkKanal); }
      return;
    }
    if (funkPaar && !probeSeit && millis() - funkWegSeit < 20000) return;   // erst die Maschine suchen
    if (bleZahl && !probeSeit) {                             // Jemand liest über Bluetooth: Funk ganz für das Gewicht
      if (einrichtung && !WiFi.softAPgetStationNum()) { einrichtung = false; dns.stop(); WiFi.softAPdisconnect(true); WiFi.mode(WIFI_STA); }
      return;
    }
    if (!bekannt && !neuSsid[0]) return;
    if (millis() - versuch > (einrichtung ? 30000 : millis() - wegSeit < 60000 ? 8000 : 30000) && !(einrichtung && WiFi.softAPgetStationNum())) { versuch = millis(); wlanVersuch(0); }
  }
}

// ---------- Ablauf ----------
uint32_t nr = 0, verworfen = 0, startNr = 0;   // startNr: zufällig je Einschalten
// Die Waage geht 3 min nach der letzten Gewichtsänderung aus, Tippen verlängert das nicht. "an" heißt: soll an bleiben, dann wieder einschalten.
bool wach = false; uint32_t aktiv = 0, anVersuch = 0; float bezug = 1e9;
void melde(const char *t, int fd = -1) { Serial.println(t); sende(fd, t); }
void bleGewicht(int32_t cg, uint32_t ms, uint32_t n, bool ok, uint8_t grund);
void funkLaden(); void funkAn(); void funkPflege(); void funkSenden(const uint8_t *p, size_t n); void funkGewicht(const uint8_t *p);
void fehlwert(const char *grund) {
  char t[96]; snprintf(t, sizeof t, "{\"grams\":null,\"ms\":%lu,\"nr\":%lu,\"ok\":false,\"grund\":\"%s\"}", millis(), ++nr, grund); melde(t);
  bleGewicht(0, millis(), nr, false, !strcmp(grund, "aus") ? NWP_G_AUS : !strcmp(grund, "ueberlast") ? NWP_G_UEBERLAST : NWP_G_LESEFEHLER);
}
void antwortPaket(const nwp_befehl_t &b, const char *f);
void leistungWeiter() {
#if LEISTUNG_MESSEN
  static int stufe = -1; const int8_t L[] = {34, 60, 78}; stufe = (stufe + 1) % 3; esp_wifi_set_max_tx_power(L[stufe]); Serial.printf("Leistung %d\n", L[stufe]);
#endif
}
// Ein und Aus ist derselbe lange Druck. Gehalten wird, bis die Anzeige anspringt oder ausgeht, höchstens DRUCK_AN oder DRUCK_AUS (Zeitgeber, unabhängig von loop).
int soll = -1;                                               // Wunsch: 1 an, 0 aus, -1 keiner
bool schaltet = false, schaltAn = false; uint32_t schaltUm = 0, wechselUm = 0, gehalten = 0; bool ersteDa = true;
void schaltPflege() {
  const uint32_t t = millis(), her = gesehen ? t - gesehen : 99999;   // Alter des letzten Bildes: unter 500 ms an, über 2000 aus, dazwischen abwarten
  static uint32_t takt = 0, abWann = 0;                      // Stand loop() still, ist das Bild nur scheinbar alt: erst neu lesen
  if (t - takt > 300) abWann = t + 600; takt = t;
  if (!schaltet) {
    if ((int32_t)(t - abWann) < 0) return;
    if (soll < 0 || (her >= 500 && her <= 2000)) return;
    if (soll == (her < 500)) { soll = -1; return; }          // passt schon: nicht drücken, das würde umschalten
    if (!druecke(soll ? DRUCK_AN : DRUCK_AUS)) return;                      // gleich noch einmal
    schaltet = true; schaltAn = soll; soll = -1; schaltUm = anVersuch = t; wechselUm = gehalten = 0; ersteDa = false;
    return;
  }
  if (!wechselUm && (schaltAn ? gesehen && (int32_t)(gesehen - schaltUm) > 0 : her >= 500)) wechselUm = schaltAn ? gesehen : t;
  if (wechselUm && gedrueckt && (!schaltAn || t - wechselUm > 100)) { esp_timer_stop(losTimer); loslassen(nullptr); }
  if (gedrueckt) return;
  if (!gehalten) gehalten = losgelassen - schaltUm;
  char a[110];
  if (wechselUm && schaltAn) { schaltet = false; return; }   // gemeldet wird mit dem ersten Gewicht
  if (wechselUm && t - losgelassen > 700) {
    schaltet = false; const bool aus = her >= 500; if (aus) gesehen = 0;
    snprintf(a, sizeof a, "{\"type\":\"ereignis\",\"was\":\"%s\",\"grund\":\"befehl\",\"druck_ms\":%lu}", aus ? "aus" : "aus_fehlt", gehalten); melde(a);
  } else if (!wechselUm && t - losgelassen > 3000) {
    schaltet = false; snprintf(a, sizeof a, "{\"type\":\"ereignis\",\"was\":\"%s\",\"druck_ms\":%lu}", schaltAn ? "an_fehlt" : "aus_fehlt", gehalten); melde(a);
  }
}
void fuehreAus(const Befehl &k) {
  char t[260]; const char *f = nullptr; const bool lief = waageAn();
  if (!strcmp(k.cmd, "info")) {
    snprintf(t, sizeof t, "{\"type\":\"info\",\"cmd\":\"info\",\"v\":1,\"fassung\":\"" FASSUNG "\",\"modell\":\"" MODELL "\",\"start\":%lu,\"rssi\":%d,\"ms\":%lu,\"an\":%s,\"verworfen\":%lu,\"ble\":%d,\"speicher\":%u,\"tiefster\":%u}",
             startNr, WiFi.RSSI(), millis(), waageAn() ? "true" : "false", verworfen, bleZahl, ESP.getFreeHeap(), ESP.getMinFreeHeap());
    if (k.fd == -1) Serial.println(t); else if (k.fd >= 0) sende(k.fd, t);
    return;
  }
  if (!strcmp(k.cmd, "tare")) { if (!waageAn()) f = "aus"; else if ((k.um && millis() - k.um > 700) || !druecke(DRUCK_KURZ)) f = "beschaeftigt"; }
  else if (!strcmp(k.cmd, "an")) { wach = true; soll = 1; leistungWeiter(); }  // schaltPflege drückt nur, wenn der Zustand nicht passt. Der letzte Befehl zählt
  else if (!strcmp(k.cmd, "aus")) { wach = false; soll = 0; }
  else if ((k.fd == -1 || (k.fd >= 0 && millis() < UPDATE_FENSTER)) && k.cmd[0] == 'd' && atoi(k.cmd + 1) >= 20 && atoi(k.cmd + 1) <= 6000) { if (!druecke(atoi(k.cmd + 1))) f = "beschaeftigt"; }   // Versuch: über USB, im Netz nur im Update-Fenster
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

// ---------- Direktfunk ----------
struct Fund { uint8_t mac[6]; nwp_fund_t f; };
QueueHandle_t funde; uint32_t sucheNr = 0, letzterFund = 0; const uint8_t ALLE[6] = {255, 255, 255, 255, 255, 255};
void befehlPaket(const uint8_t *d, int n) {
  Befehl k = {}; k.fd = -3; if (!nwp_befehl_lesen(d, n, &k.p)) return;
  strcpy(k.cmd, k.p.cmd == NWP_TARE ? "tare" : k.p.cmd == NWP_AN ? "an" : k.p.cmd == NWP_AUS ? "aus" : "?");
  k.um = millis(); xQueueSend(befehle, &k, 0);           // ein altes Tara wird abgelehnt, nie nachgeholt
}
void funkEmpfang(const esp_now_recv_info_t *i, const uint8_t *d, int n) {
  Fund f; if (nwp_fund_lesen(d, n, &f.f)) { memcpy(f.mac, i->src_addr, 6); xQueueSend(funde, &f, 0); return; }
  if (funkPaar && !memcmp(i->src_addr, funkMac, 6)) befehlPaket(d, n);
}
uint8_t funkLetztes[NWP_L_GEWICHT]; uint32_t funkLetztesUm = 0;               // Unbestätigtes Gewicht gleich noch einmal senden, bis das nächste kommt (rund 107 ms)
volatile bool funkNochmal = false, funkWiederholt = false; uint32_t funkNochmalZahl = 0;
void funkGesandt(const wifi_tx_info_t *i, esp_now_send_status_t s) {
  if (i->des_addr[0] & 1) return;                            // an alle: ohne Bestätigung
  funkGesendet = funkGesendet + 1;
  if (s == ESP_NOW_SEND_SUCCESS) { funkStumm = 0; funkNochmal = false; }
  else { funkOhne = funkOhne + 1; if (!funkWiederholt) funkStumm = funkStumm + 1; funkNochmal = true; }
}
void funkSenden(const uint8_t *p, size_t n) {
  if (funkDa && esp_now_send(funkMac, p, n) != ESP_OK) { funkGesendet = funkGesendet + 1; funkStumm = funkStumm + 1; funkOhne = funkOhne + 1; }
}
void funkGewicht(const uint8_t *p) {
  if (!funkDa) return;
  memcpy(funkLetztes, p, sizeof funkLetztes); funkLetztesUm = millis(); funkNochmal = funkWiederholt = false; funkSenden(p, sizeof funkLetztes);
}
void funkGegenstelle(const uint8_t *mac) { esp_now_peer_info_t p = {}; memcpy(p.peer_addr, mac, 6); p.ifidx = WIFI_IF_STA; if (!esp_now_is_peer_exist(mac)) esp_now_add_peer(&p); }
void funkLaden() {
  Preferences p; p.begin("funk", true); funkPaar = p.getBytes("mac", funkMac, 6) == 6; funkKanal = p.getUChar("kanal", 1); p.end();
  if (funkKanal < 1 || funkKanal > 13) funkKanal = 1;
}
void funkAn() {
  funde = xQueueCreate(6, sizeof(Fund));
  funkStart = esp_now_init(); if (funkStart != ESP_OK) { Serial.printf("Direktfunk FEHLER %s\n", esp_err_to_name(funkStart)); return; }
  esp_now_register_recv_cb(funkEmpfang); esp_now_register_send_cb(funkGesandt); funkGegenstelle(ALLE); if (funkPaar) funkGegenstelle(funkMac);
  funkWegSeit = millis();
}
void funkSuche() {
  nwp_suche_t s = {}; s.waage = startNr; s.nr = ++sucheNr; strlcpy(s.name, name.c_str(), sizeof s.name);
  uint8_t p[NWP_L_SUCHE]; nwp_suche_bauen(p, &s); esp_now_send(ALLE, p, sizeof p);
}
void funkWeg() { if (!funkDa) return; funkDa = false; funkWegSeit = millis(); bleWerben = true; Serial.println("Direktfunk weg"); }
// Läuft in loop() und wartet nie
void funkPflege() {
  static int schritt = -1; static uint32_t schrittUm = 0, sucheUm = 0, minuteUm = 0, g0 = 0, o0 = 0;   // schritt -1: kein Durchlauf, 0: letzter Kanal, 1 bis 13
  if (funkStart != ESP_OK) return;
  const uint32_t t = millis(); const bool sta = WiFi.status() == WL_CONNECTED;
  if (funkNochmal && funkDa && !LEISTUNG_MESSEN) {           // die Messfassung wiederholt nicht, sonst wären Verluste verdeckt
    funkNochmal = false; if (t - funkLetztesUm < 90) { funkWiederholt = true; funkNochmalZahl++; funkSenden(funkLetztes, sizeof funkLetztes); }
  }
  if (t - minuteUm >= 60000) { minuteUm = t; uint32_t g = funkGesendet, o = funkOhne; funkGesendetMin = g - g0; funkOhneMin = o - o0; g0 = g; o0 = o; }
  if (funkLoesen) {
    funkLoesen = false; funkWeg(); if (funkPaar) esp_now_del_peer(funkMac); funkPaar = false;
    Preferences p; p.begin("funk"); p.clear(); p.end(); xQueueReset(funde);
  }
  Fund f;
  while (xQueueReceive(funde, &f, 0)) {
    if (f.f.waage != startNr || sucheNr - f.f.nr > 14 || (funkPaar && memcmp(f.mac, funkMac, 6))) continue;
    if (!f.f.gekoppelt) { if (funkPaar) funkWeg(); continue; }
    if (sta && f.f.kanal != WiFi.channel()) continue;        // Funk hängt am Kanal des Routers, dann gilt der WebSocket
    const bool neu = !funkPaar;
    if (neu) { memcpy(funkMac, f.mac, 6); funkGegenstelle(funkMac); funkPaar = true; }
    if (neu || f.f.kanal != funkKanal) { funkKanal = f.f.kanal; Preferences p; p.begin("funk"); p.putBytes("mac", funkMac, 6); p.putUChar("kanal", funkKanal); p.end(); }
    if (!sta) esp_wifi_set_channel(funkKanal, WIFI_SECOND_CHAN_NONE);
    schritt = -1; letzterFund = t;
    if (!funkDa) { funkStumm = 0; funkDa = true; if (!bleZahl) BLEDevice::stopAdvertising(); Serial.printf("Direktfunk da, Kanal %u\n", funkKanal); }
  }
  if (funkDa && (funkStumm >= 10 || t - letzterFund > 60000)) funkWeg();
  if (funkDa || sta) {
    schritt = -1;
    if (t - sucheUm > (funkPaar ? 10000 : 2000)) {
      uint8_t k; wifi_second_chan_t z; if (!sta && esp_wifi_get_channel(&k, &z) == ESP_OK && k != funkKanal) esp_wifi_set_channel(funkKanal, WIFI_SECOND_CHAN_NONE);
      sucheUm = t; funkSuche();
    }
    return;
  }
  if (sucht || probeSeit || (!koppelBis && t - versuch < 4000) || (einrichtung && WiFi.softAPgetStationNum())) { schritt = -1; return; }   // WLAN meldet sich gerade an oder jemand richtet ein
  if (schritt < 0) {
    const uint32_t pause = koppelBis ? 200 : bleZahl ? 30000 : !funkPaar ? (einrichtung ? 5000 : 1500) :   // die Maschine sucht nur wenige Sekunden lang
      t - funkWegSeit < 20000 ? 300 : 5000;
    if (t - sucheUm < pause) return;
    schritt = 0; schrittUm = t - 60;
  }
  if (t - schrittUm < 60) return;                            // so lange auf Antwort warten
  if (schritt > 13) { schritt = -1; sucheUm = t; if (einrichtung) esp_wifi_set_channel(6, WIFI_SECOND_CHAN_NONE); return; }
  if (esp_wifi_set_channel(schritt ? schritt : funkKanal, WIFI_SECOND_CHAN_NONE) != ESP_OK) { schritt = -1; sucheUm = t; return; }   // WLAN sucht gerade selbst
  funkSuche(); schritt++; schrittUm = t;
}

// ---------- Bluetooth ----------
// Dienst FFF0 / FFF4 / 36F5: eigene Umsetzung nach der Beschreibung https://decentespresso.com/decentscale_api (keine Verbindung zu Decent).
#define DIENST "8b1f0001-6a5c-4d0e-9c1b-7a6f5e4d3c2b"
#define WERT   "8b1f0002-6a5c-4d0e-9c1b-7a6f5e4d3c2b"
#define BEFEHL "8b1f0003-6a5c-4d0e-9c1b-7a6f5e4d3c2b"
BLECharacteristic *offen = nullptr, *paket = nullptr;
BLEServer *bleServer = nullptr;
nwp_antwort_t letzteAntwort = {}; bool letzteDa = false;
void antwortSenden() {
  uint8_t p[NWP_L_ANTWORT]; nwp_antwort_bauen(p, &letzteAntwort);
  if (bleZahl) { paket->setValue(p, sizeof p); paket->notify(); }
  funkSenden(p, sizeof p);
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
  void onConnect(BLEServer *, ble_gap_conn_desc *d) override { bleZahl = bleZahl + 1; bleWerben = true; bleNeuUm = millis(); bleNeu = d->conn_handle; }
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
    befehlPaket(c->getData(), c->getLength());
  }
};
void bleStart() {
  BLEDevice::init(name.c_str()); BLEDevice::setMTU(64);
  BLEDevice::setPower(ESP_PWR_LVL_P20);            // volle Leistung, Metallgehäuse
  BLEServer *b = bleServer = BLEDevice::createServer(); b->setCallbacks(new BleServer());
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
  if (bleWerben) { bleWerben = false; if (bleZahl < 3 && !funkDa) BLEDevice::startAdvertising(); }
  if (!bleZahl && !funkDa) return;
  nwp_gewicht_t g = {startNr, n, ms, cg, (uint8_t)ok, grund}; uint8_t p[NWP_L_GEWICHT]; nwp_gewicht_bauen(p, &g);
  funkGewicht(p); if (!bleZahl) return;
  paket->setValue(p, sizeof p); paket->notify();
  if (!ok) return;
  int z = cg / 10; uint8_t q[7] = {0x03, (uint8_t)(z == alt ? 0xCE : 0xCA), (uint8_t)(z >> 8), (uint8_t)z, 0, 0, 0}; alt = z;
  for (int i = 0; i < 6; i++) q[6] ^= q[i];
  offen->setValue(q, 7); offen->notify();
}
void setup() {
  if (TASTE >= 0) { digitalWrite(TASTE, HIGH); pinMode(TASTE, OUTPUT_OPEN_DRAIN); digitalWrite(TASTE, HIGH); }
  Serial.begin(115200); Serial.setTxTimeoutMs(5); Serial.setTimeout(20);
  esp_timer_create_args_t a = {}; a.callback = loslassen; a.name = "taste"; esp_timer_create(&a, &losTimer);
  befehle = xQueueCreate(8, sizeof(Befehl));
  nameLaden(); WiFi.setHostname(netzname.c_str()); WiFi.mode(WIFI_STA); WiFi.setTxPower(FUNK_LEISTUNG); WiFi.setAutoReconnect(false);   // Suche steuert wlanPflege: Dauersuche nähme Bluetooth die Funkzeit
  delay(100); wegSeit = versuch = millis();
  bekannt = WiFi.SSID().length() > 0;
  if (!bekannt) { wifi_config_t c; bekannt = esp_wifi_get_config(WIFI_IF_STA, &c) == ESP_OK && c.sta.ssid[0]; }
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN); WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);   // stärkster Zugangspunkt statt erstbester
  WiFi.enableIPv6();   // sonst warten Mac und iPhone bei jedem Aufruf von waage.local 5 s auf eine IPv6-Antwort
  WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t i) { wlanGrund = i.wifi_sta_disconnected.reason; wlanAbrisse = wlanAbrisse + 1; Serial.printf("WLAN getrennt, Grund %d (%s), bei %lu ms\n", i.wifi_sta_disconnected.reason, WiFi.disconnectReasonName((wifi_err_reason_t)i.wifi_sta_disconnected.reason), millis()); }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t) { Serial.printf("WLAN angemeldet bei %lu ms\n", millis()); }, ARDUINO_EVENT_WIFI_STA_CONNECTED);
  esp_wifi_set_country_code("DE", true);           // sonst darf auf Kanal 12 und 13 nicht gesucht werden
  funkLaden(); if (!bekannt) einrichtungAn(); else if (!funkPaar) WiFi.begin();
  while (!startNr) startNr = esp_random();   // Funk läuft schon, also echter Zufall
  serverStart(); bleStart(); leserAn(); funkAn();
  Serial.printf("Speicher frei %u, tiefster %u\n", ESP.getFreeHeap(), ESP.getMinFreeHeap());
}
void loop() {
  static uint32_t ausMeldung = 0;
  wlanPflege(); funkPflege();
  if (bleNeu != 0xFFFF && millis() - bleNeuUm > 1000) {      // kurzer Abstand 15 bis 30 ms (iPhone erlaubt nicht weniger), Abriss nach 4 s bemerkt
    uint16_t v = bleNeu; bleNeu = 0xFFFF; bleServer->updateConnParams(v, 12, 24, 0, 400);
  }
  Befehl k;
  if (Serial.available()) { String z = Serial.readStringUntil('\n'); z.trim(); k = {}; k.fd = -1; strlcpy(k.cmd, z.c_str(), sizeof k.cmd); fuehreAus(k); }
  while (xQueueReceive(befehle, &k, 0)) if (k.fd != -3 || paketAnnehmen(k.p)) fuehreAus(k);
  if (neustartUm && (int32_t)(millis() - neustartUm) > 0) ESP.restart();
  if (updateLaeuft) { delay(20); return; }
  static bool warAn = false; bool istAn = waageAn();
  if (istAn && !warAn) aktiv = millis();
  if (warAn && !istAn && wach && !schaltet && soll < 0) {
    uint32_t still = millis() - aktiv;
    if (still < SELBST_AUS) { wach = false; char t[80]; snprintf(t, sizeof t, "{\"type\":\"ereignis\",\"was\":\"aus\",\"grund\":\"taste\",\"still_s\":%lu}", still / 1000); melde(t); }   // von Hand ausgeschaltet: aus lassen
    else melde("{\"type\":\"ereignis\",\"was\":\"neustart\",\"grund\":\"selbstabschaltung\"}");
  }
  if (wach && !istAn && !schaltet && soll < 0 && millis() - anVersuch > 8000) soll = 1;
  schaltPflege();
  warAn = istAn;
  uint8_t b[NB]; uint32_t zeit = 0; int n = empfange(b, zeit);
  uint32_t jetzt = millis();
  if (!waageAn() && jetzt > 4000 && jetzt - ausMeldung > 1000) { ausMeldung = jetzt; fehlwert("aus"); }
  if (n != NB) return;
  jetzt = zeit;
  gesehen = jetzt;
  char g[12]; int m = 0, punkte = 0, ziffern = 0, striche = 0; bool lesbar = true;
  for (int i = 8; i > 4; i--) {                              // b[5] = Zehntel, b[8] = Hunderter
    char z = ziffer(b[i]);
    if (z == '?') lesbar = false; if (z >= '0' && z <= '9') ziffern++; if (z == '-') striche++;
    if (z != ' ') g[m++] = z; if (b[i] & 0x80) { g[m++] = '.'; punkte++; }
  }
  g[m] = 0;
  if (punkte == 4) return;                                   // Einschaltbild 8.8.8.8.
  if (lesbar && !ziffern && striche > 1) { fehlwert("ueberlast"); return; }
  if (!lesbar || !ziffern || punkte > 1 || striche > 1 || (striche && g[0] != '-')) { verworfen++; fehlwert("lesefehler"); return; }
  float w = atof(g); if (fabsf(w - bezug) >= 0.3f) { bezug = w; aktiv = bewegtUm = jetzt; }
  char t[96]; snprintf(t, sizeof t, "{\"grams\":%.1f,\"ms\":%lu,\"nr\":%lu,\"ok\":true}", w, jetzt, ++nr);
  melde(t); bleGewicht(lroundf(w * 100), jetzt, nr, true, 0);
  if (!ersteDa && schaltAn && wechselUm && gehalten) {       // Einschalten gemessen: gehalten, erstes Bild, erstes Gewicht
    ersteDa = true; char a[130]; snprintf(a, sizeof a, "{\"type\":\"ereignis\",\"was\":\"an\",\"druck_ms\":%lu,\"bild_ms\":%lu,\"gewicht_ms\":%lu}", gehalten, wechselUm - schaltUm, jetzt - schaltUm); melde(a);
  }
}
