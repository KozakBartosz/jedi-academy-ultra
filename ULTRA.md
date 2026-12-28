# Jedi Academy Ultra

Moja wersja [JAEnhanced](https://github.com/JAEnhanced/JAEnhanced) (Jedi Knight: Jedi Academy, tryb dla jednego gracza) na Maca z procesorem Apple.
Baza: commit `c94fd795`, licencja GPLv2. Moje zmiany są na gałęzi `ultra`.

W repo jest tylko kod i skrypty. Gry tu nie ma, potrzebna jest własna kopia.

## Co dodaje

**Grafika** (zakładka Ultra w ustawieniach)
- odbicia na wodzie, betonie, szkle, metalu, kratach i modelach (`M` włącza i wyłącza),
- miękkie cienie w kątach, czyli ambient occlusion (`O` włącza i wyłącza),
- style kolorów, wyostrzanie i przyciemnione brzegi,
- osobna rozdzielczość świata 3D, odbić i cieni, menu zostaje ostre,
- woda bez niebieskiego koloru, odbija otoczenie.

**Kamera** (zakładka Gameplay): widok zza ramienia, kąt widzenia, odległość, zmiana ramienia.

**Walka** (zakładka Combat)
- ręczny blok mieczem pod prawym przyciskiem, najlepszy tuż przed trafieniem,
- trzymany blok zatrzymuje 60% obrażeń od błyskawic (`g_saberBlockLightning`),
- snop iskier i mocny dźwięk przy ciosie w ścianę, a z błyskiem przy trafieniu przeciwnika (`cg_saberSparks`: 0 jak w oryginale, 1, 2 podwójnie),
- rzut mieczem o dwóch ostrzach (`g_saberThrowStaff`),
- kopnięcie z każdą bronią, osobne klawisze na atak specjalny i pistolet.

## Gdzie co jest

| Miejsce | Co |
|---|---|
| `shared/rd-rend2`, `code/rd-rend2` | grafika, efekty w `glsl/ssr.glsl`, `ssrmask.glsl`, `gtao.glsl`, `tonemap.glsl` |
| `code/game`, `code/cgame` | walka i kamera |
| `code/ui`, `tools/ultra/menu/gen.py` | menu, zakładki są opisane na górze `gen.py` |
| `tools/ultra/woda/woda.py` | przerabia tekstury wody |
| `tools/ultra/iskry/iskry.py` | tworzy efekty iskier od miecza |
| `tools/ultra/launcher` | mały program startowy, wybiera zewnętrzny monitor |
| `tools/ultra/testy` | skrypty testowe i klawisze `M`/`O` (`autoexec_sp.cfg`) |

## Budowanie

Raz: `brew install cmake ninja ffmpeg`

```sh
tools/ultra/buduj.sh              # gra i renderery, wynik w build/
python3 tools/ultra/menu/gen.py   # menu, tylko po zmianie gen.py
python3 tools/ultra/woda/woda.py  # woda, tylko po zmianie woda.py
python3 tools/ultra/iskry/iskry.py # iskry, tylko po zmianie iskry.py
```

Menu i woda powstają z plików gry w `~/Library/Application Support/JAEnhanced-Rend2`. Inny folder podaje się przez `GRA=/sciezka`.

## Test

```sh
tools/ultra/testuj.sh sokol.cfg auto_t1_fatal   # skrypt i zapis albo mapa
```

Działa na osobnym profilu w `build/test`, więc nie rusza zapisów ani ustawień. Skrypt musi kończyć się `quit`.

## Instalacja i powrót

```sh
tools/ultra/instaluj.sh
```

Aktualizuje istniejącą aplikację `/Applications/Jedi Academy Ultra.app`. Nie ruszy, gdy gra działa.
Nie zrobi aplikacji od zera, na nowym Macu trzeba ją skopiować razem z folderem gry.

Poprzednia wersja trafia do `build/kopie/<data>`. Żeby wrócić, przenieś stamtąd aplikację do `/Applications`, a pliki `zZz_ultra_*.pk3` do `jaenhanced` w folderze gry.

## Zasady

- Do repo nie trafiają pliki gry, cudze mody, zapisy ani paczki `.pk3`.
- Nowości z JAEnhanced: `git fetch upstream`.
