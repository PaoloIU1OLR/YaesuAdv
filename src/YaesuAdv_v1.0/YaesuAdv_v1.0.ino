/*
  YaesuAdv v1.0  -  IU1OLR
  Radio Yaesu comandate dal M5Stack Cardputer ADV via USB-C (OTG), gestite
  dalla pagina web (smartphone / tablet / PC): frequenza, modi, bande,
  livelli, filtri, DSP, misure, memorie rapide e tutto il menu della radio (EX).

  Radio: FT-891, FT-991 / FT-991A, FTDX10, FTDX101D / FTDX101MP, FT-710.
  Il modello si riconosce da solo (risposta a "ID;"), la velocita' CAT anche:
  sulla radio non va impostato nulla. FT-891 provata, le altre in beta.
  Le radio con scheda audio USB hanno un hub interno: il firmware apre solo
  il chip CAT Silicon Labs e ignora gli altri dispositivi.

  Lo schermo del Cardputer mostra: radio, frequenza, rete, password, indirizzo.
  Italiano / English: impostazione "Lingua" sul Cardputer o pulsante IT/EN nella pagina.
  Memorie rapide: 6 pulsanti nella pagina (nome, frequenza, modo, potenza
  opzionale), salvati sul Cardputer e quindi uguali da ogni telefono/PC.
  Auto Information (AI1): la radio comunica da sola i cambi fatti dal pannello.

  File del progetto:
    YaesuAdv_v1.0.ino  avvio, WiFi, server web
    cat.h              USB host (con hub) + CAT Yaesu, modelli, velocita' automatica
    ui.h               schermata di avvio, schermata di stato, impostazioni
    web.h              pagina web
    menus.h            tabelle del menu per modello (GENERATO da tools/gen_menus.py)

  Tasti sul Cardputer:
    S oppure OK  pagina impostazioni (nome e password della rete YaesuAdv,
                 velocita' CAT automatica o fissa, porta USB, lingua)

  Arduino IDE: scheda M5Cardputer (core M5Stack 3.3.x), partizione Huge APP 3 MB,
  USB CDC On Boot "Disabled", USB Mode "USB-OTG (TinyUSB)".
  Librerie: M5Cardputer (M5Unified / M5GFX).

  WiFi: al primo avvio crea la rete "YaesuAdv" (password yaesuadv73), modificabili
  dalle impostazioni; collegati e apri http://192.168.4.1 . Dalla pagina web
  ("WiFi") puoi inserire la rete di casa: se non risponde entro 15 s
  torna da solo alla rete del Cardputer.

  Sicurezza: il firmware non manda mai la radio in trasmissione (TX1/TX2
  bloccati), tiene DTR basso, rifiuta la modifica della voce CAT RATE e le
  voci di reset / manutenzione.

  Progetto nato come 891Adv. Non affiliato a Yaesu Musen Co., Ltd.
*/

#define FW_VERSION "v1.0"

#include <M5Cardputer.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>

#include "cat.h"
#include "web.h"
#include "menus.h"

#define MDNS_NAME "yaesuadv"

static WebServer   server(80);
static Preferences prefs;
bool   apMode = false;
String netSsid, netPass, netUrl;
static String netInfo;

#include "ui.h"

// ============================================================================
//  impostazioni
// ============================================================================
// velocita' CAT trovata: la si ricorda per partire subito giusti la prossima volta
static void saveBaud(int idx) {
  prefs.begin("yaesuadv", false);
  if (prefs.getUChar("lastbaud", 255) != idx) prefs.putUChar("lastbaud", idx);
  prefs.end();
}

static void loadCfg() {
  prefs.begin("yaesuadv", true);
  loadUiPrefs(prefs);
  prefs.end();
}

// chiamata dalla pagina impostazioni (Salva)
static void settingsSave() {
  bool netChanged  = (sSsid != apSsid || sPass != apPass);
  bool linkChanged = (sBaud != catBaudSel || sIntf != catIntf);
  langEn = sLang;
  prefs.begin("yaesuadv", false);
  prefs.putUChar("baudsel", sBaud);
  prefs.putUChar("intf", sIntf);
  prefs.putUChar("lang", sLang ? 1 : 0);
  if (netChanged) { prefs.putString("apssid", sSsid); prefs.putString("appass", sPass); }
  prefs.end();
  if (netChanged) {
    msgScreen(TR("Salvato - riavvio...", "Saved - restarting..."));
    delay(800);
    ESP.restart();
  }
  if (linkChanged) { catBaudSel = sBaud; catIntf = sIntf; catApplyLink(); }
  uiMode = UI_STATUS; scrKey = "";
}

