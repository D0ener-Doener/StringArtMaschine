// Steuerung der String-Art-Maschine (ESP32-S3, Arduino-Core 3.x oder neuer).
// In der Arduino-IDE als Board "ESP32S3 Dev Module" wählen, sonst nichts umstellen.
// Braucht keine zusätzlichen Bibliotheken. Dein WLAN trägst du in wlan.h ein,
// andere Anpassungen stehen in config.h.
//
// Kern 1 (loop) bewegt Motor und Servo, Kern 0 (webTask) bedient die Webseite.

#include <Arduino.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

#include <atomic>
#include <vector>

#include "config.h"
#include "seite.h"
#include "wicklung.h"
#include "wlan.h"

#if !CONFIG_IDF_TARGET_ESP32S3
#error "Falsches Board: bitte ESP32S3 Dev Module wählen. Die Anschlüsse passen nur dazu. / Wrong board: select ESP32S3 Dev Module."
#endif

constexpr bool gleich(const char *a, const char *b) { return *a == *b && (*a == 0 || gleich(a + 1, b + 1)); }
static_assert(!gleich(WLAN_NAME, "DEIN-WLAN-NAME"), "Bitte zuerst in wlan.h deinen WLAN-Namen und dein Passwort eintragen. / Enter your Wi-Fi name and password in wlan.h first.");

enum class Befehl { KEINER, EINRICHTEN, DREHEN, NULLPUNKT, MESSEN, MESSWERT, STARTNAGEL, START, WECHSEL, VORBEREITEN, PROBE, SENKRECHT, INNEN, LINIE, TELLERRICHTUNG, HEBELRICHTUNG };

std::atomic<Befehl> befehl{Befehl::KEINER};
std::atomic<int> befehlWert{0};
std::atomic<bool> beschaeftigt{false};
std::atomic<bool> stopp{false};
std::atomic<bool> pauseGewuenscht{false};
std::atomic<int> fortschritt{0};  // Index des zuletzt umwickelten Nagels
std::atomic<const char *> meldung{"Bereit. Bitte „Einrichten starten“ drücken."};

// Nur ändern, solange die Maschine stillsteht.
int groesse = GROESSE_AM_ANFANG;
int naegel = GROESSEN[GROESSE_AM_ANFANG].naegel;
int schritteProNagel = SCHRITTE_PRO_RUNDE / GROESSEN[GROESSE_AM_ANFANG].naegel;
std::vector<uint16_t> folge;

// Gehört allein Kern 1.
enum class Hebel { UNBEKANNT, AUSSEN, INNEN, PROBE };  // PROBE = zum Einstellen nach innen geschwenkt
std::atomic<Hebel> hebel{Hebel::UNBEKANNT};
std::atomic<int> senkrecht{HEBEL_SENKRECHT};
std::atomic<int> innen{HEBEL_INNEN};
std::atomic<bool> tellerVor{TELLER_DIR_VOR};            // auf der Webseite umschaltbar
std::atomic<bool> innenPositiv{HEBEL_INNEN_POSITIV};
std::atomic<bool> kontrolle{false};                      // Kontrollpause, auf der Webseite umschaltbar
float winkel = 0;            // zuletzt eingestellter Hebelwinkel, 0 = senkrecht
bool winkelBekannt = false;  // nach dem Einschalten weiß niemand, wo der Servo steht
std::atomic<bool> turmAb{false};
bool nullGesetzt = false;
int luecke = 0;       // Lücke vor der Nadel, über volle Umdrehungen weitergezählt
long tellerPos = 0;   // Motorschritte seit dem Nullpunkt
int korrektur[MESSPUNKTE] = {};
int messpunkt = -1;   // -1 = es wird nicht gemessen

const char *const MESSTEXTE[MESSPUNKTE] = {
    "Messpunkt 1 von 8: Nadel mit den Fein-Tasten auf Lückenmitte stellen, dann speichern.",
    "Messpunkt 2 von 8: Nadel mit den Fein-Tasten auf Lückenmitte stellen, dann speichern.",
    "Messpunkt 3 von 8: Nadel mit den Fein-Tasten auf Lückenmitte stellen, dann speichern.",
    "Messpunkt 4 von 8: Nadel mit den Fein-Tasten auf Lückenmitte stellen, dann speichern.",
    "Messpunkt 5 von 8: Nadel mit den Fein-Tasten auf Lückenmitte stellen, dann speichern.",
    "Messpunkt 6 von 8: Nadel mit den Fein-Tasten auf Lückenmitte stellen, dann speichern.",
    "Messpunkt 7 von 8: Nadel mit den Fein-Tasten auf Lückenmitte stellen, dann speichern.",
    "Messpunkt 8 von 8: Nadel mit den Fein-Tasten auf Lückenmitte stellen, dann speichern."};

