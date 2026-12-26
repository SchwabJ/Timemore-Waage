// Alles, was von der umgebauten Waage abhängt. Für ein anderes Modell nur diese Datei anpassen.
#pragma once
#define MODELL "TES010"                 // Timemore Nano, Anzeigechip TA6932 (Bein 6 Daten, LSB zuerst)
#define WERKSNAME "Waage Nano"
const int CLK = 3, STB = 2, DAT = 4;     // U4 TA6932: Bein 7 Takt, Bein 8 Freigabe, Bein 6 Daten
const int TASTE = 5;                     // nur Tara: KEY-Punkt der Tara-Taste, 3,3 V in Ruhe, 0 V gedrückt
const int DRUCK_KURZ = 300;              // Tara, muss deutlich kürzer sein als der lange Druck
const int DRUCK_AN = 1000, DRUCK_AUS = 4000;   // Höchstdauer. Gemessen: an nach 124 bis 180 ms, aus nach rund 2,7 s. DRUCK_AN bleibt weit darunter, „an“ kann also nie ausschalten
const uint32_t SELBST_AUS = 165000;     // von der großen Waage übernommen, an der Nano noch nicht gemessen
#define FUNK_LEISTUNG WIFI_POWER_19_5dBm   // Voll. Manche SuperMini senden damit schlecht, dann WIFI_POWER_8_5dBm
