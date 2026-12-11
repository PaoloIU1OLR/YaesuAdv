// ============================================================================
//  ui.h  -  YaesuAdv  -  IU1OLR
//  Schermo del Cardputer ADV (240 x 135), stesso stile di nanoAdv:
//    - schermata di avvio colorata
//    - schermata di stato (radio riconosciuta, frequenza, rete, password, indirizzo)
//    - pagina impostazioni (nome e password della rete YaesuAdv, baud CAT, porta USB, lingua)
//  Tutti i testi in italiano e inglese (TR it/en, impostazione "Lingua").
//  Tasti sulla schermata di stato:  S / OK = impostazioni
// ============================================================================
#pragma once

#define AP_SSID_DEF "YaesuAdv"
#define AP_PASS_DEF "yaesuadv73"

// colori (RGB565)
#define C_BG    0x0000
#define C_BAR   0x10A2
#define C_DIM   0x8C51
#define C_TXT   0xFFFF
#define C_OK    0x2E68
#define C_BAD   0xF9A6
#define C_AC    0xFEA0
#define C_AC2   0x06DF
#define C_SEL   0x1A6E
#define C_SPL   0x0006

// impostazioni salvate
static String apSsid = AP_SSID_DEF, apPass = AP_PASS_DEF;

// stato rete (definiti nel .ino)
extern bool   apMode;
extern String netSsid, netPass, netUrl;

enum UiMode { UI_STATUS, UI_SETTINGS };
static UiMode uiMode = UI_STATUS;
static String scrKey;

static void loadUiPrefs(Preferences &p) {
  apSsid = p.getString("apssid", AP_SSID_DEF);
  apPass = p.getString("appass", AP_PASS_DEF);
  catBaudSel = constrain(p.getUChar("baudsel", 0), 0, CAT_NBAUD);          // 0 = automatica
  catBaudIdx = constrain(p.getUChar("lastbaud", 0), 0, CAT_NBAUD - 1);      // ultima che ha funzionato
  catIntf    = constrain(p.getUChar("intf", 0), 0, 1);
  langEn     = p.getUChar("lang", 0) == 1;
  if (apSsid.length() == 0) apSsid = AP_SSID_DEF;
}

// ----------------------------------------------------------------------------
//  utilita' di disegno
// ----------------------------------------------------------------------------
static void fitText(const String &s, int x, int y, int maxW) {
  auto &d = M5Cardputer.Display;
  String t = s;
  while (t.length() > 1 && d.textWidth(t) > maxW) t.remove(t.length() - 1);
  if (t.length() < s.length() && t.length() > 2) { t.remove(t.length() - 1); t += "~"; }
  d.drawString(t, x, y);
}

static uint16_t hue565(float h) {          // h 0..1 -> colore saturo
  float r, g, b; int i = (int)(h * 6) % 6; float f = h * 6 - (int)(h * 6);
  switch (i) {
    case 0: r = 1; g = f; b = 0; break;     case 1: r = 1 - f; g = 1; b = 0; break;
    case 2: r = 0; g = 1; b = f; break;     case 3: r = 0; g = 1 - f; b = 1; break;
    case 4: r = f; g = 0; b = 1; break;     default: r = 1; g = 0; b = 1 - f; break;
  }
  return M5Cardputer.Display.color565(r * 255, g * 255, b * 255);
}