WebServer server(80);
Preferences speicher;

// ---------------------------------------------------------------- Antrieb

constexpr int SERVO_BIT = 14;  // mehr kann der ESP32-S3 nicht

void servoAn() { ledcAttach(PIN_SERVO, 50, SERVO_BIT); }

void stelleServo() {
  float grad = senkrecht + (innenPositiv ? winkel : -winkel);
  uint32_t us = 500 + lroundf(grad * 1900 / 180);
  ledcWrite(PIN_SERVO, (us << SERVO_BIT) / 20000);
}

// Schwenkt mit sanftem Anlauf und sanftem Bremsen, damit nichts ruckt. Liefert false, wenn "Sofort anhalten"
// gedrückt wurde; der Hebel bleibt dann stehen, wo er ist.
bool schwenke(float ziel, Hebel danach, float v = HEBEL_V) {
  hebel = Hebel::UNBEKANNT;
  if (!winkelBekannt) {  // Der Servo springt beim allerersten Mal von selbst dorthin.
    winkel = ziel;
    winkelBekannt = true;
    stelleServo();
    delay(600);
  }
  const float start = winkel, weg = fabsf(ziel - start);
  for (int i = 1; winkel != ziel; i++) {  // Der Servo bekommt alle 20 ms einen neuen Wert.
    if (stopp) return false;
    float s = schwenkWeg(i * 0.02f, weg, v, HEBEL_RAMPE_MS / 1000.0f);
    winkel = s >= weg ? ziel : start + (ziel > start ? s : -s);
    stelleServo();
    delay(20);
  }
  delay(HEBEL_RUHE_MS);
  if (stopp) return false;
  hebel = danach;
  return true;
}

// Der Fadenstapel wächst, deshalb schwenkt der Hebel gegen Ende etwas weiter und damit höher.
float innenWinkel(int linie, int gesamt) {
  float w = innen + (gesamt > 0 ? (float)HEBEL_ZUSATZ * linie / gesamt : 0);
  return w < HEBEL_INNEN_MAX ? w : HEBEL_INNEN_MAX;
}

bool nadelAussen(float v = HEBEL_V) { return schwenke(0, Hebel::AUSSEN, v); }
bool nadelInnen() { return schwenke(innenWinkel(fortschritt, (int)folge.size() - 1), Hebel::INNEN); }

void puls(int pin, float v) {
  uint32_t us = (uint32_t)(1e6f / v);
  digitalWrite(pin, HIGH);
  delayMicroseconds(3);
  digitalWrite(pin, LOW);
  delayMicroseconds(us > 13 ? us - 3 : 10);
}

// Liefert false, wenn "Sofort anhalten" gedrückt wurde.
bool dreheRoh(long schritte) {
  int richtung = schritte > 0 ? 1 : -1;
  long n = labs(schritte);
  digitalWrite(PIN_TELLER_DIR, (richtung > 0) == tellerVor.load());
  delayMicroseconds(20);
  for (long i = 0; i < n; i++) {
    if (stopp) return false;
    puls(PIN_TELLER_STEP, rampe(i, n, TELLER_V, TELLER_A));
    tellerPos += richtung;
  }
  return !stopp;
}

bool dreheSchritte(long s) {
  if (s == 0) return !stopp;
  // Rückwärts etwas zu weit fahren und dann immer vorwärts ankommen.
  if (s > 0) return dreheRoh(s);
  return dreheRoh(s - TELLER_ANFAHRT) && dreheRoh(TELLER_ANFAHRT);
}

bool dreheNaegel(int n) {
  long ziel = lueckeInSchritten(luecke + n, korrektur, naegel, schritteProNagel);
  if (!dreheSchritte(ziel - tellerPos)) return false;
  luecke += n;
  return true;
}

