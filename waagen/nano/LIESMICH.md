# Die kleine Waage: Timemore Black Mirror Nano (TES010)

Vom Aufschrauben bis zum ersten Gewicht an der Maschine. Erprobt an **einer** Waage (Platine KP-CH-00233 REV A). Sieht deine anders aus: anhalten.

> [!CAUTION]
> Du baust auf eigene Gefahr, die Garantie kann entfallen: [Haftungsausschluss](../../HAFTUNG.md).

## Was hier anders ist als bei der großen

| | [Große, TES005](../tes005/LIESMICH.md) | Nano, TES010 |
|---|---|---|
| **Weg zur Rocket** | WLAN | **Direktfunk** ohne Router (ESP-NOW), WLAN daneben |
| **Gewichte** | etwa 4 je Sekunde | etwa 9 je Sekunde |
| **Strom** | USB-Buchse des ESP | USB-Buchse der Waage |
| **Software** | `firmware/waage_wlan` | `firmware/waage_nano` |

**Warum Direktfunk?** Das Metallgehäuse schwächt den Funk. Zugeschraubt kam das WLAN nur noch mit −84 bis −88 dBm an, zu wenig für den Weg zum Router.

## 1. Bereitlegen

| Teil | Wofür |
|---|---|
| ESP32-C3 SuperMini | liest mit und funkt |
| 7 dünne Litzen | siehe Schaltbild |
| Lötkolben mit feiner Spitze, Lupe | die Beine von U4 liegen eng |
| Multimeter | Durchgang und Gleichspannung |

## 2. Erst den ESP bespielen

Solange er noch allein am Rechner hängt: [Software bauen und aufspielen](../../docs/anleitung/software.md), Fassung **Nano**. Dann am Handy nachsehen, ob sein WLAN `Waage-XXXX` erscheint.

**Kein WLAN zu sehen? Diesen ESP nicht einbauen.** Später kommt Software nur noch über WLAN hinein, solange du die Waage nicht aufschraubst.

## 3. Akku raus, L1 raus

1. USB ab, Waage aus, Gehäuse öffnen.
2. Akku am Stecker VBAT abziehen und **ausbauen**. Er bleibt draußen: Nach dem Umbau liegen rund 5 V an seinem Anschluss (Li+). In sein Fach kommt der ESP.
3. **L1 auslöten**, das kleine Bauteil neben der USB-Buchse. Damit bekommt der Lader keinen Strom mehr.
4. Prüfen: USB an die Waage, Schwarz auf die Fläche GND.

| Messpunkt | Richtig |
|---|---|
| L1, Pad auf der Seite der USB-Buchse | rund 5 V |
| L1, das andere Pad | 0 V |

Danach USB wieder ab.

## 4. Sieben Litzen

![Schaltbild](../../docs/bilder/tes010/schaltbild.svg)

| An der Waage | Aufgabe | Am ESP (Aufdruck) |
|---|---|---|
| Fläche GND | Masse | **G** |
| L1, Pad an der USB-Buchse | 5 V von der Buchse zum ESP | **5V** |
| Fläche Li+ | 5 V weiter in die Waage | **5V** |
| U4 Bein 6 | Daten der Anzeige | **4** (GPIO 4) |
| U4 Bein 7 | Takt der Anzeige | **3** (GPIO 3) |
| U4 Bein 8 | Freigabe der Anzeige | **2** (GPIO 2) |
| Tara-Taste, rote Litze | Tarieren, Ein und Aus | **5** (GPIO 5) |

![Lötpunkte](../../docs/bilder/tes010/loetpunkte.svg)

**Die Tara-Litze findest du mit dem Multimeter,** nicht nach der Farbe: Waage an, Schwarz auf GND. Die richtige Leitung hat 3,3 V und fällt auf 0 V, solange du Tara berührst. So liegt sie an der erprobten Waage: offenes Gehäuse, Anzeige oben, USB-Buchse rechts. Die Tara-Taste ist die kleine Platine **rechts** neben der Anzeige. Ihre Litzen enden oben rechts auf der Hauptplatine auf drei Lötpunkten untereinander: gelb, **rot**, schwarz. Deine Litze kommt auf den mittleren Punkt zur roten dazu, die rote bleibt angeschlossen.

![Die umgebaute Nano von innen: links unten der ESP, rechts die Hauptplatine der Waage](../../docs/bilder/tes010/innen.jpg)

*So sieht die erprobte Waage fertig verdrahtet aus. Die grüne Litze ganz links ist die Tara-Litze: vom ESP (5) oben herum zum mittleren Lötpunkt. Richte dich nach Aufdruck und Tabelle, nicht nach den Farben der Litzen: Orange und Grün kommen mehrfach vor.*

**Stolperstellen:**

- **5 und 5V liegen am ESP gegenüber.** Die Tara-Litze an 5V zerstört womöglich die Taste.
- **Kein Kleber und keine Litze auf die Antenne** des ESP, das Metallgehäuse schluckt schon genug.

## 5. Prüfen, noch ohne Strom

| Durchgang zwischen | Richtig |
|---|---|
| U4 Bein 5 und Fläche GND | piept, dann stimmt die Zählung |
| Bein 6, 7 und 8 untereinander | still |
| Bein 6, 7, 8 gegen GND | still |
| ESP **5V** und **G** | kein Dauerton |

## 6. Einschalten

1. USB-Netzteil an die **Buchse der Waage**.
2. **Schiebeschalter auf „an“ und dort lassen.** Ab jetzt schaltet der ESP über die Tara-Taste.
3. [Ins WLAN bringen](../../docs/anleitung/einrichten.md), am besten neben dem Router.
4. Auf der Seite Tarieren, Ausschalten und Einschalten ausprobieren.
5. [Mit der Rocket koppeln](../../docs/anleitung/einrichten.md#nano-über-direktfunk), dann erst zuschrauben und am Platz noch einmal prüfen.

## Was geprüft ist

| | |
|---|---|
| **Fassung 1.18n3** | Tara nach 1,3 s auf null, Einschalten bis zum ersten Gewicht 1,4 s, Ausschalten nach 2,7 s Druck |
| **Direktfunk** | an der Rocket knapp 3 Minuten ohne Lücke, zusammen mit der großen Waage, unbelastet bei 0 g |
| **Noch offen** | Werte ab 100 g (einmal 144,9 g gesehen, nicht gezielt geprüft), Überlast, Selbstabschaltung der Nano, der Dauertest über 5 Minuten, die 5 V an Li+ auf lange Sicht |

## Wenn etwas nicht klappt

| Was du siehst | Woran es liegen kann |
|---|---|
| Waage ganz dunkel | Schiebeschalter auf „aus“, oder eine der beiden Litzen an 5V fehlt |
| Seite zeigt „Aus“, die Waage ist aber an | Daten, Takt oder Freigabe hat keinen Kontakt oder ist vertauscht |
| Gewicht da, aber Tarieren wirkt nicht | falsche Litze an GPIO 5, noch einmal messen |
| Aus dem WLAN verschwunden | Zugeschraubt reicht der Empfang oft nicht. An der Rocket läuft sie über Direktfunk weiter |
