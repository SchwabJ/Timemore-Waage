# Einrichten und bedienen

## Ins WLAN bringen

<img src="../bilder/seite_wlan.png" alt="WLAN auswählen" width="300">

1. USB-Netzteil an den ESP. [Mit Akku](../../waagen/tes005/LIESMICH.md#strom-netzteil-oder-akku) entfällt das, bei der [Nano](../../waagen/nano/LIESMICH.md) an die Buchse der Waage.
2. Am Handy das WLAN **`Waage-XXXX`** wählen. Kennwort: **`kaffeewaage`**
3. Die Seite öffnet sich von selbst, sonst `http://192.168.4.1`.
4. Dein Netz antippen, Kennwort eingeben, **Verbinden**.
5. Das Handy zurück ins Heimnetz, dann `http://waage.local` öffnen, bei der Nano `http://waage-nano.local`.

- **Nur 2,4 GHz.** Reine 5-GHz-Netze sieht der ESP32-C3 nicht.
- **WLAN weg?** Nach 3 Minuten öffnet die Waage wieder ihr eigenes Netz. Sie versucht es daneben weiter mit deinem.
- **Das Kennwort `kaffeewaage` ist öffentlich,** es steht im Quelltext. Wer in Funkweite ist, kann dann auf die Seite. Willst du ein eigenes, ändere es vor dem Bauen in `waage_wlan.ino` oder `waage_nano.ino` in der Funktion `einrichtungAn`, mindestens 8 Zeichen.
- **Dein WLAN-Kennwort geht dabei unverschlüsselt über dieses Netz.** Richte die Waage nur ein, wo du deiner Umgebung traust.

## Die Seite

<img src="../bilder/seite_wiegen.png" alt="Gewicht und Kurve" width="300"> <img src="../bilder/seite_aus.png" alt="Waage aus" width="300">

| | |
|---|---|
| **Tarieren** | setzt die Waage auf null, wie die Taste |
| **Einschalten** | nach etwa 3 Sekunden kommt das erste Gewicht, bei der Nano nach 1,4. Die Waage bleibt dann an, bis du sie ausschaltest |
| **Ausschalten** | drückt die Taste lang, 2,5 bis 3 Sekunden |
| **Kurve** | die letzten 60 Sekunden |

Die Tasten an der Waage gehen weiter wie gewohnt. Schaltest du sie dort aus, bleibt sie aus.

**Von selbst aus:** Etwa 3 Minuten nach der letzten Gewichtsänderung schaltet sich die Waage ab, das ist ihre eigene Software. Hast du sie über die Seite oder die Rocket eingeschaltet, geht sie gleich wieder an. Mit „Strom sparen“ bleibt sie aus. Bei der Nano ist diese Zeit noch nicht gemessen.

## Einstellungen

<img src="../bilder/seite_wlan_verbunden.png" alt="WLAN mit Empfang" width="260"> <img src="../bilder/seite_name.png" alt="Name ändern" width="260"> <img src="../bilder/seite_software.png" alt="Software und Update" width="260">

| | |
|---|---|
| **WLAN** | Empfang ansehen, Netz wechseln oder vergessen |
| **Name** | bis 24 Zeichen, Umlaute zählen doppelt. Daraus wird auch die Adresse: „Waage Küche“ heißt `waage-kueche.local`. Die Waage startet danach neu |
| **Strom sparen** | nur große Waage, ab Werk aus, siehe unten. Die Waage startet danach neu |
| **Software** | Fassung ansehen, [Update](software.md#updates-über-wlan). Bei der Nano auch „Maschine koppeln“ und „Von der Maschine lösen“ |

### Strom sparen

Gedacht für die große Waage mit Akku. **Ist sie aus, schläft der ESP zwischendurch und bleibt im WLAN.** Seite und Rocket erreichen sie weiter und können sie einschalten, das erste Gewicht kommt nach 2,2 bis 2,8 Sekunden.

- Bluetooth ist dann aus.
- Nach 3 Minuten ohne Gewichtsänderung geht sie aus und bleibt aus.
- Befehle an die ausgeschaltete Waage brauchen etwas länger.
- Startet sie im Schlaf dreimal unerwartet neu, schaltet sich „Strom sparen“ ab. Die Seite zeigt dann „Aus nach Fehler“.
- **Offen:** Wie viel länger der Akku hält, ist nicht gemessen. Einschalten an der Taste aus dem Schlaf ist noch nicht geprüft.

## Kalibrieren

**Am ESP gibt es nichts zu kalibrieren.** Er übernimmt genau die Ziffern der Anzeige. Zeigt sie richtig an, stimmt auch der Wert im WLAN.

Zum Prüfen etwas mit bekanntem Gewicht auflegen und Anzeige und Seite vergleichen.

**Offen:** Wie man die Waage selbst neu kalibriert, ist hier nicht belegt. Weißt du es? [Schreib ein Issue.](https://github.com/SchwabJ/Timemore-Waage/issues)

## Mit der Rocket R58 verbinden

Nötig sind ESP ab 0.4.0 und Hauptplatine ab 1.16.

### Große Waage über WLAN

1. Waage und Maschine im selben WLAN.
2. In der App der Rocket: **Einstellungen › An der Maschine › Waage › Waage suchen**.
3. Die gefundene antippen.
4. Im Rezept unter „Ende“ **Gewicht** oder **Brew Ratio** wählen.

### Nano über Direktfunk

Nötig ist ESP ab 0.4.8. Die Nano funkt ohne Router direkt zur Maschine (ESP-NOW), in Erprobung.

1. Nano in die Nähe der Maschine stellen und einstecken.
2. In der App der Rocket: **Waage suchen**, dann den Eintrag **Direktfunk** antippen.
3. Taucht sie nicht auf: auf der Seite der Nano **Software › Maschine koppeln**. Sie verlässt für 60 Sekunden das WLAN und sucht die Maschine auf allen Kanälen. In dieser Zeit an der Rocket noch einmal suchen.

Danach findet sie die Maschine von selbst wieder, auch nach dem Ausstecken. Das WLAN der Nano ruht, solange sie wiegt.

### Brew Ratio mit zwei Waagen

Ab ESP 0.4.14: Eine Waage steht unter der Tasse, eine zweite wiegt vorher das Kaffeemehl. Aus 18,5 g bei 1 : 2 werden 37 g Ziel. **Die zweite Waage braucht WLAN,** hier also: Nano unter die Tasse, die große fürs Kaffeemehl. Beide waren schon gleichzeitig verbunden, ein echter Bezug damit steht noch aus.

Alles Weitere steht in der [Bedienung der Rocket](https://github.com/SchwabJ/Rocket-R58/blob/main/docs/anleitung/bedienung.md#waage).