// Schlüssel im Speicher, für jede Bildgröße ein eigener.
String schluessel(const char *name) { return String(name) + String(groesse); }
String folgeDatei() { return "/folge" + String(groesse) + ".txt"; }

void merkeLinie(int linie) {
  fortschritt = linie;
  speicher.putInt(schluessel("index").c_str(), linie);
}

// ---------------------------------------------------------------- Abläufe

bool angefangen() { return fortschritt > 0 && fortschritt + 1 < (int)folge.size(); }

// Die Maschine hat keinen Sensor: Danach stellst du den Nullpunkt von Hand ein.
const char *einrichten() {
  nullGesetzt = false;
  messpunkt = -1;
  if (!nadelAussen(HEBEL_V_SANFT)) return nullptr;
  digitalWrite(PIN_ENABLE, LOW);
  return "Die Nadel steht außen. Teller mit den Tasten drehen, bis die Nadel vor der Lücke zwischen dem "
         "letzten Nagel und Nagel 0 steht. Dann als Nullpunkt speichern.";
}

const char *drehen(int schritte) {
  if (hebel != Hebel::AUSSEN) return "Der Teller lässt sich nur drehen, wenn die Nadel außen steht.";
  if (messpunkt >= 0) {
    long neu = tellerPos + schritte - (long)luecke * schritteProNagel;
    if (labs(neu) > schritteProNagel / 2)
      return "Zu weit: Messpunkt liegt höchstens eine halbe Lücke daneben. Nullpunkt prüfen.";
    return dreheSchritte(schritte) ? "Nadel auf Lückenmitte stellen, dann Messwert speichern." : nullptr;
  }
  nullGesetzt = false;
  return dreheSchritte(schritte) ? "Nullpunkt einstellen und speichern." : nullptr;
}

const char *nullpunkt() {
  if (hebel != Hebel::AUSSEN) return "Bitte zuerst „Einrichten starten“ drücken.";
  // Gespeicherte Messwerte gelten ab jetzt relativ zu dieser Lücke 0.
  for (int k = MESSPUNKTE - 1; k >= 0; k--) korrektur[k] -= korrektur[0];
  messpunkt = -1;
  luecke = 0;
  tellerPos = 0;
  nullGesetzt = true;
  if (angefangen()) return "Nullpunkt gespeichert. Jetzt noch einmal „Weitermachen vorbereiten“ drücken.";
  return "Nullpunkt gespeichert. Neue Platte: jetzt ausmessen. Sonst: Zum Startnagel.";
}

// Zum Einstellen: Nadel nach innen und wieder zurück, ohne zu wickeln.
const char *probe() {
  if (hebel == Hebel::PROBE) return nadelAussen(HEBEL_V_SANFT) ? "Die Nadel steht wieder außen." : nullptr;
  if (hebel != Hebel::AUSSEN) return "Das geht nur, wenn die Nadel außen steht.";
  return schwenke(innen, Hebel::PROBE, HEBEL_V_SANFT)
             ? "Die Nadel steht innen. Höhe über dem Holz prüfen, dann denselben Knopf noch einmal drücken."
             : nullptr;
}

const char *stelleSenkrecht(int grad) {
  if (hebel != Hebel::AUSSEN) return "Bitte zuerst „Einrichten starten“ drücken.";
  senkrecht = constrain(senkrecht + grad, HEBEL_SENKRECHT - 30, HEBEL_SENKRECHT + 30);
  speicher.putInt("senkrecht", senkrecht);
  stelleServo();
  delay(200);
  return "Gespeichert. Der Hebel soll jetzt genau senkrecht stehen.";
}

const char *stelleInnen(int grad) {
  if (hebel != Hebel::AUSSEN && hebel != Hebel::PROBE) return "Das geht nur, wenn die Maschine nicht wickelt.";
  innen = constrain(innen + grad, HEBEL_INNEN_MIN, HEBEL_INNEN_MAX);
  speicher.putInt("innen", innen);
  if (hebel == Hebel::PROBE && !schwenke(innen, Hebel::PROBE, HEBEL_V_SANFT)) return nullptr;
  return "Gespeichert. Mehr Grad heißt: weiter innen und höher über den Fäden.";
}

