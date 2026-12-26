<p align="center">
  <img src="docs/bilder/banner.png" alt="Gezeichnete Waage mit Timer und Gewicht, daneben ihre Seite am Handy" width="100%">
</p>

<h3 align="center">Deine Waage kennt das Gewicht. Jetzt sagt sie es auch weiter.</h3>

<p align="center">
  Ein kleiner ESP32 kommt in die Timemore-Waage, liest ihre Anzeige mit und schickt jedes Gewicht ins WLAN.<br>
  Die Waage wiegt weiter wie immer, ihre eigene Software bleibt unberührt.
</p>

<p align="center">
  <a href="https://schwabj.github.io/Timemore-Waage/demo/"><b>▶ Im Browser ausprobieren</b></a> &nbsp;·&nbsp;
  <a href="waagen/tes005/LIESMICH.md"><b>🔧 Selbst bauen</b></a> &nbsp;·&nbsp;
  <a href="CONTRIBUTING.md"><b>🙌 Mitmachen</b></a>
</p>

Kein Konto. Keine Cloud. Keine App aus dem Store. Alles läuft in der Waage.

## Fast wäre sie im Müll gelandet

Ich hätte die Waage beinahe weggeworfen. Dann sah ich den ESP32, und zack, war sie wieder wichtig: Meine Espressomaschine brauchte eine Waage mit Funk, und ich musste keine neue kaufen.

## Was sie danach kann

<img src="docs/bilder/zeig_rocket.png" alt="Bezug an der Rocket R58: Livekurve in der App, Glas mit Ziellinie am großen Display" width="100%">