// ----------------------------------------------------------------------------
//  schermata di avvio
// ----------------------------------------------------------------------------
static void splashDraw() {
  auto &d = M5Cardputer.Display;
  d.startWrite();
  d.fillScreen(C_SPL);
  for (int x = 0; x < 240; x++) {           // fasce arcobaleno sopra e sotto
    uint16_t c = hue565(x / 240.0f);
    d.drawFastVLine(x, 0, 4, c);
    d.drawFastVLine(x, 131, 4, c);
  }
  int py = -1;                              // portante RF modulata
  for (int x = 6; x < 234; x++) {
    float env = 0.35f + 0.65f * fabsf(sinf((x - 6) * 3.14159f / 114.0f));
    int y = 96 + (int)(9 * env * sinf(x * 0.45f));
    if (py >= 0) d.drawLine(x - 1, py, x, y, hue565(0.13f + 0.5f * (x / 240.0f)));
    py = y;
  }
  d.setFont(&fonts::FreeSansBold18pt7b);    // titolo lettera per lettera
  d.setTextDatum(top_left);
  const char *title = "YAESUADV";
  const uint16_t cols[] = {0xFEA0, 0xFDA0, 0xFD20, 0xFB4B, 0xF81F, 0xA81F, 0x07FF, 0x06DF};
  int w = d.textWidth(title), x = (240 - w) / 2;
  for (int i = 0; title[i]; i++) {
    char ch[2] = {title[i], 0};
    d.setTextColor(0x0000);
    d.drawString(ch, x + 2, 12);
    d.setTextColor(cols[i]);
    d.drawString(ch, x, 10);
    x += d.textWidth(ch);
  }
  d.setTextDatum(top_center);
  d.setFont(&fonts::FreeSansBold9pt7b);
  d.setTextColor(C_AC2);
  d.drawString("remote Yaesu CAT", 120, 46);
  d.setFont(&fonts::Font2);
  d.setTextColor(C_DIM);
  d.drawString("de", 88, 68);
  d.setFont(&fonts::FreeSansBold9pt7b);
  d.setTextColor(C_AC);
  d.drawString("IU1OLR", 136, 66);
  d.setTextDatum(top_left);
  d.endWrite();
}

static void splashStatus(const String &s, uint16_t col = C_TXT) {
  auto &d = M5Cardputer.Display;
  d.fillRect(0, 112, 240, 18, C_SPL);
  d.setFont(&fonts::Font2);
  d.setTextDatum(top_center);
  d.setTextColor(col, C_SPL);
  d.drawString(s, 120, 114);
  d.setTextDatum(top_left);
}

static void msgScreen(const String &s) { splashDraw(); splashStatus(s); }

// ----------------------------------------------------------------------------
//  schermata di stato
// ----------------------------------------------------------------------------
static void drawStatus(bool force = false) {
  bool usbIn = uDev != nullptr;
  bool conn = catOk();
  bool wifiUp = apMode || WiFi.status() == WL_CONNECTED;
  int clients = apMode ? WiFi.softAPgetStationNum() : -1;
  String line2;
  if (conn) line2 = fmtFreq(rs.fa) + "  " + modeName(rs.mode) + (rs.tx ? "  TX" : "");
  else if (usbIn) line2 = usbMsg.length() ? usbMsg : String(CAT_BAUDS[catBaudIdx]) + " baud";
  else line2 = TR("collega la radio alla USB-C", "plug the radio into the USB-C");
  String key = String(langEn) + String(model ? model->key : "-") + String(conn) + "|" + usbIn + "|" + line2 + "|" + wifiUp + "|" + clients + "|" + netUrl + "|" + netSsid + "|" + netPass;
  if (!force && key == scrKey) return;
  scrKey = key;

  auto &d = M5Cardputer.Display;
  d.startWrite();
  d.fillScreen(C_BG);
  d.setTextDatum(top_left);

  // barra titolo
  d.fillRect(0, 0, 240, 18, C_BAR);
  d.setFont(&fonts::Font2);
  d.setTextColor(C_AC, C_BAR);
  d.drawString("YaesuAdv", 4, 1);
  d.setTextColor(C_DIM, C_BAR);
  d.drawString(FW_VERSION, 70, 1);
  d.drawString(TR("S:menu", "S:setup"), 134, 1);
  if (clients >= 0) {
    d.setTextDatum(top_right);
    d.setTextColor(C_TXT, C_BAR);
    d.drawString(String("c") + clients, 236, 1);
    d.setTextDatum(top_left);
  }

  // stato radio
  uint16_t sc = conn ? C_OK : (usbIn ? C_AC : C_BAD);
  d.fillCircle(11, 31, 6, sc);
  d.setTextColor(sc, C_BG);
  String rn = model ? String(model->name) : (rs.id.length() ? String("ID ") + rs.id : String(TR("Radio", "Radio")));
  fitText(conn ? rn + TR(" collegata", " connected") : (usbIn ? String(TR("Radio: nessuna risposta CAT", "Radio: no CAT reply")) : String(TR("Radio non collegata", "Radio not connected"))), 24, 23, 212);
  d.setTextColor(conn ? (rs.tx ? C_BAD : C_AC2) : C_DIM, C_BG);
  fitText(line2, 24, 40, 212);

  d.drawFastHLine(0, 58, 240, C_BAR);

  // rete e password
  d.setTextColor(C_DIM, C_BG);
  d.drawString(apMode ? TR("Rete", "Network") : TR("Rete casa", "Home net"), 4, 62);
  d.drawString("Password", 4, 80);
  d.setTextColor(wifiUp ? C_TXT : C_BAD, C_BG);
  fitText(wifiUp ? netSsid : netSsid + TR(" (persa)", " (lost)"), 78, 62, 158);
  d.setTextColor(C_TXT, C_BG);
  fitText(netPass.length() ? netPass : String(TR("(nessuna)", "(none)")), 78, 80, 158);

  // indirizzo pagina
  d.setTextColor(C_DIM, C_BG);
  d.drawString(TR("Pagina web", "Web page"), 4, 98);
  d.setFont(&fonts::Font4);
  d.setTextColor(C_AC2, C_BG);
  fitText(netUrl, 4, 110, 236);
  d.setFont(&fonts::Font2);
  if (!apMode) {
    d.setTextColor(C_DIM, C_BG);
    d.setTextDatum(top_right);
    d.drawString("yaesuadv.local", 236, 98);
    d.setTextDatum(top_left);
  }
  d.endWrite();
}

