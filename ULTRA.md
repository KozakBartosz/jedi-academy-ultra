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
- miecze oświetlają całe pomieszczenie, nie tylko to, co obok ostrza (suwak w Light & Materials, `cg_saberLight`, 0 jak w oryginale),
- woda bez niebieskiego koloru, odbija otoczenie.

**Kamera** (zakładka Gameplay): widok zza ramienia, kąt widzenia, odległość, zmiana ramienia.

**Walka** (zakładka Combat)
- ręczny blok mieczem pod prawym przyciskiem, najlepszy tuż przed trafieniem,
- idealny blok sięga też po strzały przelatujące obok (`g_saberBlockReach`), a przy zwykłym miecz i ciało obracają się w stronę strzału albo ostrza przeciwnika,
- unik: blok + kierunek + skok, także raz w locie (wtedy dłuższy, z ciałem położonym w kierunku skoku); im wyższy poziom Skoku Mocy, tym mocniejszy; kosztuje 15 Mocy, bez niej jest dużo słabszy (`g_dash`, `g_dashSpeed`, `g_dashForce`, `g_dashPause`),
- płynniejszy obrót nóg gracza (`cg_smoothLegs`: czas w ms, 0 jak w oryginale),
- trzymany blok zatrzymuje 60% obrażeń od błyskawic (`g_saberBlockLightning`),
- snop iskier i mocny dźwięk przy ciosie w ścianę, a z błyskiem przy trafieniu przeciwnika (`cg_saberSparks`: 0 jak w oryginale, 1, 2 podwójnie),
- smuga za machającym mieczem ma zaokrągloną krawędź, po łuku (`CG_SaberArc`),
- bieg gracza zwolniony do 85% oryginału, chodzenie i wrogowie bez zmian (suwak w Gameplay, `g_playerSpeed`),
- strzał w gracza z mieczem w ręku albo rani, albo jest odbity, nigdy nie przelatuje przez postać (poza unikiem); trzymany blok zaczyna od 100% i przez 2,5 s (`g_saberBlockTire`) spada do 50%, na 3 poziomie Obrony Mieczem do 75% (`g_saberBlockShots`, `g_saberBlockShotsMax`), po puszczeniu ręce odpoczywają 1,5 s; trafienie w ostrze jest odbite zawsze,
- zwykłe odbicie losuje ruch z puli animacji (`WP_ManualBlockPickSwing`), 5 kolejnych jest zawsze różnych; przy idealnym miecz bez zamachu przesuwa się tam, gdzie leci strzał, i po chwili wraca do podstawowej pozy (`CG_GuardMove`),
- pod wiatr (pociąg, `t1_rail`) postać nie zasłania twarzy, kiedy blokuje,
- idealny blok: postać się nie rusza, strzał wraca prosto do wroga, jest jasny błysk i głośny dźwięk (efekt `saber/perfect_block`); zwykły: postać zamachuje się mieczem, a strzał leci w losową stronę, do 60 stopni od wroga (`g_saberBlockSpread`),
- trzymany blok w miejscu to miecz trzymany oburącz na skos przed sobą, jak zasłona (`CG_GuardArms` w `code/cgame/cg_players.cpp`), do przodu i do tyłu miecz poziomo, w bok osłona z boku; dwa miecze w miejscu i do przodu są skrzyżowane,
- przy turlaniu, saltach i bieganiu po ścianach 30% strzałów przelatuje przez gracza i leci dalej (suwak w Combat, `g_rollEvade`),
- bieganie po ścianach jednym płynnym ruchem w każdą stronę: poziomo, na skos i do góry (kierunek wynika z klawiszy i z tego, jak mocno gracz biegnie na ścianę albo patrzy w górę), odbicie skokiem na kolejną ścianę, skok przytrzymany przy ścianie trzyma się jej, płynne wchodzenie na krawędzie; trzeba mieć rozpęd (`g_wallRun`, 0 = stary ruch; `g_wallRunTime`, `g_wallRunSpeed`, `g_wallRunMin`, `g_ledgeClimb`; kod w `code/game/bg_wallmove.cpp`),
- kamera zza ramienia przechodzi na drugie ramię, gdy ściana, po której biegnie albo której trzyma się gracz, jest po jej stronie, potem wraca (`cg_wallCamera`, 0 = zostaje),
- przy biegu wzdłuż ściany nogi są pochylone jak w animacji, a tułów trochę się prostuje (40%, `WALLTORSO_PART` w `code/cgame/cg_players.cpp`), ręka od strony ściany sunie po niej, zapalone ostrze trzyma się z dala od ściany, przytrzymany blok podnosi miecz,
- kucnięcie w biegu: kliknięcie robi przewrót, przytrzymanie ślizg z małym rozpędem, który prawie nie zwalnia i skręca za klawiszami; miecz, blok, broń i Moc działają w trakcie, skok zachowuje prędkość (`g_slide`, 0 = jak w oryginale; `g_slideBoost`, `g_slideFriction`; kod w `code/game/bg_crouchslide.cpp`),
- obrażenia od laserów x1,5, dla gracza i wrogów, bez snajperek i wybuchów (suwak, `g_laserDamage`),
- rzut mieczem z zamachem: miecz wylatuje po 300 ms, blok w tym czasie odwołuje rzut (`g_saberThrowWindup`, 0 jak w oryginale),
- rzut mieczem o dwóch ostrzach (`g_saberThrowStaff`),
- kopnięcie z każdą bronią, osobne klawisze na atak specjalny,
- pistolet w lewej ręce pod osobnym klawiszem (T): działa z każdym mieczem i stylem, sam się wyciąga i chowa.