// ============================================================================
//  WiFi
// ============================================================================
static void wifiStart() {
  prefs.begin("yaesuadv", true);
  String ssid = prefs.getString("ssid", ""), pass = prefs.getString("pass", "");
  prefs.end();
  if (ssid.length()) {
    splashStatus(TR("Collegamento a ", "Connecting to ") + ssid + "...");
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(ssid.c_str(), pass.c_str());
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(200);
    if (WiFi.status() == WL_CONNECTED) {
      apMode  = false;
      netSsid = ssid; netPass = pass;
      netUrl  = "http://" + WiFi.localIP().toString();
      netInfo = WiFi.localIP().toString() + "  (" MDNS_NAME ".local)";
      return;
    }
    WiFi.disconnect(true);
    splashStatus(TR("Rete di casa non trovata", "Home network not found"), C_BAD);
    delay(600);
  }
  apMode = true;
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(apSsid.c_str(), apPass.length() ? apPass.c_str() : nullptr);
  netSsid = apSsid; netPass = apPass;
  netUrl  = "http://" + WiFi.softAPIP().toString();
  netInfo = "WiFi " + apSsid + "  " + WiFi.softAPIP().toString();
}

// ============================================================================
//  server web
// ============================================================================
static String jsEsc(const String &s) {
  String o; o.reserve(s.length() + 8);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if (c == '\n') o += "\\n";
    else if ((uint8_t)c < 0x20) o += ' ';
    else o += c;
  }
  return o;
}

// comando CAT valido e "sicuro" da pagina web
static bool cmdAllowed(String &c, String &why) {
  c.trim(); c.toUpperCase();
  if (!c.length()) { why = TR("vuoto", "empty"); return false; }
  if (!c.endsWith(";")) c += ";";
  if (c.length() < 3 || c.length() > 40) { why = TR("lunghezza", "length"); return false; }
  for (size_t i = 0; i < c.length(); i++) {
    char ch = c[i];
    if (!(isalnum((unsigned char)ch) || ch == '+' || ch == '-' || ch == ';' || ch == ' ')) { why = TR("carattere non valido", "invalid character"); return false; }
  }
  if (c.indexOf(';') != (int)c.length() - 1) { why = TR("un comando alla volta", "one command at a time"); return false; }
  if (c.startsWith("TX") && c != "TX;" && c != "TX0;") { why = TR("trasmissione bloccata", "transmit blocked"); return false; }
  if (c.startsWith("EX")) {
    if (!model) { why = TR("modello non riconosciuto", "model not recognized"); return false; }
    String code = c.substring(2, 2 + model->exLen);
    bool isSet = (int)c.length() > 2 + model->exLen + 1;
    if (isSet && code == model->rateItem) { why = TR("la velocita' CAT si cambia dalla radio", "change the CAT rate on the radio"); return false; }
    if (model->blockPfx[0] && code.startsWith(model->blockPfx)) { why = TR("voce di reset / manutenzione bloccata", "reset / maintenance item blocked"); return false; }
  }
  return true;
}

static void hState() {
  String j; j.reserve(700);
  j = "{";
  j += "\"usb\":" + String(uDev ? "true" : "false");
  j += ",\"ok\":" + String(catOk() ? "true" : "false");
  j += ",\"msg\":\"" + jsEsc(usbMsg) + "\"";
  j += ",\"baud\":" + String(CAT_BAUDS[catBaudIdx]);
  j += ",\"id\":\"" + jsEsc(rs.id) + "\"";
  j += ",\"model\":\"" + String(model ? model->key : "") + "\"";
  j += ",\"mname\":\"" + String(model ? model->name : "") + "\"";
  j += ",\"autob\":" + String(catBaudSel == 0 ? "true" : "false");
  j += ",\"fa\":" + String(rs.fa) + ",\"fb\":" + String(rs.fb);
  j += ",\"md\":\"" + String(rs.mode) + "\"";
  j += ",\"pc\":" + String(rs.pc) + ",\"ag\":" + String(rs.ag) + ",\"rg\":" + String(rs.rg) + ",\"sq\":" + String(rs.sq);
  j += ",\"nb\":" + String(rs.nb) + ",\"nl\":" + String(rs.nl) + ",\"nr\":" + String(rs.nr) + ",\"rl\":" + String(rs.rl);
  j += ",\"bc\":" + String(rs.bc) + ",\"bpOn\":" + String(rs.bpOn) + ",\"bpF\":" + String(rs.bpF);
  j += ",\"coOn\":" + String(rs.coOn) + ",\"coF\":" + String(rs.coF) + ",\"apfOn\":" + String(rs.apfOn) + ",\"apfF\":" + String(rs.apfF);
  j += ",\"gt\":" + String(rs.gt) + ",\"sh\":" + String(rs.sh) + ",\"na\":" + String(rs.na);
  j += ",\"is\":" + String(rs.isOk ? rs.is : -9999);
  j += ",\"ks\":" + String(rs.ks) + ",\"kp\":" + String(rs.kp) + ",\"vx\":" + String(rs.vx) + ",\"mg\":" + String(rs.mg);
  j += ",\"ra\":" + String(rs.ra) + ",\"pa\":" + String(rs.pa) + ",\"lk\":" + String(rs.lk) + ",\"ac\":" + String(rs.ac);
  j += ",\"sm\":" + String(rs.sm) + ",\"po\":" + String(rs.po) + ",\"swr\":" + String(rs.swr) + ",\"alc\":" + String(rs.alc);
  j += ",\"tx\":" + String(rs.tx);
  j += ",\"exg\":" + String(exGen);
  j += ",\"ai\":" + String(aiOn ? 1 : 0);
  j += ",\"net\":\"" + jsEsc(netInfo) + "\"";
  j += ",\"lang\":\"" + String(langEn ? "en" : "it") + "\"";
  j += ",\"fw\":\"" FW_VERSION "\"}";
  server.send(200, "application/json", j);
}

