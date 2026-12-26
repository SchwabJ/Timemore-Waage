# Einrichten und bedienen

## Ins WLAN bringen

<img src="../bilder/seite_wlan.png" alt="WLAN auswählen" width="300">

1. USB-Netzteil an den ESP.
2. Am Handy das WLAN **`Waage-XXXX`** wählen. Kennwort: **`kaffeewaage`**
3. Die Seite öffnet sich von selbst, sonst `http://192.168.4.1`.
4. Dein Netz antippen, Kennwort eingeben, **Verbinden**.
5. Das Handy zurück ins Heimnetz, dann `http://waage.local` öffnen.

- **Nur 2,4 GHz.** Reine 5-GHz-Netze sieht der ESP32-C3 nicht.
- **WLAN weg?** Nach 3 Minuten öffnet die Waage wieder ihr eigenes Netz. Sie versucht es daneben weiter mit deinem.
- **Das Kennwort `kaffeewaage` ist öffentlich,** es steht im Quelltext. Wer in Funkweite ist, kann dann auf die Seite. Willst du ein eigenes, ändere es vor dem Bauen in `waage_wlan.ino` in der Funktion `einrichtungAn`, mindestens 8 Zeichen.

## Die Seite

<img src="../bilder/seite_wiegen.png" alt="Gewicht und Kurve" width="300"> <img src="../bilder/seite_aus.png" alt="Waage aus" width="300">

| | |
|---|---|
| **Tarieren** | setzt die Waage auf null, wie die Taste |
| **Einschalten** | nach etwa 3 Sekunden kommt das erste Gewicht. Die Waage bleibt dann an, bis du sie ausschaltest |
| **Ausschalten** | drückt die Taste 2,5 Sekunden lang |
| **Kurve** | die letzten 60 Sekunden |

Die Tasten an der Waage gehen weiter wie gewohnt. Schaltest du sie dort aus, bleibt sie aus.

**Von selbst aus:** Etwa 3 Minuten nach der letzten Gewichtsänderung schaltet sich die Waage ab, das ist ihre eigene Software. Hast du sie über die Seite oder die Rocket eingeschaltet, geht sie gleich wieder an.

## Einstellungen

<img src="../bilder/seite_wlan_verbunden.png" alt="WLAN mit Empfang" width="260"> <img src="../bilder/seite_name.png" alt="Name ändern" width="260"> <img src="../bilder/seite_software.png" alt="Software und Update" width="260">

| | |
|---|---|
| **WLAN** | Empfang ansehen, Netz wechseln oder vergessen |
| **Name** | bis 24 Zeichen, Umlaute zählen doppelt. Daraus wird auch die Adresse: „Waage Küche“ heißt `waage-kueche.local`. Die Waage startet danach neu |
| **Software** | Fassung ansehen, [Update](software.md#updates-über-wlan) |

## Kalibrieren

**Am ESP gibt es nichts zu kalibrieren.** Er übernimmt genau die Ziffern der Anzeige. Zeigt sie richtig an, stimmt auch der Wert im WLAN.

Zum Prüfen etwas mit bekanntem Gewicht auflegen und Anzeige und Seite vergleichen.

**Offen:** Wie man die Waage selbst neu kalibriert, ist hier nicht belegt. Weißt du es? [Schreib ein Issue.](https://github.com/SchwabJ/Timemore-Waage/issues)

## Mit der Rocket R58 verbinden

Nötig sind ESP ab 0.4.0 und Hauptplatine ab 1.16.

1. Waage und Maschine im selben WLAN.
2. In der App der Rocket: **Einstellungen › An der Maschine › Waage › Waage suchen**.
3. Die gefundene antippen.
4. Im Rezept unter „Ende“ **Gewicht** wählen.

Alles Weitere steht in der [Bedienung der Rocket](https://github.com/SchwabJ/Rocket-R58/blob/main/docs/anleitung/bedienung.md#waage).