// ----------------------------------------------------------------------------
//  pagina impostazioni
// ----------------------------------------------------------------------------
enum { S_SSID, S_PASS, S_BAUD, S_INTF, S_LANG, S_SAVE, S_DEF, S_N };
#define S_ROWS 6
static int    sSel = 0, sTop = 0;
static bool   sEdit = false;
static String sSsid, sPass, sBuf, sNote;
static int    sBaud = 0, sIntf = 0;
static bool   sLang = false;
static uint16_t sNoteCol = C_DIM;

static void settingsOpen() {
  uiMode = UI_SETTINGS;
  sSel = 0; sTop = 0; sEdit = false;
  sSsid = apSsid; sPass = apPass;
  sBaud = catBaudSel; sIntf = catIntf; sLang = langEn;
  sNote = "";
}

static void settingsDraw() {
  auto &d = M5Cardputer.Display;
  d.startWrite();
  d.fillScreen(C_BG);
  d.setFont(&fonts::Font2);
  d.setTextDatum(top_left);
  d.fillRect(0, 0, 240, 18, C_BAR);
  d.setTextColor(C_AC, C_BAR);
  d.drawString(TR("Impostazioni", "Settings"), 4, 1);
  d.setTextColor(C_DIM, C_BAR);
  d.setTextDatum(top_right);
  d.drawString(TR("rete YaesuAdv / CAT", "YaesuAdv network / CAT"), 236, 1);
  d.setTextDatum(top_left);

  const char *lab[S_N] = {TR("Nome rete", "Network name"), "Password", "Baud CAT", TR("Porta USB", "USB port"),
                          TR("Lingua", "Language"), TR("Salva", "Save"), TR("Predefiniti", "Defaults")};
  if (sSel < sTop) sTop = sSel;
  if (sSel >= sTop + S_ROWS) sTop = sSel - S_ROWS + 1;
  for (int i = sTop; i < S_N && i < sTop + S_ROWS; i++) {
    int y = 20 + (i - sTop) * 16;
    bool sel = (i == sSel);
    if (sel) d.fillRect(0, y - 1, 240, 16, C_SEL);
    uint16_t bg = sel ? C_SEL : C_BG;
    d.setTextColor(sel ? C_TXT : C_DIM, bg);
    d.drawString(lab[i], 6, y);
    String v; uint16_t vc = C_TXT;
    switch (i) {
      case S_SSID: v = (sEdit && sel) ? sBuf + "_" : sSsid; vc = (sEdit && sel) ? C_AC : C_TXT; break;
      case S_PASS: v = (sEdit && sel) ? sBuf + "_" : (sPass.length() ? sPass : String(TR("(rete aperta)", "(open network)"))); vc = (sEdit && sel) ? C_AC : C_TXT; break;
      case S_BAUD: v = sBaud == 0 ? String(TR("< Automatica >", "< Automatic >")) : "< " + String(CAT_BAUDS[sBaud - 1]) + " >"; vc = C_AC2; break;
      case S_INTF: v = String("< ") + sIntf + (sIntf == 0 ? " Enhanced >" : " Standard >"); vc = C_AC2; break;
      case S_LANG: v = sLang ? "< English >" : "< Italiano >"; vc = C_AC2; break;
      case S_SAVE: v = (sSsid != apSsid || sPass != apPass) ? TR("e riavvia", "and restart") : ""; vc = C_AC; break;
      case S_DEF:  v = TR("rete, baud auto, porta 0", "network, auto baud, port 0"); vc = C_DIM; break;
    }
    d.setTextColor(vc, bg);
    fitText(v, 88, y, 148);
  }
  d.fillRect(0, 118, 240, 17, C_BAR);
  d.setTextColor(sNote.length() ? sNoteCol : C_DIM, C_BAR);
  String help = sEdit ? TR("scrivi   DEL cancella   OK conferma   ` annulla", "type   DEL delete   OK confirm   ` cancel")
                      : TR("; . scegli   OK cambia   , / valore   ` esci", "; . select   OK change   , / value   ` exit");
  fitText(sNote.length() ? sNote : help, 4, 119, 232);
  d.endWrite();
}

