// Alles, was von der umgebauten Waage abhängt. Für ein anderes Modell nur diese Datei anpassen.
#pragma once
#define MODELL "TES005"                 // Timemore Black Mirror Basic, Anzeigechip TM16xx-artig
const int CLK = 3, STB = 2, TASTE = 10; // Takt, Freigabe, rechte Taste (Open Drain)
const int BIT_EINS = 275, BIT_VON = 268, BIT_BIS = 282, BIT_MAX = 330;   // Takt-Pause in 0,01 us: ab hier 1, unsicherer Bereich, zu lang
const int DRUCK_KURZ = 300, DRUCK_LANG = 2500;                           // An/Tara, Aus in ms
const uint32_t SELBST_AUS = 165000;     // ab hier gilt ein Ausgehen als Selbstabschaltung (gemessen: rund 180 s)
#define FUNK_LEISTUNG WIFI_POWER_19_5dBm   // Voll. Manche SuperMini senden damit schlecht, dann WIFI_POWER_8_5dBm
