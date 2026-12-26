"""Berechnet aus einem Foto die Nagelfolge für ein rundes Fadenbild.

Beispiel:
    python stringart.py foto.jpg --groesse 32

Ergebnis im Ordner "ausgabe":
    <name>_vorschau.png   so sieht das fertige Bild ungefähr aus
    <name>_folge.txt      Nagelnummern, eine pro Zeile (für die Maschine),
                          davor die Nagelzahl, damit Bild und Maschine zusammenpassen

Nagel 0 liegt rechts (3 Uhr), gezählt wird gegen den Uhrzeigersinn.
"""
import argparse
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageOps


# So hoch dürfen die Fäden am Nagel liegen, damit die angehobene Nadel (6 mm
# über der unteren Stellung) nicht in ihnen hängenbleibt.
STAPEL_MM = 5.0


# Bildgrößen der Maschine: Nagelkreis in cm -> Nägel. Der Nagelabstand bleibt fast gleich.
GROESSEN = {"50": 256, "40": 200, "32": 160, "25.6": 128}


def lade_bild(pfad, px, zoom=1.0, mitte=(0.5, 0.5)):
    """Quadratisch zuschneiden, Kontrast strecken; Rückgabe: Dunkelheit 0..1."""
    bild = ImageOps.exif_transpose(Image.open(pfad))
    if bild.mode in ("RGBA", "LA", "P"):
        bild = bild.convert("RGBA")
        weiss = Image.new("RGBA", bild.size, "white")
        bild = Image.alpha_composite(weiss, bild)
    seite = min(bild.size) / zoom
    links = min(max(mitte[0] * bild.width - seite / 2, 0), bild.width - seite)
    oben = min(max(mitte[1] * bild.height - seite / 2, 0), bild.height - seite)
    bild = bild.convert("L").resize((px, px), Image.LANCZOS,
                                    box=(links, oben, links + seite, oben + seite))
    bild = ImageOps.autocontrast(bild, cutoff=1)
    return 1.0 - np.asarray(bild, dtype=np.float32) / 255.0


def nagel_positionen(anzahl, px):
    winkel = 2 * np.pi * np.arange(anzahl) / anzahl
    r = (px - 1) / 2
    return np.stack([r + r * np.cos(winkel), r - r * np.sin(winkel)], axis=1)


def linien_pixel(pos, px, min_abstand):
    """Für jedes erlaubte Nagelpaar die Pixelindizes der Verbindungslinie."""
    n = len(pos)
    linien = {}
    for a in range(n):
        for b in range(a + 1, n):
            if min(b - a, n - b + a) < min_abstand:
                continue
            schritte = int(np.hypot(*(pos[b] - pos[a]))) + 1
            punkte = np.rint(np.linspace(pos[a], pos[b], schritte)).astype(np.int32)
            linien[a, b] = punkte[:, 1] * px + punkte[:, 0]
    return linien


def berechne_folge(ziel, naegel, max_linien, deckung, min_abstand, max_lagen,
                   ueberzug=0.6):
    """Greedy: immer die Linie, die den Fehler zum Zielbild am stärksten senkt.

    ueberzug < 1 bestraft zu dunkle Stellen milder; das bringt mehr Details.
    """
    px = ziel.shape[0]
    pos = nagel_positionen(naegel, px)
    linien = linien_pixel(pos, px, min_abstand)

    # Pro Startnagel alle Linien hintereinander, damit numpy sie zusammen bewertet.
    tabelle = []
    for a in range(naegel):
        ziele = [b for b in range(naegel) if (min(a, b), max(a, b)) in linien]
        stuecke = [linien[min(a, b), max(a, b)] for b in ziele]
        laengen = np.array([len(s) for s in stuecke])
        starts = np.concatenate([[0], np.cumsum(laengen)[:-1]])
        tabelle.append((np.array(ziele), np.concatenate(stuecke), starts, laengen))

    # Fäden überlappen zufällig: Dunkelheit = 1 - exp(-Summe der Deckungen).
    rest = -np.log(1 - np.minimum(ziel, 0.85)).ravel()
    folge, letzte = [0], []
    lagen = np.zeros(naegel, dtype=int)
    for _ in range(max_linien):
        a = folge[-1]
        ziele, index, starts, laengen = tabelle[a]
        # Senkung des quadratischen Fehlers je Pixel: r^2 - (r-d)^2 = d*(2r-d)
        nutzen = 2 * rest[index] - deckung
        nutzen = np.where(nutzen < 0, nutzen * ueberzug, nutzen)
        gewinn = np.add.reduceat(nutzen, starts) / laengen
        gewinn[np.isin(ziele, letzte)] = -np.inf  # nicht gleich wieder zurück
        gewinn[lagen[ziele] >= max_lagen] = -np.inf  # Fadenstapel am Nagel ist voll
        beste = int(np.argmax(gewinn))
        if gewinn[beste] <= 0:
            break  # jede weitere Linie würde das Bild verschlechtern
        b = int(ziele[beste])
        rest[linien[min(a, b), max(a, b)]] -= deckung
        folge.append(b)
        lagen[b] += 1
        letzte = (letzte + [a])[-10:]
    return folge