// Nur bei senkrechtem Hebel: Dort ist der Servowinkel in beiden Richtungen gleich, es springt nichts.
const char *tauscheHebelrichtung() {
  if (hebel == Hebel::PROBE) return "Die Nadel zuerst mit „Nadel nach innen / außen“ zurückschwenken.";
  if (hebel != Hebel::AUSSEN) return "Bitte zuerst „Einrichten starten“ drücken.";
  innenPositiv = !innenPositiv;
  speicher.putBool("hebelpos", innenPositiv);
  return "Gespeichert. Der Hebel schwenkt jetzt andersherum. Mit „Nadel nach innen / außen“ prüfen.";
}

// Nullpunkt und Messwerte gelten nur für eine Drehrichtung.
const char *tauscheTellerrichtung() {
  if (hebel != Hebel::AUSSEN) return "Bitte zuerst „Einrichten starten“ drücken.";
  if (angefangen()) return "Nicht mitten in einem Bild: Der Rest würde gespiegelt.";
  tellerVor = !tellerVor;
  speicher.putBool("tellervor", tellerVor);
  for (int g = 0; g < ANZAHL_GROESSEN; g++) speicher.remove(("korr" + String(g)).c_str());
  for (int &k : korrektur) k = 0;
  nullGesetzt = false;
  messpunkt = -1;
  return "Gespeichert. Der Teller dreht jetzt andersherum. Nullpunkt neu setzen und die Platte ausmessen.";
}

const char *messen() {
  if (!nullGesetzt) return "Bitte zuerst den Nullpunkt speichern.";
  if (hebel != Hebel::AUSSEN) return "Ausmessen geht nur, wenn die Nadel außen steht.";
  for (int &k : korrektur) k = 0;
  luecke = modN(luecke, naegel);
  tellerPos = modN(tellerPos, naegel * schritteProNagel);
  if (!dreheNaegel(luecke > naegel / 2 ? naegel - luecke : -luecke)) return nullptr;
  messpunkt = 0;
  return MESSTEXTE[0];
}

const char *messwert() {
  if (messpunkt < 0) return "Bitte zuerst das Ausmessen starten.";
  korrektur[messpunkt] = tellerPos - (long)luecke * schritteProNagel;
  if (messpunkt + 1 < MESSPUNKTE) {
    if (!dreheNaegel(naegel / MESSPUNKTE)) return nullptr;
    return MESSTEXTE[++messpunkt];
  }
  messpunkt = -1;
  speicher.putBytes(schluessel("korr").c_str(), korrektur, sizeof korrektur);
  if (!dreheNaegel(naegel / MESSPUNKTE)) return nullptr;
  return "Platte ausgemessen. Weiter mit: Zum Startnagel.";
}

const char *zumStartnagel() {
  if (folge.size() < 2) return "Bitte zuerst eine Nagelfolge laden.";
  if (!nullGesetzt) return "Bitte zuerst den Nullpunkt speichern.";
  if (hebel != Hebel::AUSSEN) return "Die Nadel steht innen. Mit Start geht es weiter.";
  if (fortschritt + 1 >= (int)folge.size()) return "Diese Folge ist fertig. Zum Wiederholen neu laden.";
  messpunkt = -1;
  int weg = modN(folge[fortschritt] - luecke, naegel);
  if (weg > naegel / 2) weg -= naegel;
  if (!dreheNaegel(weg)) return nullptr;
  if (fortschritt > 0)
    return "Faden am Nagel direkt rechts neben der Nadel festknoten (von vorn gesehen), das alte "
           "Fadenende gleich mit. Dann Start / Weiter.";
  return "Faden am Nagel direkt rechts neben der Nadel festknoten (von vorn gesehen), dann Start.";
}

// Nach Stromausfall, Stopp oder Fadenriss. Erst den Nullpunkt neu setzen lassen,
// dann zum letzten umwickelten Nagel fahren. Gewickelt wird erst mit Start.
const char *vorbereiten() {
  if (folge.size() < 2) return "Bitte zuerst eine Nagelfolge laden.";
  if (fortschritt + 1 >= (int)folge.size()) return "Diese Folge ist fertig. Zum Wiederholen neu laden.";
  return nullGesetzt && hebel == Hebel::AUSSEN ? zumStartnagel() : einrichten();
}