static void settingsSave();   // nel .ino

static void settingsKey(const Keyboard_Class::KeysState &k) {
  sNote = "";
  if (sEdit) {
    if (k.enter) {
      if (sSel == S_SSID) {
        sBuf.trim();
        if (sBuf.length() < 1 || sBuf.length() > 31) { sNote = TR("Nome rete: da 1 a 31 caratteri", "Network name: 1 to 31 characters"); sNoteCol = C_BAD; settingsDraw(); return; }
        sSsid = sBuf;
      } else {
        if (sBuf.length() > 0 && (sBuf.length() < 8 || sBuf.length() > 63)) { sNote = TR("Password: 8-63 caratteri o vuota", "Password: 8-63 characters or empty"); sNoteCol = C_BAD; settingsDraw(); return; }
        sPass = sBuf;
      }
      sEdit = false;
    } else if (k.del) {
      if (sBuf.length()) sBuf.remove(sBuf.length() - 1);
    } else {
      for (char c : k.word) {
        if (c == '`') { sEdit = false; break; }
        if (c >= 32 && c < 127 && sBuf.length() < (sSel == S_SSID ? 31u : 63u)) sBuf += c;
      }
    }
    settingsDraw();
    return;
  }

  for (char c : k.word) {
    if (c == ';') sSel = (sSel + S_N - 1) % S_N;
    else if (c == '.') sSel = (sSel + 1) % S_N;
    else if (c == ',' || c == '/') {
      int dd = (c == '/') ? 1 : -1;
      if (sSel == S_BAUD) sBaud = (sBaud + dd + CAT_NBAUD + 1) % (CAT_NBAUD + 1);
      if (sSel == S_INTF) sIntf = sIntf ? 0 : 1;
      if (sSel == S_LANG) sLang = !sLang;
    }
    else if (c == '`') {                    // esci senza salvare
      uiMode = UI_STATUS; scrKey = "";
      return;
    }
  }
  if (k.enter) {
    switch (sSel) {
      case S_SSID: sEdit = true; sBuf = sSsid; break;
      case S_PASS: sEdit = true; sBuf = sPass; break;
      case S_BAUD: sBaud = (sBaud + 1) % (CAT_NBAUD + 1); break;
      case S_INTF: sIntf = sIntf ? 0 : 1; break;
      case S_LANG: sLang = !sLang; break;
      case S_DEF:  sSsid = AP_SSID_DEF; sPass = AP_PASS_DEF; sBaud = 0; sIntf = 0;
                   sNote = TR("Predefiniti pronti: scegli Salva", "Defaults ready: choose Save"); sNoteCol = C_AC; break;
      case S_SAVE: settingsSave(); return;
    }
  }
  settingsDraw();
}

// ----------------------------------------------------------------------------
//  tastiera: da chiamare nel loop dopo M5Cardputer.update()
// ----------------------------------------------------------------------------
static void uiKeyboard() {
  if (!M5Cardputer.Keyboard.isChange() || !M5Cardputer.Keyboard.isPressed()) return;
  Keyboard_Class::KeysState k = M5Cardputer.Keyboard.keysState();
  if (uiMode == UI_SETTINGS) { settingsKey(k); return; }
  bool open = k.enter;
  for (char c : k.word) if (c == 's' || c == 'S') open = true;
  if (open) { settingsOpen(); settingsDraw(); }
}
