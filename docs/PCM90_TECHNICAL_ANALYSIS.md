# PCM 90: tehnička analiza dokumentacije

Oznake uz svaku tvrdnju:

- **[D]** izričito potvrđeno u priloženoj dokumentaciji
- **[I]** izvedeno iz dijagrama, raspona ili numeracije
- **[R]** rekonstrukcija: dokumentacija ne daje podatak, pa je rješenje projektovano iznova
- **[N]** ne može se utvrditi iz priloženih dokumenata

## 1. Šta je priloženo, a šta nedostaje

| Dokument | Šta daje |
|---|---|
| PCM 90 Presets, Rev 0 (1995) i Rev 1 (1997) | 250 internih programa: ime, namjena ADJUST-a, kratak opis. Tekst preseta je u obje revizije isti. |
| PCM 90 Quick Reference Guide, Rev 0 i Rev 1 | režimi rada, tempo 40-400 BPM, ključne riječi, 4 korisničke kontrole |
| **PCM 90 User Guide, Rev 1 (1997, 129 str.)** | dijagrami i matrice parametara pet internih algoritama, opis svih kontrola, modulacija, ključne riječi 250 programa, specifikacije |
| Dual Rvb User Guide (44 str.) | 10 algoritama, blok-dijagrami, matrice parametara, 200 programa |
| Dual Rvb Presets | sažeti opisi istih 200 programa |
| Dual Rvb MIDI Implementation Details | redoslijed i cjelobrojni maksimum svakog parametra za algoritme 5-14 |

Nedostaju, a bitni su za vjerniju rekonstrukciju:

1. **PCM 90 MIDI Implementation Details** (glavni dokument): cjelobrojni maksimumi i redoslijed parametara internih algoritama, SysEx format.
2. **Servisni priručnik**: procesor i detalji obrade.
3. **Snimci impulsnih odziva** stvarnog uređaja: jedini način da se objektivno mjeri sličnost.

Zbog toga ovaj projekat ne tvrdi da je emulacija niti da zvuči isto kao uređaj.

## 2. Algoritmi

| Br. | Naziv | Struktura | Status |
|---|---|---|---|
| 0 | Random Hall | jedan blok | naziv i struktura **[D]**, broj **[I]** iz redoslijeda u priručniku |
| 1 | Ambience | jedan blok | isto |
| 2 | Rich Plate | jedan blok | isto |
| 3 | Concert Hall | jedan blok + kompresor/ekspander + Spatial EQ | isto |
| 4 | Chamber/Room | dvojni | isto |
| 5 | Chamber/Chamber | dvojni | **[D]** |
| 6 | Chamber>Room2 | kaskada | **[D]** |
| 7 | Chamber/Inverse | dvojni | **[D]** |
| 8 | Inverse/Inverse | dvojni | **[D]** |
| 9 | Inverse/Room2 | dvojni | **[D]** |
| 10 | Room2/Room2 | dvojni | **[D]** |
| 11 | Inverse>Chamber | kaskada | **[D]** |
| 12 | Room2>Chamber | kaskada | **[D]** |
| 13 | Inverse>Room2 | kaskada | **[D]** |
| 14 | Matrix Chamber | prednji Chamber + surround Chamber | **[D]** |

Algoritam svakog od 250 internih programa slijedi iz ključnih riječi koje priručnik navodi uz program (RandomHall, Cncrt Hall, Ambience, Plate, Splits) **[I]**; za Deep Blue ga priručnik i izričito potvrđuje **[D]**.

## 3. Tok signala [D]

Chamber (Room2 je isti, ali bez refleksija i Rvb Out):

```mermaid
flowchart LR
  I[In Lvl] --> S((+)) --> D[Diffusion] --> P[Pre Delay] --> T[Rezervoar odjeka] --> O[Rvb Out] --> H[High Cut] --> Z((+)) --> L[Out Lvl]
  D --> E[Echo Dly L/R] --> F[Echo Fbk L/R] --> S
  D --> R[Reflect Dly L/R] --> G[Reflect Lvl L/R] --> Z
```