const char *wickeln() {
  int n = folge.size();
  if (n < 2) return "Bitte zuerst eine Nagelfolge laden.";
  if (!nullGesetzt) return "Bitte zuerst den Nullpunkt speichern.";
  if (fortschritt + 1 >= n) return "Diese Folge ist fertig. Zum Wiederholen neu laden.";
  if (hebel == Hebel::PROBE) return "Die Nadel zuerst wieder nach außen schwenken.";
  if (hebel == Hebel::UNBEKANNT) return "Bitte zuerst „Einrichten starten“ drücken.";
  if (hebel == Hebel::AUSSEN && (messpunkt >= 0 || modN(luecke, naegel) != folge[fortschritt]))
    return "Bitte zuerst zum Startnagel fahren und den Faden festknoten.";

  meldung = "Wickelt.";
  int gestartetBei = fortschritt;
  if (hebel == Hebel::AUSSEN && !nadelInnen()) return nullptr;
  while (fortschritt + 1 < n) {
    if (pauseGewuenscht) return "Pause. Position bleibt erhalten.";
    if (kontrolleFaellig(fortschritt, gestartetBei, kontrolle ? KONTROLLE_ALLE : 0))
      return "Kontrollpause. Ist der Faden noch heil und straff? Dann Start / Weiter.";
    // Innen über den liegenden Fäden bis neben den Nagel, durch die Lücke hinaus,
    // außen tief am Nagel vorbei und durch die nächste Lücke wieder hinein.
    Umrundung u = planeNagel(luecke, folge[fortschritt + 1], naegel);
    if (!dreheNaegel(u.bisLuecke) || !nadelAussen() || !dreheNaegel(u.vorbei)) return nullptr;
    // Die letzte Umrundung endet außen, dort lässt sich der Faden festknoten.
    if (fortschritt + 2 < n && !nadelInnen()) return nullptr;
    merkeLinie(fortschritt + 1);
  }
  return "Fertig! Faden festknoten und abschneiden.";
}

// Nach einem Fadenriss: zurück zur letzten Linie, die noch fest hängt.
const char *setzeLinie(int linie) {
  if (folge.size() < 2) return "Bitte zuerst eine Nagelfolge laden.";
  if (linie < 0 || linie + 1 >= (int)folge.size()) return "Diese Linie gibt es in der Folge nicht.";
  if (hebel == Hebel::INNEN || hebel == Hebel::PROBE)
    return "Bitte zuerst „Sofort anhalten“ drücken und den Faden an der Nadel abschneiden.";
  merkeLinie(linie);
  return "Linie gespeichert. Jetzt „Weitermachen vorbereiten“ drücken.";
}

// Erster Druck: Turm darf weg. Zweiter Druck: Turm steht wieder. Die Platte passt nur
// in einer Stellung, und der Motor hält den Teller, deshalb bleibt der Nullpunkt.
const char *platteWechseln() {
  if (hebel != Hebel::AUSSEN) return "Bitte zuerst „Einrichten starten“ drücken.";
  messpunkt = -1;
  turmAb = !turmAb;
  if (turmAb)
    return "Turm abnehmen und Platte wechseln, ohne den Teller zu drehen. Turm wieder festschrauben, dann "
           "denselben Knopf noch einmal drücken.";
  return nullGesetzt ? "Neue Platte: jetzt das Ausmessen starten." : "Jetzt den Nullpunkt einstellen.";
}