**Brew by Weight an der Rocket R58.** Zusammen mit der [eigenen Software für die Rocket R58](https://github.com/SchwabJ/Rocket-R58) stoppt die Pumpe beim Zielgewicht von selbst. Die Waage geht mit dem Hebel an und nach dem Kaffee wieder aus. Tarieren musst du nichts.

<img src="docs/bilder/zeig_wlan.png" alt="WLAN einrichten auf der Seite der Waage" width="100%">

**Ohne App ins WLAN.** Die Waage öffnet ihr eigenes Netz, du tippst deins an, fertig. Danach findest du sie unter `waage.local`.

<img src="docs/bilder/zeig_updates.png" alt="Software und Name auf der Seite der Waage" width="100%">

**Updates ohne Aufschrauben.** Neue Software kommt über WLAN, direkt aus dem Browser.

**Und außerdem:** Gewicht live mit Kurve · Tarieren, Ein und Aus vom Handy · eigener Name für mehrere Waagen · offene [Schnittstelle](docs/schnittstelle.md) für eigene Projekte · bleibt auf Wunsch an, statt sich nach 3 Minuten abzuschalten.

## Welche Waage?

| | Modell | Stand |
|---|---|---|
| **Die große** | Timemore Black Mirror Basic, **TES005** | läuft, [zum Umbau](waagen/tes005/LIESMICH.md) |
| **Die kleine** | Timemore Black Mirror Nano, **TES010** | [folgt](waagen/nano/LIESMICH.md) |

Die Modellnummer steht auf dem Etikett. Andere Modelle sind innen anders gebaut.

## Bau sie dir selbst

<img src="docs/bilder/tes005/schaltbild.svg" alt="Schaltbild: fünf Leitungen zwischen Waage und ESP32-C3 SuperMini" width="100%">

Ein ESP32-C3 SuperMini, fünf Litzen, ein USB-Netzteil.

1. **Software bauen und aufspielen**, solange der ESP noch allein am Rechner hängt: [Software](docs/anleitung/software.md).
2. **Funk prüfen.** Erscheint sein WLAN am Handy? Erst dann einbauen.
3. **Fünf Litzen löten:** [Anschluss](waagen/tes005/LIESMICH.md).
4. **Ins WLAN bringen:** [Einrichten](docs/anleitung/einrichten.md).
5. **Mit der Rocket verbinden.** ☕

> [!CAUTION]
> **Nutzung auf eigene Gefahr. Mit Hilfe von KI erstellt.** Privates Bastelprojekt ohne jede Gewährleistung, erprobt an genau einer Waage. Bitte lies vorher den [Haftungsausschluss](HAFTUNG.md).
>
> **Netzwerk.** Die Seite der Waage hat kein Kennwort, jeder in deinem WLAN kann sie bedienen. Gib sie nie ins Internet frei.

## Unter der Haube

```mermaid
flowchart LR
    subgraph Waage["In der Waage"]
        C["Hauptchip<br/>wiegt wie immer"]
        A["Anzeige"]
        E["<b>ESP32-C3</b><br/>liest mit, drückt die Taste"]
    end
    subgraph Netz["Im Heimnetz"]
        R["Rocket R58"]
        H["Browser"]
    end
    C --> A
    C -. "Takt, Freigabe" .-> E
    E -. "Taste" .-> C
    E <-- "WLAN" --> R
    E <-- "WLAN" --> H
```

Der ESP hängt nur an zwei Leitungen der Anzeige. Er sieht dieselben Ziffern wie du, etwa viermal je Sekunde. Zum Tarieren und Schalten drückt er elektrisch die rechte Taste. Wie das genau geht: [So liest sie mit](docs/schnittstelle.md#so-liest-sie-die-anzeige-mit).

| Ordner | Inhalt |
|---|---|
| [`waagen/`](waagen/) | je Modell ein Ordner mit dem Anschluss |
| [`firmware/waage_wlan`](firmware/waage_wlan/) | Software für den ESP32-C3, Arduino. Was am Modell hängt, steht in `modell.h` |
| [`docs/`](docs/README.md) | Anleitungen, Schnittstelle, Webseite und Demo |
| [`werkzeuge/`](werkzeuge/) | bauen, Demo und Bilder erzeugen, Verweise prüfen |

## Stand

<!-- Einzige Stelle mit dem aktuellen Stand. Nach jedem Aufspielen hier anpassen. -->

| | |
|---|---|
| **Läuft auf der Waage** | Fassung 1.11: Gewicht über WLAN, Seite im Browser, Tarieren, Ein und Aus, WLAN einrichten, Name, Update über WLAN |
| **Gemessen** | Etwa alle 250 ms ein Wert. Am Rechner kamen alle höchstens 63 ms nach dem schnellsten an. Ein ganzer Bezug wurde ohne Lücke mitgeschrieben (Fassung 1.9) |
| **In der Erprobung** | Stopp nach Gewicht an der Rocket R58: Der erste Kaffee endete von selbst, aber noch über dem Ziel. Den aktuellen Stand führt das [Rocket-Repo](https://github.com/SchwabJ/Rocket-R58#stand) |
| **Eingebaut, nicht erprobt** | Bluetooth, siehe [Schnittstelle](docs/schnittstelle.md#bluetooth) |
| **Geplant** | die kleine Waage (Nano) |
| **Offen** | Kalibrieren an der Waage selbst, Langzeitbetrieb, Betrieb mit Akku |

Erprobt an **genau einer Waage**. Die Zeiten zum Lesen der Anzeige stammen aus Messungen an ihr.

## Gehört zusammen

| | |
|---|---|
| ☕ [**Rocket R58**](https://github.com/SchwabJ/Rocket-R58) | eigene Software für die Espressomaschine, [Demo im Browser](https://schwabj.github.io/Rocket-R58/demo/) |
| ⚖️ **Timemore-Waage** | dieses Repo: das Gewicht dazu |

## Lizenz

**Privat nachbauen, ändern und teilen: gern. Damit Geld verdienen: nein.** Das gilt auch für den Verkauf umgebauter Waagen.

- Software: [PolyForm Noncommercial 1.0.0](LICENSE)
- Schaltbilder, Anleitungen und Bilder: [CC BY-NC-SA 4.0](LICENSE-CC-BY-NC-SA-4.0)
- Bibliotheken, Schrift und andere Fremdteile: [NOTICE](NOTICE)

**Von Timemores Software ist nichts enthalten.** In der Waage bleibt sie unverändert.

---

<p align="center"><sub>Privates Projekt ohne Verbindung zu Timemore, Rocket Espresso, Decent Espresso oder Beanconqueror. Die Namen beschreiben nur die Geräte. Die Waage ist gezeichnet, die Bilder ihrer Seite stammen aus der Demo, die Werte darin sind Beispiele.</sub></p>
