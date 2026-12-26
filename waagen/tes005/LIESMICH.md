# Die große Waage: Timemore Black Mirror Basic (TES005)

Vom Aufschrauben bis zum ersten Gewicht im Browser. Erprobt an **einer** Waage, sie läuft ohne Akku am USB des ESP. Sieht deine Platine anders aus: anhalten.

> [!CAUTION]
> Du baust auf eigene Gefahr, die Garantie kann entfallen: [Haftungsausschluss](../../HAFTUNG.md).

## 1. Bereitlegen

| Teil | Wofür |
|---|---|
| ESP32-C3 SuperMini | liest mit und funkt |
| 5 dünne Litzen | siehe Schaltbild |
| USB-Netzteil 5 V mit USB-C-Kabel | versorgt ESP **und** Waage |
| Lötkolben mit feiner Spitze, Lupe | die Beine von U10 liegen eng |
| Multimeter mit Durchgangsprüfer | Prüfung vor dem ersten Strom |

## 2. Erst den ESP vorbereiten

Solange er noch allein am Rechner hängt: [Software bauen und aufspielen](../../docs/anleitung/software.md). Dann am Handy nachsehen, ob sein WLAN `Waage-XXXX` erscheint.

**Kein WLAN zu sehen? Diesen ESP nicht einbauen.** Beim ersten Umbau fiel der Funk des ESP aus, USB ging noch.

## 3. Öffnen

1. USB ab, Waage ausschalten.
2. Gehäuse öffnen. **Offen:** Zahl und Ort der Gehäuseschrauben sind noch nicht dokumentiert.
3. Akku an J4 abstecken und ausbauen. J1 (Wägezelle) und J3 (USB der Waage) bleiben, wie sie sind.

## 4. Fünf Litzen

![Schaltbild](../../docs/bilder/tes005/schaltbild.svg)

| An der Waage | Aufgabe | Am ESP (Aufdruck) |
|---|---|---|
| J2 Loch 1 | Masse | **G** |
| J2 Loch 4 | 5 V vom ESP in die Waage | **5V** |
| U10 Bein 7 | Takt der Anzeige, 3,3 V | **3** (GPIO 3) |
| U10 Bein 8 | Freigabe der Anzeige, 3,3 V | **2** (GPIO 2) |
| Stift der Feder neben C11 | rechte Taste | **10** (GPIO 10) |

![Lötpunkte](../../docs/bilder/tes005/loetpunkte.svg)

**Stolperstellen:**

- **Kein Kleber und keine Litze auf die Antenne** des ESP (am erprobten Board das kleine rote Bauteil mit der Aufschrift „C3“).
- **Neben der 10 liegt die 9.** Berühren sie sich, startet der ESP womöglich im Lademodus.
- **Eine Reihe daneben gelötet** heißt: kein Gewicht. Zähl am ESP nach dem Aufdruck, nicht nach der Lage.
- **J2 Loch 2 und 3 bleiben frei,** dort kommt kein Gewicht.
- **Die Datenleitung der Anzeige fehlt mit Absicht.** [Sie wird nicht gebraucht.](../../docs/schnittstelle.md#so-liest-sie-die-anzeige-mit)

<details>
<summary>GPIO 2 ist beim ESP32-C3 besonders</summary>

<br>

Er wird beim Start mit ausgewertet. Auf der erprobten Waage startete der ESP damit sechs von sechs Mal. Startet deiner nicht, leg die Freigabe auf einen anderen freien Pin und trag ihn in [`modell.h`](../../firmware/waage_wlan/modell.h) bei `STB` ein. Mit dieser Fassung ist das nicht erprobt.

</details>

## 5. Prüfen, noch ohne Strom

| Durchgang zwischen | Richtig |
|---|---|
| U10 Bein 7 und Bein 8 | still |
| Bein 7 und Bein 6, Bein 8 und Bein 9 | still |
| ESP **5V** und **G** | kein Dauerton |
| ESP **10** und **9** | still |
| ESP **G** und J2 Loch 1 | piept |

## 6. Einschalten

1. USB-Netzteil an die **Buchse des ESP**. Er versorgt die Waage mit, ihre eigene Buchse bleibt frei.
2. [Ins WLAN bringen](../../docs/anleitung/einrichten.md).
3. „Einschalten“ antippen. Nach etwa 3 Sekunden steht das Gewicht auf der Seite.
4. Etwas auflegen: Anzeige und Seite zeigen dasselbe.
5. Erst jetzt den ESP befestigen und das Gehäuse schließen. **Offen:** der beste Platz im Gehäuse. Danach den Empfang noch einmal ansehen.

## Wenn etwas nicht klappt

| Was du siehst | Woran es liegen kann |
|---|---|
| Seite zeigt „Aus“, die Waage ist aber an | Takt oder Freigabe hat keinen Kontakt oder sitzt am falschen Pin |
| Gewicht springt oder fehlt oft | Die Zeiten deiner Waage weichen ab, siehe [So liest sie mit](../../docs/schnittstelle.md#so-liest-sie-die-anzeige-mit) |
| Gewicht da, aber Tarieren und Ein wirken nicht | Litze der Taste sitzt nicht am Stift der Feder |
| Kein WLAN `Waage-XXXX` | Er ist schon in deinem WLAN, oder der Funk ist defekt |
| Empfang schwach | Metall oder Litzen an der Antenne. Die Seite zeigt den Wert unter „WLAN“ |
