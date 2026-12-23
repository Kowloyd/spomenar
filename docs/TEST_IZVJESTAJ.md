# Izvještaj o testiranju

Okruženje: Linux x86-64, GCC 13.3, Release. Naredba: `build/a90tests`. Rezultat: **12638 provjera, 0 neuspješnih**.

| Provjera | Rezultat |
|---|---|
| Parametri algoritama 5-14 prema MIDI dokumentu | 699 od 699 redova: isti redoslijed, maksimum i oznaka tempa (naziv u jednom redu je štamparska greška u izvoru) |
| Vrijeme odjeka | odstupanje do 12 % za 1 s i 3 s (Ambience do 25 % jer ima stalno prigušenje visokih tonova) |
| Matrice pet internih algoritama prema User Guide-u | prisutne sve provjerene kontrole, a nepostojećih nema; nijedan preset ne koristi parametar koji njegov algoritam nema |
| Delay, Attack, Shelf, DryDly, Decay Lvl, Spatial EQ, kompresor/ekspander, Infinite | djeluju kako su opisani |
| AR Env, Latch, Sw, S&Hold, Mod Delay | ponašanje prema str. 3-16 do 3-19 |
| Freeze | promjena nivoa ispod 1 dB u minuti |
| 462 programa | ispravan izlaz, nivo odjeka od -18,7 do 3,7 dB, ADJUST na 0 i 100 %, snimanje i učitavanje |
| 120 nasumičnih postavki sa ekstremnim vrijednostima | bez nestabilnosti |
| 2,5 minuta odjeka na najdužem vremenu | nivo samo opada |
| Promjena programa i automatizacija | bez skokova u signalu |
| Alokacije u audio niti | 0 |
| 44,1-192 kHz, blokovi 1-4096 | ispravno |
| ThreadSanitizer, AddressSanitizer, UBSan (dio testova) | bez nalaza |
| Opterećenje | oko 1-6 % jednog jezgra na 48 kHz; do oko 23 % na 192 kHz za najteže algoritme |

**Plugin sa stvarnim JUCE-om 8.0.4 (Linux, bez DAW-a):** zvuk u 32 i 64 bita, vraćanje sačuvanog stanja (svi parametri, veze, tempo, MIDI mape), bypass i promjena programa bez skokova, automatizacija algoritma, mono ulaz, 44,1-192 kHz, blokovi veći od najavljenih, otvaranje i zatvaranje prozora.

**GitHub Actions:** pri svakoj izmjeni gradi Windows i Linux, pokreće testove jezgra, a Windows VST3 provjerava programom pluginval (strogost 8).

**Nije provjereno:** rad u konkretnom DAW-u, macOS, poređenje sa uređajem i proba slušanjem.

## Impulsni odziv (`python3 Tests/measure.py`)

RT je izmjereno vrijeme odjeka po opsezima u sekundama. Rt HC je na oko 5,5 kHz (Ambience 7 kHz), pa opsezi od 4 i 8 kHz namjerno traju kraće.

```
algorithm        size target |  RT 125   500   1k    4k   8k | energy dB  corr  t10 ms  peak/rms(late)
Random Hall       12   0.8  |  0.95  0.86  0.85  0.56  0.36 |   -3.9  -0.18    21.3    4.2
Random Hall       34   2.0  |  2.19  2.10  1.97  1.36  0.91 |   -4.1  -0.08    22.1    3.9
Random Hall       70   5.0  |  5.26  5.06  4.95  3.40  2.20 |   -3.9  -0.00    25.6    4.2
Ambience          12   0.8  |  0.91  0.83  0.82  0.60  0.39 |   -2.9  +0.03    18.9    3.9
Ambience          34   2.0  |  2.05  2.01  1.96  1.48  0.96 |   -3.0  -0.05    22.0    4.2
Ambience          70   5.0  |  4.97  5.00  4.97  3.70  2.39 |   -2.9  -0.02    24.9    4.8
Rich Plate        12   0.8  |  1.02  0.83  0.82  0.58  0.34 |   -2.9  -0.01    17.2    3.8
Rich Plate        34   2.0  |  2.16  2.08  2.01  1.42  0.85 |   -2.9  +0.01    18.9    3.6
Rich Plate        70   5.0  |  5.04  5.41  5.03  3.48  2.10 |   -2.8  -0.04    19.9    4.6
Concert Hall      12   0.8  |  0.82  0.83  0.79  0.52  0.36 |   -3.7  -0.02    29.6    4.0
Concert Hall      34   2.0  |  2.09  2.03  1.89  1.26  0.94 |   -4.1  +0.04    37.8    3.9
Concert Hall      70   5.0  |  5.08  5.11  4.79  3.24  2.26 |   -4.0  -0.05    50.7    4.5
Chamber/Chamber   12   0.8  |  1.05  0.82  0.78  0.53  0.36 |   -3.0  -0.06    22.6    3.7
Chamber/Chamber   34   2.0  |  2.10  2.08  2.00  1.31  0.87 |   -3.0  -0.03    27.8    3.9
Chamber/Chamber   70   5.0  |  5.29  5.16  4.89  3.35  2.12 |   -3.0  -0.01    33.9    4.0
Room2/Room2       12   0.8  |  0.80  0.85  0.82  0.58  0.34 |   -2.2  -0.09    17.5    4.0
Room2/Room2       34   2.0  |  2.11  2.07  2.03  1.38  0.87 |   -2.2  -0.06    19.6    4.4
Room2/Room2       70   5.0  |  5.24  5.18  5.11  3.45  2.12 |   -2.1  -0.11    21.8    4.4
```