Inverse (nema povratnu spregu; refleksije se uzimaju poslije Pre Delay-a i prolaze kroz High Cut):

```mermaid
flowchart LR
  I[In Lvl] --> D[Diffusion] --> P[Pre Delay] --> T[Obvojnica: Low Slope, Mid Slope, Duration, Shape] --> Z((+)) --> H[High Cut] --> L[Out Lvl]
  P --> R[Reflect Dly] --> G[Reflect Lvl] --> Z
```

Interni algoritmi (User Guide, str. 3-3 do 3-7):

- **Random Hall:** In Lvl, Diffusion, pa paralelno Pre Delay s rezervoarom, refleksije i Delay linije sa sopstvenom povratnom spregom; zbir ide u High Cut i Out Width.
- **Rich Plate:** In Width, Echo sprega kroz Diffusion, refleksije poslije difuzije, Delay linije prije difuzije; zbir ide u High Cut i Out Width.
- **Concert Hall:** refleksije zaobilaze difuziju i High Cut. Slijede kompresor/ekspander, Premix sa suvim signalom, Spatial EQ, BassBoost i Out Width.
- **Ambience:** In Width, Diffusion, Pre Delay, rezervoar, High Cut, Out Width, pa miješanje s internim suvim signalom (DryDly, DryDlyMix).
- **Chamber/Room:** kao dvojni algoritmi; Room nema refleksije ni Rvb Out, a ima Infinite, Range i Rate.

Povezivanje blokova:

- **Dvojni:** Mono Split (A lijevi, B desni ulaz), RevMono Split (obrnuto), Stereo Split.
- **Kaskada:** A Out Lvl šalje A na izlaz, a B In Lvl istovremeno šalje A u B. Ulaz je lijevi, desni ili stereo.
- **Matrix Chamber:** B je mono i ide na L u fazi, a na R pomjeren za 180°, pa se u monu potpuno poništava.

## 4. Parametri

Nazivi, maksimumi i redoslijed za algoritme 5-14 su **[D]** i automatski se porede sa 699 redova iz MIDI dokumenta (`Tests/midi_table.txt`). Pretvaranje cijelog broja u fizičku jedinicu je **[R]**, osim gdje piše drugačije.

| Parametar | Raspon [D] | Primijenjena skala |
|---|---|---|
| Mix | 0-100 | %, jednaka snaga |
| A/B In Lvl | 0-15 | isključeno, -7,2 do +5 dB **[D]** |
| A/B Out Lvl, Rvb Out | 0-15 | isključeno, -24 do 0 dB **[D]** |
| Reflect i Delay Lvl | 0-15 | isključeno, -85 do 0 dB **[D]**, raspodjela **[R]** |
| Mid Rt | 0-63 | 0,292-32,49 s, logaritamski. Krajnje vrijednosti su **[D]** iz opisa programa P3 4.5; da važe za cijeli raspon je **[I]** |
| Low Rt | 0-9 | množilac 0,2-4,0 |
| Crossover | 0-60 | 50 Hz-12,8 kHz |
| Rt HC | 0-48 | 100 Hz-ravno; frekvencija na kojoj odjek traje upola kraće |
| High Cut | 0-15 | 0,1 kHz-ravno **[D]** |
| Size | 0-144 | 4-76 m |
| Diffusion | 0-100 | koeficijent allpass filtera 0-0,72 |
| Shape, Spread | 0-255 | oblik i trajanje početne obvojnice |
| Spin | 0-50 | brzina i dubina unutrašnje modulacije |
| Link | 0-1 | vrijeme odjeka prati veličinu |
| Range, Rate | 0-31, 0-5 | dubina i brzina modulacije kod Room2 |
| Infinite | 0-1 | zamrznut odjek **[D]** |
| Pre Delay | 0-465 | 0-1000 ms **[D]** |
| Echo/Reflect Dly | 0-600 (Inverse 0-400) | koraci od 2 ms |
| Echo Fbk | 0-30 | -97 do +97 %, nula u sredini **[D]** |
| Mstr Dly / Mstr Fbk, Mstr Lvl | 0-200 / 0-100 | % |
| Low Slope, Mid Slope | 0-32 | -16 do +16: znak nagiba **[D]**, 3 dB po koraku **[R]** |
| Duration | 0-112 | 20-1000 ms |
| LFO/Sw Rate | 0-1000 | 0-10 Hz **[D]**, ili odnos prema tempu |
| LFO Shape | 0-6 | sinus, kosinus, kvadrat, testera, puls, trougao, slučajno **[D]** |
| P Width | 0-98 | 1-99 % **[D]** |
| AR Attack/Release, Follow | 0-500 | 0-10 s **[D]** |
| Mod Delay | 0-250 | 0-5 s **[D]** |

