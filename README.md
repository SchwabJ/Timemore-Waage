<p align="center">
  <img src="docs/bilder/banner.png" alt="Gezeichnete Waage mit Timer und Gewicht, daneben ihre Seite am Handy" width="100%">
</p>

<h3 align="center">Deine Waage kennt das Gewicht. Jetzt sagt sie es auch weiter.</h3>

<p align="center">
  Ein kleiner ESP32 kommt in die Timemore-Waage, liest ihre Anzeige mit und funkt jedes Gewicht weiter: ins WLAN oder direkt zur Maschine.<br>
  Die Waage wiegt weiter wie immer, ihre eigene Software bleibt unberührt.
</p>

<p align="center">
  <a href="https://schwabj.github.io/Timemore-Waage/demo/"><b>▶ Im Browser ausprobieren</b></a> &nbsp;·&nbsp;
  <a href="#bau-sie-dir-selbst"><b>🔧 Selbst bauen</b></a> &nbsp;·&nbsp;
  <a href="CONTRIBUTING.md"><b>🙌 Mitmachen</b></a>
</p>

Kein Konto. Keine Cloud. Keine App aus dem Store. Alles läuft in der Waage.

## Fast wäre sie im Müll gelandet

Ich hätte die Waage beinahe weggeworfen. Dann sah ich den ESP32, und zack, war sie wieder wichtig: Meine Espressomaschine brauchte eine Waage mit Funk, und ich musste keine neue kaufen.

## Was sie danach kann

<img src="docs/bilder/zeig_rocket.png" alt="Bezug an der Rocket R58: Livekurve in der App, Glas mit Ziellinie am großen Display" width="100%">