## Gdzie co jest

| Miejsce | Co |
|---|---|
| `shared/rd-rend2`, `code/rd-rend2` | grafika, efekty w `glsl/ssr.glsl`, `ssrmask.glsl`, `gtao.glsl`, `tonemap.glsl` |
| `code/game`, `code/cgame` | walka i kamera |
| `code/ui`, `tools/ultra/menu/gen.py` | menu, zakładki są opisane na górze `gen.py` |
| `tools/ultra/water/water.py` | przerabia tekstury wody |
| `tools/ultra/sparks/sparks.py` | tworzy efekty iskier od miecza |
| `tools/ultra/textures/textures.py` | wybiera z Texture Overhaul tekstury HD tam, gdzie nie ma PBR |
| `tools/ultra/textures/pbr.py` | liczy modelem AI mapy wypukłości i szorstkości dla tekstur bez PBR |
| `tools/ultra/textures/ground.py` | parallax na ziemi z liśćmi na Yavin (w paczce PBR wysokość jest w złej skali) |
| `tools/ultra/launcher` | mały program startowy, wybiera zewnętrzny monitor |
| `tools/ultra/tests` | skrypty testowe i klawisze `M`/`O` (`autoexec_sp.cfg`) |
| `tools/ultra/comparison/compare.py` | zdjęcia tych samych miejsc w oryginale i w Ultra, wynik w `build/comparison/comparison.html`; `--github` odświeża zdjęcia w README i na stronie z `docs/` |

## Budowanie

Raz: `brew install cmake ninja ffmpeg`

```sh
tools/ultra/build.sh              # gra i renderery, wynik w build/
python3 tools/ultra/menu/gen.py   # menu, tylko po zmianie gen.py
python3 tools/ultra/water/water.py  # woda, tylko po zmianie water.py
python3 tools/ultra/sparks/sparks.py # iskry, tylko po zmianie sparks.py
python3 tools/ultra/textures/textures.py ~/Downloads/JKA_Tex_Overhaul_0.3.pk3.zip # tekstury HD, raz; pip install pillow numpy
python3 tools/ultra/textures/pbr.py # mapy dla tekstur bez PBR, po textures.py, ok. 5 min; pip install torch torchvision spandrel packaging
python3 tools/ultra/textures/ground.py # ziemia z liśćmi, tylko po zmianie ground.py
```

Menu i woda powstają z plików gry w `~/Library/Application Support/JAEnhanced-Rend2`. Inny folder podaje się przez `GAME_DIR=/sciezka`.

## Test

```sh
tools/ultra/test.sh falcon.cfg auto_t1_fatal   # skrypt i zapis albo mapa
```

Działa na osobnym profilu w `build/test`, więc nie rusza zapisów ani ustawień. Skrypt musi kończyć się `quit`.

## Instalacja i powrót

```sh
tools/ultra/install.sh
```

Aktualizuje istniejącą aplikację `/Applications/Jedi Academy Ultra.app`. Nie ruszy, gdy gra działa.
Nie zrobi aplikacji od zera, na nowym Macu trzeba ją skopiować razem z folderem gry.

Poprzednia wersja trafia do `build/backups/<data>`. Żeby wrócić, przenieś stamtąd aplikację do `/Applications`, a pliki `zZz_ultra_*.pk3` do `jaenhanced` w folderze gry.

## Zasady

- Do repo nie trafiają pliki gry, cudze mody, zapisy ani paczki `.pk3`.
- Nowości z JAEnhanced: `git fetch upstream`.
