# DUB-IY Kurzanleitung

25.12.2026 · Firmware 1.2.2
<p align="right"><a href="../en">[Englische Version]</a></p>

Die Dubsirene DUB-IY ist ein elektronischer Soundgenerator für Dub- und Reggae-Musik. Sie erzeugt modulierte, sirenenartige Töne und Effekte, die rhythmisch oder improvisiert über einen Track gelegt werden können.

## Übersicht

<img src="../svg/DUB-IY_front_schematic.svg" style="width:100%"/>

| Bedienelement | Kurz drücken | Halten |
|---|---|---|
| **S1** Wave | Wellenform wählen | |
| **S2** LFO | LFO1 → LFO2 → Oszillator | mit F1–F4: Spezialfunktionen |
| **S3** Shift | Shift Mode ein/aus | mit F1–F4: Speicherbank wählen |
| **S4** Save | | mit F1–F4: Sound speichern |
| **F1–F4** Fire | Sound abspielen | |

„Halten“ bedeutet bei S2 und S3 mindestens eine halbe Sekunde.

## Sounds abspielen

**Firebutton 1–4 (F1–F4):** Der Sound spielt, solange die Taste gedrückt ist.

**Sound halten:** Halte einen Firebutton und drücke dazu einen anderen. Der Sound läuft weiter, auch wenn Du loslässt. Ein einzelner Druck auf einen Firebutton beendet das Halten: Der Ton stoppt beim Loslassen.

**Bank wählen (S3 halten + F1–F4):** Danach lädt der nächste Druck auf einen Firebutton den Sound aus der neuen Bank.

| Bank | Speicherplätze |
|---|---|
| 1 | 1–4 |
| 2 | 5–8 |
| 3 | 9–12 |
| 4 | 13–16 |

**Speichern (S4 halten + F1–F4):** Der aktuelle Sound wird auf den gewählten Platz der aktiven Bank geschrieben. Ein dort vorhandener Sound wird überschrieben.

**Änderungen verwerfen:** Ein Sound wird erst neu geladen, wenn Du einen anderen Firebutton oder eine andere Bank wählst. Ungespeicherte Änderungen bleiben bis dahin erhalten.

**Nach dem Einschalten** ist Speicherplatz 1 geladen. Die LED des zuletzt benutzten Firebuttons blinkt immer wieder kurz. So siehst Du vor dem Speichern, welchen Sound Du gerade bearbeitest.

## Sound Edit

Mit **S2** wählst Du, was Du bearbeitest. Die LFO-LED zeigt die Auswahl:

| Auswahl | LFO-LED |
|---|---|
| LFO1 | grün, im Takt von LFO1 |
| LFO2 | rot, im Takt von LFO2 |
| Oszillator | beide Farben dauerhaft |

| Regler | LFO1 / LFO2 | Oszillator |
|---|---|---|
| **P1** Tune | Tonhöhe (35 Hz – 8 kHz) | Tonhöhe |
| **P2** Speed | Geschwindigkeit des LFO | Duty-Cycle (nur Rechteck) |
| **P3** Mod | Modulationsstärke des LFO | ohne Funktion |

LFO1 läuft von 0,5 bis 50 Hz, LFO2 von 0,1 bis 20 Hz.

> [!NOTE]
> Ein Regler wirkt erst, wenn Du ihn drehst. Beim Umschalten oder Laden bleiben die bisherigen Werte erhalten.

## Wellenformen

**S1 (Wave)** wählt Rechteck <img src="../svg/rect.svg"/>, Dreieck <img src="../svg/tri.svg"/> oder Sägezahn <img src="../svg/saw.svg"/> für das, was mit S2 ausgewählt ist. Drei LEDs zeigen die Wahl, und das Display blendet sie kurz groß ein.

### Oszillator (der hörbare Ton)

Beim Rechteck stellst Du mit **P2** die Pulsbreite von 50 % bis 5 % ein. Je kleiner der Wert, desto „dünner“ klingt der Ton.

<img src="../png/square_duty50-10.png" style="width:50%"/>

_Beispiel: Rechtecksignal mit Pulsbreite 50 % bis 10 %_

### LFOs (die Modulation)

**P3** bestimmt Stärke und Richtung der Modulation. In der Mittelstellung (0) hat der LFO keinen Einfluss.