**Brew by Weight an der Rocket R58.** Zusammen mit der [eigenen Software für die Rocket R58](https://github.com/SchwabJ/Rocket-R58) stoppt die Pumpe beim Zielgewicht von selbst. Die Waage geht mit dem Hebel an und nach dem Kaffee wieder aus. Tarieren musst du nichts.

**Brew Ratio mit zwei Waagen.** Eine wiegt das Kaffeemehl, die andere steht unter der Tasse, das Ziel folgt der Dosis: 18,5 g bei 1 : 2 ergeben 37 g. Beide waren schon gleichzeitig verbunden, der erste echte Kaffee damit steht noch aus. [So geht es](docs/anleitung/einrichten.md#brew-ratio-mit-zwei-waagen).

**Direktfunk ohne Router.** Die kleine Nano funkt direkt zur Maschine (ESP-NOW), etwa neunmal je Sekunde. Das hilft, weil ihr Metallgehäuse das WLAN stark schwächt. In Erprobung.

<img src="docs/bilder/zeig_wlan.png" alt="WLAN einrichten auf der Seite der Waage" width="100%">

**Ohne App ins WLAN.** Die Waage öffnet ihr eigenes Netz, du tippst deins an, fertig. Danach findest du sie unter `waage.local`.

<img src="docs/bilder/zeig_updates.png" alt="Software und Name auf der Seite der Waage" width="100%">

**Updates ohne Aufschrauben.** Neue Software kommt über WLAN, direkt aus dem Browser. Bei der großen gibst du sie mit zweimal Drücken auf die Waage frei.

**Strom sparen für den Akku.** Ist die große Waage aus, schläft der ESP zwischendurch und bleibt trotzdem im WLAN. Die Rocket kann sie so jederzeit einschalten.

**Und außerdem:** Gewicht live mit Kurve · Tarieren, Ein und Aus vom Handy · eigener Name für mehrere Waagen · offene [Schnittstelle](docs/schnittstelle.md) für eigene Projekte · bleibt auf Wunsch an, statt sich nach 3 Minuten abzuschalten.

## Welche Waage?

| | Modell | Weg zur Rocket | Stand |
|---|---|---|---|
| **Die große** | Timemore Black Mirror Basic, **TES005** | WLAN | läuft, [zum Umbau](waagen/tes005/LIESMICH.md) |
| **Die kleine** | Timemore Black Mirror Nano, **TES010** | Direktfunk, WLAN daneben | läuft, [zum Umbau](waagen/nano/LIESMICH.md) |

Die Modellnummer steht auf dem Etikett. Andere Modelle sind innen anders gebaut.

## Bau sie dir selbst

<table>
  <tr>
    <td align="center" width="50%"><a href="waagen/tes005/LIESMICH.md"><img src="docs/bilder/tes005/schaltbild.svg" width="100%" alt="Schaltbild der großen Waage: fünf Leitungen zum ESP32-C3 SuperMini"></a><br><sub>Die große: fünf Litzen</sub></td>
    <td align="center" width="50%"><a href="waagen/nano/LIESMICH.md"><img src="docs/bilder/tes010/schaltbild.svg" width="100%" alt="Schaltbild der Nano: sieben Leitungen zum ESP32-C3 SuperMini"></a><br><sub>Die Nano: sieben Litzen, der Akku kommt raus</sub></td>
  </tr>
</table>

Ein ESP32-C3 SuperMini, ein paar Litzen, ein USB-Netzteil. Die große läuft auch mit ihrem eigenen Akku.

1. **Software bauen und aufspielen**, solange der ESP noch allein am Rechner hängt: [Software](docs/anleitung/software.md).
2. **Funk prüfen.** Erscheint sein WLAN am Handy? Erst dann einbauen.
3. **Litzen löten:** [große Waage](waagen/tes005/LIESMICH.md) oder [Nano](waagen/nano/LIESMICH.md).
4. **Ins WLAN bringen:** [Einrichten](docs/anleitung/einrichten.md).
5. **[Mit der Rocket verbinden.](docs/anleitung/einrichten.md#mit-der-rocket-r58-verbinden)** ☕

> [!CAUTION]
> **Nutzung auf eigene Gefahr. Mit Hilfe von KI erstellt.** Privates Bastelprojekt ohne jede Gewährleistung, erprobt an je einer Waage. Bitte lies vorher den [Haftungsausschluss](HAFTUNG.md).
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
    E <-- "WLAN oder Direktfunk" --> R
    E <-- "WLAN" --> H
```

Der ESP hängt an den Leitungen der Anzeige, bei der großen Waage an zwei, bei der Nano an drei. Er sieht dieselben Ziffern wie du, etwa viermal je Sekunde, bei der Nano neunmal. Zum Tarieren und Schalten drückt er elektrisch die Taste. Wie das genau geht: [So liest sie mit](docs/schnittstelle.md#so-liest-sie-die-anzeige-mit).

| Ordner | Inhalt |
|---|---|
| [`waagen/`](waagen/) | je Modell ein Ordner mit dem Anschluss |
| [`firmware/waage_wlan`](firmware/waage_wlan/) | Software der großen Waage, ESP32-C3, Arduino mit ESP-IDF gebaut |
| [`firmware/waage_nano`](firmware/waage_nano/) | Software der Nano, Arduino, dazu mit Direktfunk |
| [`docs/`](docs/README.md) | Anleitungen, Schnittstelle, Webseite und Demo |
| [`werkzeuge/`](werkzeuge/) | bauen, Demo und Bilder erzeugen, Verweise prüfen |

## Stand

<!-- Einzige Stelle mit dem aktuellen Stand. Nach jedem Aufspielen hier anpassen. -->

| | |
|---|---|
| **Große Waage** | Fassung 1.17: Gewicht über WLAN, Seite im Browser, Tarieren, Ein und Aus, WLAN einrichten, Name, Strom sparen, Update über WLAN mit Freigabe an der Waage |
| **Nano** | Fassung 1.18n3: dasselbe, dazu Direktfunk zur Rocket |
| **Gemessen, große** | Etwa alle 250 ms ein Wert. Am Rechner kamen alle höchstens 63 ms nach dem schnellsten an. Ein ganzer Bezug wurde ohne Lücke mitgeschrieben (Fassung 1.9) |
| **Gemessen, Strom sparen** | Große auf Akku, ausgeschaltet: fast 6 Minuten ohne Neustart, rund 70 % der Zeit geschlafen. Aus dem Schlaf eingeschaltet: 8 von 8 Mal, erstes Gewicht nach 2,2 bis 2,8 s |
| **Gemessen, Nano** | Etwa alle 107 ms ein Wert. Tara nach 1,3 s auf null, Einschalten bis zum ersten Gewicht 1,4 s |
| **Gemessen, beide zugleich** | An der Rocket knapp 3 Minuten ohne Lücke, aber unbelastet bei 0 g |
| **In der Erprobung** | Stopp nach Gewicht an der Rocket R58: Der erste Kaffee lief noch über das Ziel, danach waren es 37,3 g bei Ziel 38 g. Brew Ratio mit zwei Waagen: noch kein echter Bezug. Direktfunk: Dauertest steht aus. Den aktuellen Stand führt das [Rocket-Repo](https://github.com/SchwabJ/Rocket-R58#stand) |
| **Eingebaut, nicht erprobt** | Bluetooth, siehe [Schnittstelle](docs/schnittstelle.md#bluetooth) |
| **Offen** | Kalibrieren an der Waage selbst, Langzeitbetrieb. Große auf Akku: Laufzeit und Stromverbrauch sind nicht gemessen, das Akkuzeichen ist nicht mit der Anzeige verglichen. Nano: Werte ab 100 g, Überlast, Selbstabschaltung |

Erprobt an **je einer Waage**. Die Zeiten zum Lesen der Anzeige stammen aus Messungen an ihnen.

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

<p align="center"><sub>Privates Projekt ohne Verbindung zu Timemore, Rocket Espresso, Decent Espresso oder Beanconqueror. Die Namen beschreiben nur die Geräte. Die Waage auf dieser Seite ist gezeichnet, die Bilder ihrer Seite stammen aus der Demo, die Werte darin sind Beispiele.</sub></p>