void loop() {
  Befehl b = befehl;
  if (b == Befehl::KEINER) {
    delay(10);
    return;
  }
  const char *ergebnis = nullptr;
  if (turmAb && b != Befehl::WECHSEL) {
    ergebnis = "Zuerst den Turm wieder festschrauben und noch einmal „Platte wechseln“ drücken.";
  } else switch (b) {
    case Befehl::EINRICHTEN: ergebnis = einrichten(); break;
    case Befehl::DREHEN: ergebnis = drehen(befehlWert); break;
    case Befehl::NULLPUNKT: ergebnis = nullpunkt(); break;
    case Befehl::MESSEN: ergebnis = messen(); break;
    case Befehl::MESSWERT: ergebnis = messwert(); break;
    case Befehl::STARTNAGEL: ergebnis = zumStartnagel(); break;
    case Befehl::START: ergebnis = wickeln(); break;
    case Befehl::WECHSEL: ergebnis = platteWechseln(); break;
    case Befehl::LINIE: ergebnis = setzeLinie(befehlWert); break;
    case Befehl::PROBE: ergebnis = probe(); break;
    case Befehl::SENKRECHT: ergebnis = stelleSenkrecht(befehlWert); break;
    case Befehl::INNEN: ergebnis = stelleInnen(befehlWert); break;
    case Befehl::TELLERRICHTUNG: ergebnis = tauscheTellerrichtung(); break;
    case Befehl::HEBELRICHTUNG: ergebnis = tauscheHebelrichtung(); break;
    case Befehl::VORBEREITEN: ergebnis = vorbereiten(); break;
    case Befehl::KEINER: break;
  }
  if (!ergebnis) {  // abgebrochen: Die Position ist nicht mehr verlässlich.
    digitalWrite(PIN_ENABLE, HIGH);
    nullGesetzt = false;
    hebel = Hebel::UNBEKANNT;
    messpunkt = -1;
    ergebnis = angefangen()
                   ? "Angehalten. Faden an der Nadel abschneiden. Teller von Hand drehen, bis die Nadel vor "
                     "einer Lücke steht. Dann „Weitermachen vorbereiten“ drücken."
                   : "Angehalten. Teller von Hand drehen, bis die Nadel vor einer Lücke steht. Dann "
                     "„Einrichten starten“ drücken.";
  }
  meldung = ergebnis;
  befehl = Befehl::KEINER;
  beschaeftigt = false;
}

// ---------------------------------------------------------------- Webseite

void sendeText(int code, const char *text) { server.send(code, "text/plain; charset=utf-8", text); }

// Nur die eigene Seite darf Befehle geben, keine fremde Webseite, die im selben Browser offen ist.
bool erlaubt() {
  String host = server.hostHeader();
  host.toLowerCase();
  if (host.endsWith(":80")) host.remove(host.length() - 3);
  bool eigen = host == ADRESSE ".local" || host == ADRESSE || host == ADRESSE ".fritz.box" ||
               host == WiFi.localIP().toString();
  String herkunft = server.header("Origin");
  herkunft.toLowerCase();
  if (eigen && (herkunft.isEmpty() || herkunft == "http://" + host)) return true;
  sendeText(403, "Bitte die Seite über http://" ADRESSE ".local öffnen.");
  return false;
}

void webFolge() {
  if (!erlaubt()) return;
  if (beschaeftigt) return sendeText(409, "Die Maschine arbeitet gerade.");
  String text = server.arg("plain");
  std::vector<uint16_t> neu;
  bool vonStringar;
  switch (leseFolge(text.c_str(), text.length(), naegel, neu, &vonStringar)) {
    case Folge::GUT: break;
    case Folge::ANDERE_GROESSE:
      return sendeText(400, "Diese Nagelfolge ist für eine andere Nagelzahl. Bildgröße oben umstellen oder die Folge "
                          "mit der passenden Nagelzahl neu berechnen.");
    case Folge::UNGUELTIG: return sendeText(400, "Diese Datei ist keine gültige Nagelfolge.");
  }
  // Immer in der Zählung der Maschine speichern, dann ist nach dem Neustart nichts mehr umzurechnen.
  text = "N" + String(naegel) + "\n";
  text.reserve(neu.size() * 4 + 8);
  for (uint16_t n : neu) {
    text += n;
    text += '\n';
  }
  File f = LittleFS.open(folgeDatei(), "w");
  bool ok = f && f.print(text) == text.length();
  if (f) f.close();
  if (!ok) return sendeText(500, "Speichern fehlgeschlagen.");
  folge.swap(neu);
  merkeLinie(0);
  String hinweis;
  if (vonStringar) hinweis = "Datei von stringar.com erkannt und umgerechnet. ";
  Belegung voll = vollsterNagel(folge, naegel);
  if (voll.faeden > MAX_FAEDEN_JE_NAGEL)
    hinweis += "Achtung: An Nagel " + String(voll.nagel) + " kommen " + String(voll.faeden) +
               " Fäden an, geprüft ist nur bis " + String(MAX_FAEDEN_JE_NAGEL) +
               ". Die Nadel kann hängen bleiben. Besser weniger Linien wählen.";
  sendeText(200, hinweis.length() ? hinweis.c_str() : "ok");
}

