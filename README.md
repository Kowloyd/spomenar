# Atrium 90

Nezavisan stereo reverb u C++20, inspirisan javno dokumentovanom funkcionalnošću procesora Lexicon PCM 90 i kartice Dual Rvb. Kod je pisan iz početka. Projekat nije povezan s kompanijom Lexicon niti ga ona podržava, i ne tvrdi se da zvuči isto kao uređaj.

- 15 algoritama; 450 programa prema opisima iz dokumentacije i 12 novih u banci **Big Lush**
- jezgro koristi samo standardnu biblioteku: radi u bilo kojem programu, na bilo kojem sistemu
- VST3 (Windows, macOS, Linux), AU (macOS) i samostalna aplikacija preko JUCE-a
- C interfejs za druge jezike

## Instalacija na Windowsu

1. Prijavite se na GitHub, otvorite karticu **Actions** i posljednju uspješnu kompilaciju `build`.
2. Pod **Artifacts** preuzmite `Atrium90-Windows-Installer` i pokrenite `Atrium90-Setup-1.1.0.exe`.
3. U DAW-u ponovo skenirajte plugine.

Instalacija stavlja VST3 u `C:\Program Files\Common Files\VST3` i, ako želite, samostalnu aplikaciju. Uklanja se kao i svaki drugi program. Datoteka nije digitalno potpisana, pa Windows može prikazati upozorenje.

Ručno: `Atrium90-Windows` sadrži istu VST3 mapu za kopiranje. Za Linux preuzmite `Atrium90-Linux` i kopirajte VST3 u `~/.vst3`. macOS verzija se ne gradi automatski; kod je podržava i može se kompajlirati na Macu.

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

Tabele iz kojih programi nastaju su `presets_internal.txt`, `presets_dual.txt` i `presets_lush.txt` u mapi `Tools`. Poslije izmjene pokrenite `python3 Tools/make_presets.py`. Gotova banka je `Presets/Factory.a90` (čitljiv tekst), a spisak je u `docs/PRESETI.md`.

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
