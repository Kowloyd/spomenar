# DSP dizajn

## Arhitektura

```mermaid
flowchart TB
  subgraph Plugin["Source/Plugin (JUCE)"]
    PE[PluginEditor] --> PP[PluginProcessor]
  end
  subgraph Core["Source/Core (samo standardna biblioteka)"]
    PR[Parameters] ; PS[Preset / PresetManager] ; MH[MidiHandler]
  end
  subgraph DSP["Source/DSP (samo standardna biblioteka)"]
    EN[Engine] --> MO[ModulationEngine] ; EN --> DY[Dynamics, SpatialEq] ; EN --> M1[Machine A, B]
    M1 --> RT[RingTank] ; M1 --> FT["FdnTank 8/16"] ; M1 --> IT[InverseTank]
  end
  PP --> EN ; PP --> PS ; PP --> MH ; CA[CApi: atrium90.h] --> EN
```

| Traženo u specifikaciji | Gdje je |
|---|---|
| ReverbEngine, AlgorithmManager, StereoProcessor | `Engine` |
| DelayNetwork, LateReverb | `DelayLine.h`, `FdnTank`, `RingTank`, `InverseTank` |
| DiffusionNetwork | `Allpass` u `Machine` i unutar svakog rezervoara |
| EarlyReflections | `Contour` (Shape/Spread) i Reflect linije u `Machine` |
| FilterEngine, DynamicsProcessor | `Filters.h`, `Dynamics.h` |
| ModulationEngine, ModulationMatrix | `Modulation`, `Patch` u `Program.h` |
| ParameterSmoothing | `Ramp`, `GlideTime`, uglađivanje u `Engine::tick` |
| StateManager | `serialise` / `parsePreset` |

## Strukture po algoritmu

| Blok | Struktura | Karakter |
|---|---|---|
| Concert Hall | prsten od 4 duge sekcije (modulisani allpass, linija, gubitak, allpass, linija) | sporo zgušnjavanje; Def, Depth, Chorus i Diffusion djeluju unutar prstena |
| Random Hall | FDN sa 16 linija, sve nasumično šetaju (Spin brzina, Wander put) | širok, bez ponavljanja |
| Rich Plate | FDN sa 16 kratkih linija i dugim allpass filterima | trenutna gustina; Attack mijenja samo prvih 50 ms |
| Ambience | naglašena početna obvojnica + FDN sa 8 linija | prostorija bliska izvoru |
| Chamber | prsten od 6 kratkih sekcija, gotovo bez modulacije | ujednačen, neutralan |
| Room / Room2 | FDN sa 8 linija, Range i Rate | male prostorije; Room2 je glasniji i ima Infinite |
| Inverse | 72 odvoda po kanalu u dva opsega, bez povratne sprege | gate i obrnuti odjek |

Srodni blokovi dijele klasu, ali imaju različite matrice, dužine, gustinu, modulaciju i početnu obvojnicu.

## Matematika

**Gubitak po prolazu.** Za liniju od `d` uzoraka i vrijeme odjeka `T`: `g = 10^(-3 d / (fs T))`. Niski opseg koristi `T * LowRt`, pa je

`H(z) = [gM + (gL - gM) LP(z)] * (1 - p) / (1 - p z^-1)`.

**Stabilnost.** Odziv jednopolnog `LP` leži u krugu između svojih krajnjih realnih vrijednosti (0-1), pa je `|H| <= max(gM, gL) < 1`. Uz ortonormiranu Hadamardovu matricu i allpass filtere energija u petlji ne može rasti.

**Rt HC.** Pol `p` se računa zatvorenom formulom tako da dodatno slabljenje na izabranoj frekvenciji bude jednako osnovnom, odnosno da odjek tamo traje upola kraće:
`A = 1 - g²`, `B = 1 - g² cos w`, `p = (B - sqrt(B² - A²)) / A`.

**Modulacija.** Najveće odstupanje visine tona je ograničeno: `dubina <= (2^(centi/1200) - 1) fs / (2 pi f)`. Čitanje je Lagrangeovo sa 4 tačke, čije pojačanje u srednjem intervalu ne prelazi 1.

**Freeze / Infinite.** Pojačanja postaju tačno 1, modulacija se ugasi, sva čitanja postaju cjelobrojna i ulaz se zatvara. Petlja je tada bez gubitaka.

**Shape / Spread.** 20 nepravilno raspoređenih odvoda s obvojnicom `exp(k x)`, gdje `k` ide od -7 (energija odmah) do +5 (spor rast), normalizovanih na jednaku energiju.

**Inverse.** Obvojnica u dB je `slope * x^w` za pad, odnosno `slope * (x^w - 1)` za rast; `w` zavisi od Shape-a.

## Rad u realnom vremenu

- Sva memorija se zauzima u `prepare()`. Obrada ne alocira, ne zaključava i ne radi s datotekama.
- Novi program stiže kroz trostruki bafer: 18 ms utišavanja, brisanje linija u malim komadima, 18 ms vraćanja.
- Promjene veličine i kašnjenja klize umjesto da skaču.
- Kontrolna frekvencija je oko 3 kHz pri svakoj frekvenciji uzorkovanja.
- NaN na ulazu se odbacuje; ako bi izlaz ipak postao neispravan, rezervoar kreće ispočetka.
- Oversampling nije potreban: nema nelinearnosti koja bi stvarala aliasing.

## Dodaci kojih nema na uređaju

Freeze za sve algoritme, dodatni pre-delay do 1 s, širina odjeka 0-200 %, dubina modulacije 0-400 % i utišavanje odjeka dok signal svira (ducking). U interfejsu su plave boje i na posebnoj kartici. Na početnim vrijednostima ne utiču na zvuk.
