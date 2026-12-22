# Atrium 90

Nezavisan stereo reverb u C++20, inspirisan javno dokumentovanom funkcionalnošću procesora Lexicon PCM 90 i kartice Dual Rvb. Kod je pisan iz početka. Projekat nije povezan s kompanijom Lexicon niti ga ona podržava, i ne tvrdi se da zvuči isto kao uređaj.

- 15 algoritama, 450 programa napravljenih prema opisima iz dokumentacije
- jezgro koristi samo standardnu biblioteku: radi u bilo kojem programu, na bilo kojem sistemu
- VST3 (Windows, macOS, Linux), AU (macOS) i samostalna aplikacija preko JUCE-a
- C interfejs za druge jezike

## Najlakši način do VST3 datoteke

1. Napravite prazan repozitorijum na GitHubu i pošaljite u njega ovu mapu.
2. Otvorite karticu **Actions** i sačekajte da se završi posao `build`.
3. Preuzmite `Atrium90-Windows`, `Atrium90-macOS-universal` ili `Atrium90-Linux`.
4. VST3 kopirajte u:
   - Windows: `C:\Program Files\Common Files\VST3`
   - macOS: `~/Library/Audio/Plug-Ins/VST3` (AU u `Components`)
   - Linux: `~/.vst3`

Datoteke nisu digitalno potpisane. macOS ih zato može blokirati dok ih ne dozvolite u postavkama privatnosti ili ne potpišete svojim certifikatom.

## Kompilacija na svom računaru

Potrebni su CMake 3.22+ i kompajler sa C++20. JUCE se preuzima automatski; ako ga već imate, dodajte `-DA90_JUCE_PATH=/putanja/do/JUCE`.

```bash
# Visual Studio 2022
cmake -B build -G "Visual Studio 17 2022" -A x64 -DA90_BUILD_PLUGIN=ON
cmake --build build --config Release

# Xcode (Intel + Apple Silicon u jednoj datoteci)
cmake -B build -G Xcode -DA90_BUILD_PLUGIN=ON
cmake --build build --config Release

# Linux, GCC 11+ ili Clang 14+ (paketi su navedeni u .github/workflows/build.yml)
cmake -B build -DCMAKE_BUILD_TYPE=Release -DA90_BUILD_PLUGIN=ON
cmake --build build --parallel
```

Bez `-DA90_BUILD_PLUGIN=ON` gradi se samo jezgro, bez ikakvog preuzimanja.

## Upotreba bez DAW-a

```bash
build/a90render list
build/a90render ulaz.wav izlaz.wav "Large Hall" 35      # 35 = Mix u %
build/a90tests
```

```python
import ctypes
L = ctypes.CDLL("build/libatrium90.so")
L.a90_create.restype = ctypes.c_void_p; L.a90_create.argtypes = [ctypes.c_double]
L.a90_load_preset.argtypes = [ctypes.c_void_p, ctypes.c_int]
e = L.a90_create(48000.0); L.a90_load_preset(e, 1)
```

Cijeli interfejs je u `Source/CApi/atrium90.h`. U C++ projektu dovoljno je dodati mape `Source/DSP` i `Source/Core`.

## Programi

Tabele iz kojih programi nastaju su `Tools/presets_internal.txt` i `Tools/presets_dual.txt`. Poslije izmjene pokrenite `python3 Tools/make_presets.py`. Gotova banka je `Presets/Factory.a90` (čitljiv tekst), a spisak je u `docs/PRESETI.md`.

Vrijednosti parametara su nove i izabrane prema opisima, jer dokumentacija ne objavljuje originalne vrijednosti. Imena su preuzeta iz objavljenih spiskova radi snalaženja; za komercijalnu objavu ih treba promijeniti.

Mix je u većini programa 30 %. Na send/return kanalu postavite ga na 100 % i uključite **Mix Lock**.

## Interfejs

Desni klik na kontrolu otvara odnos prema tempu, MIDI learn i vraćanje početne vrijednosti. ADJUST i četiri korisničke kontrole mijenjaju ono što piše ispod njih za učitani program. MIDI: CC1, CC64 i CC66 su izvori modulacije, CC32 bira banku, a Program Change program.

## Struktura

| Mapa | Sadržaj |
|---|---|
| `Source/DSP` | obrada zvuka |
| `Source/Core` | parametri, programi, MIDI |
| `Source/CApi` | C interfejs |
| `Source/Plugin` | JUCE omotač i GUI |
| `Tests` | testovi, mjerenja impulsnog odziva, tabela iz MIDI dokumenta |
| `docs` | analiza dokumentacije, DSP dizajn, izvještaj o testiranju, spisak programa |

Za objavu zatvorenog koda provjerite uslove JUCE licence. Jezgro ne zavisi od JUCE-a.