// Holt alles, was zu dieser Bildgröße gespeichert ist. Ein angefangenes Bild
// bleibt so erhalten, auch wenn dazwischen eine andere Größe gewickelt wird.
void ladeGroesse(int g) {
  groesse = g;
  naegel = GROESSEN[g].naegel;
  schritteProNagel = SCHRITTE_PRO_RUNDE / naegel;
  if (speicher.getBytes(schluessel("korr").c_str(), korrektur, sizeof korrektur) != sizeof korrektur)
    for (int &k : korrektur) k = 0;
  folge.clear();
  File f = LittleFS.open(folgeDatei(), "r");
  if (f) {
    String text = f.readString();
    if (leseFolge(text.c_str(), text.length(), naegel, folge) != Folge::GUT) folge.clear();
    f.close();
  }
  int i = speicher.getInt(schluessel("index").c_str(), 0);
  fortschritt = i >= 0 && i < (int)folge.size() ? i : 0;
  nullGesetzt = turmAb = false;
  hebel = Hebel::UNBEKANNT;
  messpunkt = -1;
}

const char *bereitText() {
  return angefangen() ? "Angefangenes Bild gefunden. Faden an der Nadel abschneiden. Teller von Hand "
                        "drehen, bis die Nadel vor einer Lücke steht. Dann „Weitermachen vorbereiten“ drücken."
                      : "Bereit. Bitte „Einrichten starten“ drücken.";
}

void webGroesse() {
  if (!erlaubt()) return;
  if (beschaeftigt) return sendeText(409, "Die Maschine arbeitet gerade.");
  int g = server.arg("wert").toInt();
  if (g < 0 || g >= ANZAHL_GROESSEN) return sendeText(400, "Diese Größe gibt es nicht.");
  digitalWrite(PIN_ENABLE, HIGH);  // Der Turm wird jetzt umgesetzt.
  speicher.putInt("groesse", g);
  ladeGroesse(g);
  meldung = bereitText();
  sendeText(200, "ok");
}

void webBefehl() {
  if (!erlaubt()) return;
  String name = server.arg("name");
  if (name == "stopp") {
    if (beschaeftigt) stopp = true;
    return sendeText(200, "ok");
  }
  if (name == "kontrolle") {  // geht auch, während die Maschine wickelt
    kontrolle = server.arg("wert").toInt() != 0;
    speicher.putBool("kontrolle", kontrolle);
    return sendeText(200, "ok");
  }
  if (name == "pause") {
    pauseGewuenscht = true;
    return sendeText(200, "ok");
  }
  Befehl b = name == "einrichten"   ? Befehl::EINRICHTEN
             : name == "drehen"     ? Befehl::DREHEN
             : name == "null"       ? Befehl::NULLPUNKT
             : name == "messen"     ? Befehl::MESSEN
             : name == "messwert"   ? Befehl::MESSWERT
             : name == "startnagel" ? Befehl::STARTNAGEL
             : name == "start"      ? Befehl::START
             : name == "wechsel"    ? Befehl::WECHSEL
             : name == "vorbereiten" ? Befehl::VORBEREITEN
             : name == "linie"      ? Befehl::LINIE
             : name == "probe"      ? Befehl::PROBE
             : name == "senkrecht"  ? Befehl::SENKRECHT
             : name == "innen"      ? Befehl::INNEN
             : name == "tellerrichtung" ? Befehl::TELLERRICHTUNG
             : name == "hebelrichtung"  ? Befehl::HEBELRICHTUNG
                                    : Befehl::KEINER;
  if (b == Befehl::KEINER) return sendeText(400, "Unbekannter Befehl.");
  if (beschaeftigt) return sendeText(409, "Die Maschine arbeitet gerade.");
  befehlWert = constrain((int)server.arg("wert").toInt(), -12800, 12800);
  stopp = pauseGewuenscht = false;
  beschaeftigt = true;
  befehl = b;
  sendeText(200, "ok");
}