<img src="../png/saw_pos_simple.png" style="width:50%"/><img src="../svg/modulation_pos.svg" style="width:10%"/>
<img src="../png/saw_neg_simple.png" style="width:50%"/><img src="../svg/modulation_neg.svg" style="width:10%"/>

_Positive und negative Modulationsstärke bei einer Sägezahnwelle_

LFO1 hat beim Rechteck eine Besonderheit:

- Positiver Wert: 2 Töne <img src="../svg/rect.svg"/>
- Negativer Wert: 3 Töne <img src="../svg/doublerect.svg"/>
- Linker Anschlag: unterbrochener Ton <img src="../svg/rect_int.svg"/>

## Shift Mode (Hüllkurve)

**S3 kurz drücken** schaltet den Shift Mode ein und aus. Die Shift-LED leuchtet, solange er aktiv ist.

Die Hüllkurve verändert nach jedem Abfeuern die Geschwindigkeit **beider LFOs**.

| Regler | Funktion |
|---|---|
| **P1** Tune | Tonhöhe, wie im normalen Modus |
| **P2** Speed | Dauer der Hüllkurve, 5 s (links) bis 0,5 s (rechts) |
| **P3** Mod | Stärke und Richtung der Hüllkurve |

- Negativer Wert: langsam → schnell
- Positiver Wert: schnell → langsam

<img src="../png/saw_timing_envelope.png" style="width:50%"/>

_Ein Sägezahn-LFO unter dem Einfluss der Hüllkurve_

S1 ändert im Shift Mode die Wellenform von LFO1. War vorher der Oszillator gewählt, hat S1 hier keine Wirkung.

## Spezialfunktionen

**S2 halten + F1–F4** schaltet eine Funktion ein oder aus. Display und Fire-LEDs zeigen den Zustand. Die Einstellungen werden mit dem Sound gespeichert.

| Taste | Anzeige | Wirkung |
|---|---|---|
| F1 | LFO2 Restart | LFO2 startet bei jedem Abfeuern von vorn |
| F2 | LFO2 Sync | LFO2 läuft auf einem ganzzahligen Vielfachen der Geschwindigkeit von LFO1 und startet mit ihm |
| F3 | LFO1 Amp x2 | verdoppelt die Modulationsstärke von LFO1 |
| F4 | no function | unbenutzt |

Ist weder F1 noch F2 aktiv, läuft LFO2 frei weiter und steht beim Abfeuern an einer zufälligen Stelle.

## Panik-Funktion

**S3 + S4 gleichzeitig halten** setzt die Modulationsstärke von LFO2 und der Hüllkurve auf 0 und kehrt zu LFO1 zurück. So wird ein zu komplex gewordener Sound wieder einfacher.

## Display

- **Oben links:** Balken für die aktuelle Tonfrequenz, der Strich markiert die Basisfrequenz
- **Oben Mitte:** aktiver Speicherplatz (1–16)
- **Oben rechts:** Basisfrequenz in Hz
- **Mitte:** Vorschau der Modulation; im Shift Mode mit Hüllkurve und deren Dauer
- **Unten:** Wellenformen von LFO1 (1), LFO2 (2) und Oszillator (O); die bearbeitete ist invertiert

## Echo / Delay / Mastervolume

**Delay (E1):** Verzögerungszeit des Echos, von kurz nach lang

**Feedback (E2):** Stärke, mit der das Echo dem Ausgangssignal zugemischt und zurückgekoppelt wird. Bei maximalem Wert läuft das Echo endlos.

**Vol (E3):** Master-Ausgangslautstärke

> [!IMPORTANT]
> E1 bis E3 sind nicht speicherbar.

## Sounds sichern und übertragen (USB)

Über einen seriellen Monitor (38400 Baud, Zeilenende `\n`):

| Befehl | Wirkung |
|---|---|
| `receiveDump` | alle 16 Sounds als JSON ausgeben |
| `receive_3` | Sound von Platz 3 ausgeben |
| `load_dump({"dump":{…}})` | gesicherte Sounds zurückschreiben |
| `load(3:{…})` | einen Sound auf Platz 3 schreiben |

---

> [!NOTE]
> Wir behalten uns vor, die Funktionalität bei Bedarf zu verbessern oder anzupassen.

Kontakt
dub-iy (at) sdrum.elementfx.com
