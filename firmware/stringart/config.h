// Alle Werte, die du beim Einrichten eventuell anpassen musst.
#pragma once

// Dein WLAN trägst du in wlan.h ein, nicht hier.

// Anschlüsse am ESP32-S3-DevKit. Diese Nummern sind bei allen S3-Modulen frei.
// Nicht nehmen: 0, 3, 45, 46 (Startverhalten), 19, 20 (USB), 26 bis 37 (Speicher),
// 38, 48 (LED auf dem Board), 43, 44 (serielle Schnittstelle).
constexpr int PIN_TELLER_STEP = 4;
constexpr int PIN_TELLER_DIR = 5;
constexpr int PIN_ENABLE = 15;  // LOW = Motor an
constexpr int PIN_SERVO = 16;

// Startwerte. Dreht oder schwenkt etwas falsch herum, stellst du das auf der Webseite um,
// die Maschine merkt es sich. Hier musst du nichts ändern.
constexpr bool TELLER_DIR_VOR = true;       // Pegel für: Teller im Uhrzeigersinn
constexpr bool HEBEL_INNEN_POSITIV = true;  // größerer Servowinkel = Nadel zur Bildmitte

// Mechanik
constexpr int SCHRITTE_PRO_RUNDE = 25600;  // 200 * 16 * 8

// Bildgrößen: vier Lochpaare für den Turm, das vorderste für 50 cm.
// Die Nagelzahl muss durch 8 teilbar sein und SCHRITTE_PRO_RUNDE glatt teilen.
struct Groesse {
  const char *name;
  int naegel;
};
constexpr Groesse GROESSEN[] = {{"50 cm", 256}, {"40 cm", 200}, {"32 cm", 160}, {"25,6 cm", 128}};
constexpr int ANZAHL_GROESSEN = 4;
constexpr int GROESSE_AM_ANFANG = 2;  // 32 cm

// Der Teller fährt jede Stellung von derselben Seite an, damit das Zahnspiel
// immer gleich wirkt. Muss größer sein als das Spiel (1 Schritt = höchstens 0,06 mm am Nagel).
constexpr int TELLER_ANFAHRT = 24;

// Geschwindigkeit in Schritten/s, Beschleunigung in Schritten/s².
// Bewusst vorsichtig; erst erhöhen, wenn alles zuverlässig läuft.
constexpr float TELLER_V = 6000, TELLER_A = 25000;

// Kontrollpause: Ist sie auf der Webseite eingeschaltet, hält die Maschine alle so viele
// Linien an, damit du nach dem Faden sehen kannst. Ab Werk ist sie aus.
constexpr int KONTROLLE_ALLE = 200;

// So viele Fäden dürfen an einem Nagel liegen (5 mm Stapel bei 0,2-mm-Faden).
// Darüber warnt die Maschine beim Laden, denn die Nadel könnte hängen bleiben.
constexpr int MAX_FAEDEN_JE_NAGEL = 25;

// Nadelhebel am Servo, in Grad. 0 = Hebel senkrecht, Nadel außen und am tiefsten.
// Beim Schwenken nach innen steigt die Nadel über die liegenden Fäden.
// Die ersten zwei Werte stellst du auf der Webseite ein, sie bleiben gespeichert.
constexpr int HEBEL_SENKRECHT = 90;   // Servowinkel, bei dem der Hebel senkrecht steht
constexpr int HEBEL_INNEN = 22;       // so weit schwenkt er bei der ersten Linie nach innen
constexpr int HEBEL_INNEN_MIN = 18;
constexpr int HEBEL_INNEN_MAX = 32;   // weiter ist am Modell nicht geprüft
constexpr int HEBEL_ZUSATZ = 6;       // bis zur letzten Linie wächst der Winkel um so viel
constexpr float HEBEL_V = 200;        // Grad je Sekunde
constexpr float HEBEL_V_SANFT = 60;   // beim Einrichten
constexpr int HEBEL_RAMPE_MS = 80;    // so lange läuft er sanft an und bremst er sanft ab
constexpr int HEBEL_RUHE_MS = 80;     // danach kurz warten, bis nichts mehr nachschwingt