void webStatus() {
  int i = fortschritt;
  int gesamt = folge.empty() ? 0 : (int)folge.size() - 1;
  const Tempo tempo = {schritteProNagel, TELLER_ANFAHRT, TELLER_V, TELLER_A, (float)innen, HEBEL_ZUSATZ,
                       HEBEL_INNEN_MAX, HEBEL_V, HEBEL_RAMPE_MS / 1000.0f, HEBEL_RUHE_MS / 1000.0f};
  int rest = gesamt ? (int)restSekunden(folge, i, naegel, tempo) : 0;
  String s = "{\"text\":\"" + String(meldung.load()) + "\",\"linie\":" + String(i) +
             ",\"gesamt\":" + String(gesamt) + ",\"nagel\":" +
             String(gesamt ? (int)folge[i] : 0) + ",\"groesse\":" + String(groesse) +
             ",\"naegel\":" + String(naegel) + ",\"schritte\":" + String(schritteProNagel) +
             ",\"senkrecht\":" + String((int)senkrecht) + ",\"innen\":" + String((int)innen) +
             ",\"rest\":" + String(rest) + ",\"kontrolle\":" + String(kontrolle ? 1 : 0) +
             ",\"ip\":\"" + WiFi.localIP().toString() + "\"}";
  server.send(200, "application/json", s);
}

// Hält die Verbindung zum WLAN. Fällt es aus, wickelt Kern 1 ungestört weiter.
void pflegeWlan() {
  static bool verbunden = false, nameAktiv = false;
  static uint32_t versuch = 0;
  if (WiFi.status() == WL_CONNECTED) {
    if (verbunden) return;
    verbunden = true;
    if (!nameAktiv && (nameAktiv = MDNS.begin(ADRESSE))) MDNS.addService("http", "tcp", 80);
    Serial.printf("Mit dem WLAN verbunden / connected: http://%s.local oder http://%s\n", ADRESSE,
                  WiFi.localIP().toString().c_str());
    return;
  }
  if (verbunden) {
    Serial.println("WLAN verloren, verbinde neu.");
    verbunden = false;
    versuch = millis();
  }
  if (versuch != 0 && millis() - versuch < 20000) return;
  if (versuch != 0) Serial.println("Noch keine Verbindung. Name und Passwort in wlan.h prüfen, nur 2,4 GHz geht. / No connection yet, check wlan.h, 2.4 GHz only.");
  versuch = millis() | 1;
  WiFi.disconnect();
  WiFi.begin(WLAN_NAME, WLAN_PASSWORT);
}

void webTask(void *) {
  for (;;) {
    pflegeWlan();
    server.handleClient();
    delay(2);
  }
}

void setup() {
  digitalWrite(PIN_ENABLE, HIGH);  // Motor aus, bis du etwas startest
  Serial.begin(115200);
  for (int pin : {PIN_ENABLE, PIN_TELLER_STEP, PIN_TELLER_DIR})
    pinMode(pin, OUTPUT);
  digitalWrite(PIN_ENABLE, HIGH);
  servoAn();  // noch ohne Signal, der Hebel bleibt stehen

  LittleFS.begin(true);
  speicher.begin("stringart");
  senkrecht = constrain((int)speicher.getInt("senkrecht", HEBEL_SENKRECHT), HEBEL_SENKRECHT - 30, HEBEL_SENKRECHT + 30);
  innen = constrain((int)speicher.getInt("innen", HEBEL_INNEN), HEBEL_INNEN_MIN, HEBEL_INNEN_MAX);
  tellerVor = speicher.getBool("tellervor", TELLER_DIR_VOR);
  innenPositiv = speicher.getBool("hebelpos", HEBEL_INNEN_POSITIV);
  kontrolle = speicher.getBool("kontrolle", false);
  int g = speicher.getInt("groesse", GROESSE_AM_ANFANG);
  ladeGroesse(g >= 0 && g < ANZAHL_GROESSEN ? g : GROESSE_AM_ANFANG);
  meldung = bereitText();  // Von selbst fährt die Maschine nie los.

  WiFi.persistent(false);
  WiFi.setHostname(ADRESSE);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);  // sonst kommt „Sofort anhalten“ verzögert an
  static const char *kopf[] = {"Origin"};
  server.collectHeaders(kopf, 1);
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", SEITE); });
  server.on("/status", HTTP_GET, webStatus);
  server.on("/befehl", HTTP_POST, webBefehl);
  server.on("/folge", HTTP_POST, webFolge);
  server.on("/groesse", HTTP_POST, webGroesse);
  server.begin();
  xTaskCreatePinnedToCore(webTask, "web", 8192, nullptr, 1, nullptr, 0);
}