def zeichne_vorschau(folge, naegel, durchmesser_mm, faden_mm, px=1200):
    """Fäden mit echter Dicke zeichnen (vierfach vergrößert, dann verkleinert)."""
    gross = px * 4
    pos = nagel_positionen(naegel, gross)
    breite = max(1, round(faden_mm / durchmesser_mm * gross))
    bild = Image.new("L", (gross, gross), 255)
    stift = ImageDraw.Draw(bild)
    for a, b in zip(folge, folge[1:]):
        stift.line([tuple(pos[a]), tuple(pos[b])], fill=0, width=breite)
    return bild.resize((px, px), Image.BOX)


def main():
    p = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("bild", type=Path)
    p.add_argument("--groesse", choices=GROESSEN, default="32",
                   type=lambda t: t.replace(",", "."), help="Nagelkreis in cm")
    p.add_argument("--naegel", type=int, help="nur für eigene Aufbauten")
    p.add_argument("--linien", type=int,
                   help="Höchstzahl der Fäden (sonst passend zur Größe, 3000 bei 32 cm)")
    p.add_argument("--durchmesser", type=float,
                   help="Nagelkreis in mm, nur für eigene Aufbauten")
    p.add_argument("--faden", type=float, default=0.2,
                   help="Fadendicke in mm (Nähgarn Nr. 120: etwa 0,2)")
    p.add_argument("--min-abstand", type=int,
                   help="so viele Nägel muss eine Linie mindestens überspringen (sonst passend zur Größe)")
    p.add_argument("--zoom", type=float, default=1.0,
                   help="Ausschnitt vergrößern; das Gesicht soll den Kreis füllen")
    p.add_argument("--mitte", type=float, nargs=2, default=(0.5, 0.5),
                   metavar=("X", "Y"), help="Mitte des Ausschnitts, 0 bis 1")
    p.add_argument("--ausgabe", type=Path, default=Path("ausgabe"))
    a = p.parse_args()
    a.naegel = a.naegel or GROESSEN[a.groesse]
    a.durchmesser = a.durchmesser or float(a.groesse) * 10
    if a.min_abstand is None:
        a.min_abstand = round(15 * a.naegel / 200)
    # Ein größeres Bild braucht für dieselbe Schwärze mehr Fäden.
    a.linien = a.linien or max(3000, round(7.5 * a.durchmesser))
    if a.zoom < 1:
        p.error("--zoom muss mindestens 1 sein")
    if a.naegel < 2 * a.min_abstand + 12:
        p.error("zu wenige Nägel für diesen Mindestabstand")

    # Rechenraster: höchstens 1 mm je Pixel.
    px = max(400, round(a.durchmesser))
    ziel = lade_bild(a.bild, px, a.zoom, a.mitte)
    y, x = np.mgrid[:px, :px]
    r = (px - 1) / 2
    ziel[(x - r) ** 2 + (y - r) ** 2 > r ** 2] = 0

    # Ein Faden deckt in einem Pixel nur den Anteil Fadendicke / Pixelgröße ab.
    deckung = min(1.0, a.faden / (a.durchmesser / px))
    folge = berechne_folge(ziel, a.naegel, a.linien, deckung, a.min_abstand,
                            max_lagen=int(STAPEL_MM / a.faden))

    a.ausgabe.mkdir(parents=True, exist_ok=True)
    datei = a.ausgabe / f"{a.bild.stem}_folge.txt"
    datei.write_text(f"N{a.naegel}\n" + "\n".join(map(str, folge)) + "\n", encoding="ascii")
    vorschau = a.ausgabe / f"{a.bild.stem}_vorschau.png"
    zeichne_vorschau(folge, a.naegel, a.durchmesser, a.faden).save(vorschau)

    pos = nagel_positionen(a.naegel, 2) - 0.5
    meter = sum(np.hypot(*(pos[i] - pos[j])) for i, j in zip(folge, folge[1:]))
    meter *= a.durchmesser / 1000
    print(f"{len(folge) - 1} Linien, etwa {meter:.0f} m Faden")
    print(f"Folge:    {datei}\nVorschau: {vorschau}")


if __name__ == "__main__":
    main()
