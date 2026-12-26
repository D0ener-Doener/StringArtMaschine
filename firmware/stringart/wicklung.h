// Reine Rechenlogik ohne Hardware, damit sie sich am PC testen lässt.
//
// Lücke g liegt zwischen Nagel g-1 und Nagel g.
#pragma once
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include <vector>

struct Umrundung {
  int bisLuecke;  // Drehung (in Nägeln, mit Vorzeichen) bis vor den Nagel
  int vorbei;     // danach außen am Nagel vorbei: +1 oder -1
};

inline int modN(int x, int n) { return ((x % n) + n) % n; }

// Kürzester Weg von der aktuellen Lücke zu einer der zwei Lücken am Nagel.
inline Umrundung planeNagel(int luecke, int nagel, int n) {
  int vor = modN(nagel - luecke, n);
  int zurueck = modN(luecke - (nagel + 1), n);
  if (vor <= zurueck) return {vor, +1};
  return {-zurueck, -1};
}

// Abweichung des Bretts in Motorschritten, gemessen an 8 Lücken (0, 25, 50 ...),
// dazwischen linear. luecke darf auch negativ oder größer als n sein.
constexpr int MESSPUNKTE = 8;

inline long lueckeInSchritten(int luecke, const int *korrektur, int n, int proNagel) {
  int abstand = n / MESSPUNKTE;
  int g = modN(luecke, n);
  int k = g / abstand;
  float t = (float)(g % abstand) / abstand;
  float korr = korrektur[k] * (1 - t) + korrektur[(k + 1) % MESSPUNKTE] * t;
  return (long)luecke * proNagel + lroundf(korr);
}

// Geschwindigkeit für Schritt i von insgesamt n (Trapezprofil).
inline float rampe(long i, long n, float vmax, float a) {
  long rand = i < n - 1 - i ? i : n - 1 - i;
  float v = sqrtf(2.0f * a * (rand + 1));
  return v < vmax ? v : vmax;
}

// Wie weit ein Schwenk nach t Sekunden ist: sanft anlaufen, gleichmäßig, sanft abbremsen.
// Bei kurzen Wegen wird v nicht erreicht. weg ist positiv, das Ende wird genau getroffen.
inline float schwenkWeg(float t, float weg, float v, float rampeS) {
  if (weg <= 0) return 0;
  float a = v / rampeS;
  if (weg < v * rampeS) {  // nur anlaufen und abbremsen
    rampeS = sqrtf(weg / a);
    v = a * rampeS;
  }
  float dauer = weg / v + rampeS;
  if (t <= 0) return 0;
  if (t >= dauer) return weg;
  if (t < rampeS) return a * t * t / 2;
  float rest = dauer - t;
  if (rest < rampeS) return weg - a * rest * rest / 2;
  return v * (t - rampeS / 2);
}

// Dauer einer Drehung mit der Rampe von oben, in Sekunden.
inline float drehDauer(long schritte, float vmax, float a) {
  float n = labs(schritte);
  float t = n * a < vmax * vmax ? 2 * sqrtf(n / a) : n / vmax + vmax / a;
  return fmaxf(0, t - 2.92f / sqrtf(2 * a));  // rampe() beginnt schon mit etwas Tempo
}

// Dauer eines Schwenks nach schwenkWeg, in Sekunden.
inline float schwenkDauer(float weg, float v, float rampeS) {
  return weg < v * rampeS ? 2 * sqrtf(weg * rampeS / v) : weg / v + rampeS;
}

struct Tempo {
  int proNagel, anfahrt;             // Teller, in Schritten
  float tellerV, tellerA;
  float innen, zusatz, innenMax;     // Hebel, in Grad
  float hebelV, rampeS, ruheS;
};

// Geschätzte Restzeit in Sekunden, wenn schon "linie" Linien fertig sind.
inline float restSekunden(const std::vector<uint16_t> &folge, int linie, int n, const Tempo &t) {
  int gesamt = (int)folge.size() - 1;
  if (linie >= gesamt) return 0;
  float summe = 0;
  int luecke = folge[linie];
  auto drehe = [&](int naegel) {
    long s = (long)naegel * t.proNagel;
    if (s < 0) summe += drehDauer(s - t.anfahrt, t.tellerV, t.tellerA) + drehDauer(t.anfahrt, t.tellerV, t.tellerA);
    else summe += drehDauer(s, t.tellerV, t.tellerA);
  };
  for (int i = linie; i < gesamt; i++) {
    Umrundung u = planeNagel(luecke, folge[i + 1], n);
    drehe(u.bisLuecke);
    drehe(u.vorbei);
    luecke = modN(luecke + u.bisLuecke + u.vorbei, n);
    float w = t.innen + t.zusatz * i / gesamt;
    if (w > t.innenMax) w = t.innenMax;
    summe += 2 * (schwenkDauer(w, t.hebelV, t.rampeS) + t.ruheS);
  }
  return summe;
}