// /api/cmd?s=<set>&r=<read>   oppure  ?q=<comando console>
static void hCmd() {
  String why;
  if (server.hasArg("q")) {                        // console: invia e registra la risposta
    String c = server.arg("q");
    if (!cmdAllowed(c, why)) { conAdd("! " + c + TR(" rifiutato: ", " rejected: ") + why); server.send(200, "application/json", "{\"ok\":false}"); return; }
    // lettura (es. "FA;", "AG0;", "EX0101;"): si attende la risposta; impostazione: no
    String body = c.substring(0, c.length() - 1);
    bool isRead = body.length() <= 4 || (body.startsWith("EX") && body.length() == 6);
    String e = isRead ? body : String("");
    bool ok = cqPush(cqU, cqUh, cqUt, c, e, true);
    server.send(200, "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false}");
    return;
  }
  bool ok = true;
  if (server.hasArg("s")) {
    String c = server.arg("s");
    if (!cmdAllowed(c, why)) { server.send(200, "application/json", "{\"ok\":false,\"why\":\"" + jsEsc(why) + "\"}"); return; }
    ok &= catSet(c);
  }
  if (server.hasArg("r")) {
    String rlist = server.arg("r");                // piu' letture separate da virgola
    int from = 0;
    while (from < (int)rlist.length()) {
      int comma = rlist.indexOf(',', from);
      if (comma < 0) comma = rlist.length();
      String c = rlist.substring(from, comma);
      from = comma + 1;
      if (cmdAllowed(c, why)) ok &= catRead(c, true);
    }
  }
  server.send(200, "application/json", ok ? "{\"ok\":true}" : String("{\"ok\":false,\"why\":\"") + TR("coda piena", "queue full") + "\"}");
}

// /api/ex?r=0101,0102   lettura voci di menu
static void hEx() {
  String l = server.arg("r");
  int from = 0, n = 0;
  while (from < (int)l.length()) {
    int comma = l.indexOf(',', from);
    if (comma < 0) comma = l.length();
    String c = l.substring(from, comma);
    from = comma + 1;
    bool ok = model && (int)c.length() == model->exLen;
    for (size_t i = 0; ok && i < c.length(); i++) ok = isdigit((unsigned char)c[i]);
    if (ok) {
      if (catRead("EX" + c + ";", true)) n++;
    }
  }
  server.send(200, "application/json", "{\"queued\":" + String(n) + "}");
}

// /api/exv  valori del menu letti finora
static void hExv() {
  String j; j.reserve(exCount * 20 + 40);
  j = "{\"g\":" + String(exGen) + ",\"m\":\"" + String(model ? model->key : "") + "\",\"v\":{";
  for (int i = 0; i < exCount; i++) {
    if (i) j += ",";
    j += "\""; j += exVals[i].code; j += "\":\""; j += exVals[i].val; j += "\"";
  }
  j += "}}";
  server.send(200, "application/json", j);
}

static void hConsole() {
  uint32_t from = strtoul(server.arg("from").c_str(), nullptr, 10);
  uint32_t end = conBase + conBuf.length();
  if (from < conBase || from > end) from = conBase;
  String t = conBuf.substring(from - conBase);
  server.send(200, "application/json", "{\"t\":\"" + jsEsc(t) + "\",\"next\":" + String(end) + "}");
}