Oznaka `01` u koloni Flags stoji baš uz sva kašnjenja i brzine, što se slaže s opisom da se samo oni mogu vezati za tempo **[I]**.

Kontrole samo internih algoritama. Funkcija je **[D]**; cjelobrojni maksimum je nepoznat **[N]**, pa su koraci **[R]**:

| Kontrola | Primijenjeni raspon |
|---|---|
| In Lvl | isključeno, -73 do +6 dB **[D]** |
| RvbOutLvl | isključeno, -24 do 0 dB **[D]** |
| Out Width | -360 do +360 stepeni **[D]**; In Width isto **[I]** |
| Delay Fbk | -100 do +100 % **[D]**, uz ograničenje petlje na 97 % |
| Def | 0-99 % **[D]** |
| Wander | 0-20 ms; preporučenih 10 ms za veće prostore je **[D]** |
| Shelf, Decay Lvl | isključeno, -24 do 0 dB |
| Decay (Ambience) | 0,05-10 s |
| Attack, Depth, Chorus | 0-100, 0-100, 0-50 |
| Kompresor i ekspander | odnos do 11:1, prag -60 do 0 dB, LookAhead do 10 ms |
| Spatial EQ Gain | -6 do +6 dB; na krajevima je sprega jednaka jedinici **[D]** |

## 5. Modulacija

- Svi izvori s liste (str. 2-32) **[D]**, osim što je izbor MIDI kontrolera sveden na Mod Wheel, pedalu, prekidače i četiri slobodna.
- AR Env: Off, One Shot, Retrigger, Repeat, s izborom izvora i praga **[D]**.
- Sw 1/2: Off, Switch, Ramp; broje samo dok je izvor iznad praga; Sw 1&2 ih naizmjenično smjenjuje **[D]**.
- Latch, Delay i S&Hold rade kako su opisani na str. 3-17 i 3-19 **[D]**. Vrijednost Latch-a poslije otpuštanja je **[R]**.
- Uređaj dozvoljava 10 veza s po 8 tačaka **[D]**. Ovdje ih je 16 s po 3 tačke.

## 6. Unutrašnjost odjeka [N]

Dokumentacija, uključujući User Guide, nigdje ne prikazuje linije kašnjenja, matrice povratne sprege, ni koeficijente. Uređaj radi na 44,1 ili 48 kHz, sa 18-24 bita **[D]**. Sve što slijedi u `DSP_DIZAJN.md` je samostalno rješenje, vođeno opisima kao što su:

- Chamber: ujednačen, bez izražene veličine, malo boji zvuk;
- Room: uvjerljiva mala prostorija, ali može obojiti duge tonove;
- Inverse: nagib pada, ravan je ili raste, pa se naglo prekida, nezavisno od nivoa ulaza.

## 7. Otvorena pitanja i rizici

1. Bez glavnog MIDI dokumenta cjelobrojni koraci internih kontrola ostaju procjena.
2. Bez snimaka uređaja sličnost zvuka se ne može izmjeriti, samo ocijeniti sluhom.
3. "Lexicon" i "PCM 90" su tuđe oznake. Dodatak se zato zove Atrium 90. Imena programa su preuzeta iz objavljene dokumentacije radi snalaženja; prije komercijalne objave treba ih zamijeniti ili pribaviti pravni savjet.
4. SysEx i učitavanje originalnih registara nisu podržani jer format nije priložen.