enum class Folge { GUT, UNGUELTIG, ANDERE_GROESSE };

// Findet in der Textdatei von stringar.com die Zeile mit den Rohdaten: Sie besteht nur aus
// Zahlen und Kommas. Die Nagelzahl steht am Ende der ersten Zeile nach der ersten Überschrift.
inline bool sucheStringar(const char *text, size_t laenge, size_t &von, size_t &bis, long &naegelDort) {
  von = bis = 0;
  naegelDort = 0;
  bool nachUeberschrift = false;
  for (size_t a = 0; a < laenge;) {
    size_t e = a;
    while (e < laenge && text[e] != '\n') e++;
    bool ueberschrift = e - a > 3 && text[a] == '=' && text[a + 1] == '=' && text[a + 2] == '=';
    if (nachUeberschrift && !naegelDort) {
      size_t z = e;
      while (z > a && (text[z - 1] == '\r' || text[z - 1] == ' ')) z--;
      size_t s = z;
      while (s > a && text[s - 1] >= '0' && text[s - 1] <= '9') s--;
      if (s == z || z - s > 4) return false;
      for (; s < z; s++) naegelDort = naegelDort * 10 + (text[s] - '0');
      if (!naegelDort) return false;
    }
    if (ueberschrift) nachUeberschrift = true;
    bool nurZahlen = true, komma = false;
    for (size_t k = a; k < e && nurZahlen; k++) {
      char c = text[k];
      if (c == ',') komma = true;
      else if (!(c >= '0' && c <= '9') && c != ' ' && c != '\r') nurZahlen = false;
    }
    if (nurZahlen && komma && e - a > bis - von) {
      von = a;
      bis = e;
    }
    a = e + 1;
  }
  return naegelDort && bis > von;
}

// Liest Nagelnummern. Die erste Zeile darf "N160" heißen: für wie viele Nägel.
// Dateien von stringar.com zählen im Uhrzeigersinn, die Maschine dagegen. Sie werden umgerechnet.
inline Folge leseFolge(const char *text, size_t laenge, int naegel, std::vector<uint16_t> &ziel,
                       bool *vonStringar = nullptr) {
  size_t i = 0;
  bool umrechnen = false;
  if (vonStringar) *vonStringar = false;
  if (laenge && text[0] == 'N') {
    long n = 0;
    for (i = 1; i < laenge && text[i] >= '0' && text[i] <= '9' && n < 10000; i++)
      n = n * 10 + (text[i] - '0');
    if (n > 0 && n != naegel) return Folge::ANDERE_GROESSE;
    if (n <= 0) return Folge::UNGUELTIG;
  } else {
    size_t von, bis;
    long n;
    if (sucheStringar(text, laenge, von, bis, n)) {
      if (n != naegel) return Folge::ANDERE_GROESSE;
      umrechnen = true;
      if (vonStringar) *vonStringar = true;
      i = von;
      laenge = bis;
    }
  }
  long zahl = -1;
  for (; i <= laenge; i++) {
    char c = i < laenge ? text[i] : '\n';
    if (c >= '0' && c <= '9') {
      zahl = (zahl < 0 ? 0 : zahl * 10) + (c - '0');
      if (zahl >= naegel) return Folge::UNGUELTIG;
    } else if (c == '\n' || c == '\r' || c == ' ' || c == '\t' || c == ',' || c == ';') {
      if (zahl >= 0) {
        if (umrechnen) zahl = modN(-(int)zahl, naegel);
        if (!ziel.empty() && ziel.back() == zahl) return Folge::UNGUELTIG;
        ziel.push_back(zahl);
        zahl = -1;
      }
    } else {
      return Folge::UNGUELTIG;
    }
  }
  return ziel.size() >= 2 && ziel.size() <= 10001 ? Folge::GUT : Folge::UNGUELTIG;
}

// Zählt wie der Generator: jede Linie, die an einem Nagel ankommt.
struct Belegung {
  int nagel;
  int faeden;
};

inline Belegung vollsterNagel(const std::vector<uint16_t> &folge, int naegel) {
  std::vector<int> anzahl(naegel, 0);
  Belegung b = {0, 0};
  for (size_t i = 1; i < folge.size(); i++)
    if (++anzahl[folge[i]] > b.faeden) b = {folge[i], anzahl[folge[i]]};
  return b;
}

// Kontrollpause nach jeweils "alle" Linien, aber nicht sofort nach dem Weitermachen.
inline bool kontrolleFaellig(int linie, int gestartetBei, int alle) {
  return alle > 0 && linie > gestartetBei && linie % alle == 0;
}