static void hWifiScan() {
  int n = WiFi.scanNetworks();
  String j = "[";
  for (int i = 0; i < n && i < 25; i++) {
    if (i) j += ",";
    j += "{\"ssid\":\"" + jsEsc(WiFi.SSID(i)) + "\",\"rssi\":" + String(WiFi.RSSI(i)) + "}";
  }
  j += "]";
  WiFi.scanDelete();
  server.send(200, "application/json", j);
}

static void hWifi() {
  prefs.begin("yaesuadv", false);
  if (server.hasArg("forget")) { prefs.remove("ssid"); prefs.remove("pass"); }
  else { prefs.putString("ssid", server.arg("ssid")); prefs.putString("pass", server.arg("pass")); }
  prefs.end();
  server.send(200, "application/json", "{\"ok\":true}");
  msgScreen(TR("Riavvio...", "Restarting..."));
  delay(500);
  ESP.restart();
}

// /api/lang?l=it|en  lingua scelta dalla pagina web (salvata anche per il Cardputer)
static void hLang() {
  langEn = server.arg("l") == "en";
  prefs.begin("yaesuadv", false);
  prefs.putUChar("lang", langEn ? 1 : 0);
  prefs.end();
  scrKey = "";
  if (uiMode == UI_SETTINGS) { sLang = langEn; settingsDraw(); }
  server.send(200, "application/json", "{\"ok\":true}");
}

// /api/presets  GET: le 6 memorie rapide (JSON salvato com'e')   POST: le salva
static void hPresets() {
  if (server.method() == HTTP_POST) {
    String d = server.arg("plain");
    d.trim();
    if (!d.startsWith("[") || !d.endsWith("]") || d.length() > 1500) {
      server.send(400, "application/json", "{\"ok\":false}");
      return;
    }
    prefs.begin("yaesuadv", false);
    prefs.putString("presets", d);
    prefs.end();
    server.send(200, "application/json", "{\"ok\":true}");
    return;
  }
  prefs.begin("yaesuadv", true);
  String d = prefs.getString("presets", "[]");
  prefs.end();
  server.send(200, "application/json", d.length() ? d : String("[]"));
}

static void webBegin() {
  server.on("/", []() { server.send_P(200, "text/html", WEB_PAGE); });
  server.on("/menu.js", []() {
    String m = server.arg("m");
    PGM_P t = nullptr;
    if (m == "891") t = MENU_891; else if (m == "991") t = MENU_991; else if (m == "dx10") t = MENU_DX10;
    else if (m == "dx101") t = MENU_DX101; else if (m == "710") t = MENU_710;
    if (t) { server.sendHeader("Cache-Control", "max-age=86400"); server.send_P(200, "application/javascript", t); }
    else server.send(404, "text/plain", "");
  });
  server.on("/api/state",    hState);
  server.on("/api/cmd",      hCmd);
  server.on("/api/ex",       hEx);
  server.on("/api/exv",      hExv);
  server.on("/api/console",  hConsole);
  server.on("/api/wifiscan", hWifiScan);
  server.on("/api/wifi",     hWifi);
  server.on("/api/lang",     hLang);
  server.on("/api/presets",  hPresets);
  server.onNotFound([]() { server.sendHeader("Location", "/"); server.send(302, "text/plain", ""); });
  server.begin();
  MDNS.begin(MDNS_NAME);
  MDNS.addService("http", "tcp", 80);
}

// ============================================================================
void setup() {
  auto mc = M5.config();
  M5Cardputer.begin(mc, true);
  if (M5Cardputer.Display.width() < M5Cardputer.Display.height())
    M5Cardputer.Display.setRotation((M5Cardputer.Display.getRotation() + 1) & 3);
  M5Cardputer.Display.setBrightness(120);
  uint32_t tSplash = millis();
  splashDraw();
  loadCfg();
  onBaudFound = saveBaud;
  splashStatus(TR("Avvio " FW_VERSION "...", "Starting " FW_VERSION "..."));
  splashStatus(TR("Avvio USB host...", "Starting USB host..."));
  if (!catBegin()) usbMsg = TR("Errore avvio USB host", "USB host start error");
  wifiStart();
  splashStatus(TR("Server web...", "Web server..."));
  webBegin();

  splashStatus(TR("S impostazioni", "S settings"), C_AC);
  while (millis() - tSplash < 2500) delay(20);

  drawStatus(true);
}

void loop() {
  M5Cardputer.update();
  uiKeyboard();
  catTick();
  server.handleClient();

  static uint32_t tScr = 0;
  if (uiMode == UI_STATUS && millis() - tScr > 400) { tScr = millis(); drawStatus(); }
  delay(2);
}
