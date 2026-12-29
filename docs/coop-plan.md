# Coop fabularny na 3 osoby: plan

Stan na 2026-12-28. **Nic z tego nie jest jeszcze zrobione**, to research i plan do podjęcia później.
Zbadane wersje: Ultra `4936eeda`, JACoop `946d13cd`.

## Decyzja

Wbudować w Ultra warstwę coop z [JACoop](https://github.com/Parricidium/JACoop) (GPLv2, 2–16 graczy, cała kampania).
Nie pisać własnego coopa i nie przenosić fabuły do multiplayera, bo tam skrypty i scenki działają tylko częściowo, a grafika i walka z Ultra by przepadły.

## Zasady gry

- 3 osoby. Główna platforma to Windows x64; wersja na Maca ma się dalej kompilować.
- Mapy lecą po kolei, bez głosowania i bez mapy galaktyki.
- Od początku dostępne wszystkie miecze (pojedynczy, podwójny, dwa), rękojeści, kolory i style.
- Od początku wszyscy mają wszystkie bronie, pełna amunicja na starcie mapy. Bez ekranu wyposażenia.
- Ekrany wyboru miecza w Akademii pominięte, scenki zostają.
- Jeden punkt Mocy za misję dla każdego, wydawany w menu w dowolnej chwili.
- **Powalenie zamiast śmierci:** komu skończy się życie, ten pada na ziemię i może tylko powoli się czołgać i rozglądać. Kolega podchodzi i przytrzymuje E, żeby go podnieść. Przegrana jest dopiero, gdy leżą wszyscy, wtedy wczytuje się ostatni zapis.
- Scenki widzą wszyscy, pomija je tylko host. W scenkach występuje jeden Jaden, z wyglądem hosta.
- Po misji krótkie statystyki, odliczanie i następna mapa.
- Wybór na Taspirze i oba zakończenia bez zmian.
- Gra solo działa jak dotąd, a stare zapisy się wczytują.

### Kolejność map (34)

1. `yavin1` `yavin1b` `academy1` `yavin2`
2. `t1_sour` `t1_surprise` `t1_inter` `t1_fatal` `t1_danger` `t1_rail`
3. `academy2` `hoth2` `hoth3` `academy3`
4. `t2_rancor` `t2_trip` `t2_wedge` `t2_rogue` `t2_dpred`
5. `academy4` `vjun1` `vjun2` `vjun3` `academy5`
6. `t3_rift` `t3_stamp` `t3_hevil` `t3_byss` `t3_bounty`
7. `academy6` `taspir1` `taspir2` `kor1` `kor2`

Mapy t1/t2/t3 kończą się menu (`+ingameMissionSelect`), a nie nazwą mapy, więc kolejność trzeba podać w kodzie. Miejsce: `G_CoopEndNextStep` w `g_coop_endlevel.cpp`. `tier_storyinfo` i `tiers_complete` muszą dalej rosnąć tak jak w oryginale (`target_level_change_use`), bo zależy od nich fabuła. `yavin2` ustawia 1, `t1_inter` ustawia 3, a pominięte ekrany po `academy3` i `academy5` zostawiały 7 i 13.

## Etapy

### 0. Próba zwykłego JACoop
Każdy z Windowsem może zagrać od razu gotową wersję, 1–2 misje. Sprawdzić zabawę, połączenie i scenki. Bez grafiki i walki z Ultra.

### 1. Ultra solo na Windowsie
- Zbudować x64. Baza `d0539df5` kompiluje się na Windowsa w CI JAEnhanced, samej Ultra jeszcze nikt tam nie budował.
- Odpowiedniki `build.sh`, `install.sh`, `test.sh` i launchera, bo obecne są tylko na Maca. Generatory w Pythonie biorą folder gry ze zmiennej `GAME_DIR`.
- Sprawdzić grafikę, dźwięk, walkę, wydajność i przeniesienie zapisów.

### 2. Scalenie JACoop, osobna gałąź
Zacząć dopiero, gdy praca nad walką i shaderami jest zapisana w commitach.
- Baza scalenia: JACoop ma przepisaną historię, więc wskazać ją ręcznie. JACoop `2841e58d` ma to samo drzewo co OpenJK `1a6a6434`, które jest przodkiem `ultra`.
- Nie brać: renderera JACoop i ray tracingu, HUD-u, zmiany folderu zapisów, launchera.
- Próba na kopii: 109 plików scaliło się samo, 28 plików z kodem (59 miejsc) wymaga ręcznej pracy. Samo automatyczne scalenie się nie kompiluje.
- Dopisać do Rend2: `SetAspect2D`, `CoopForgetMissing`, `G2API_ResetRagDoll`.
- Gotowe, gdy solo i stare zapisy działają bez zmian, a dwie kopie gry łączą się na jednym komputerze.

Konflikty, których git nie pokaże:

| Miejsce | Problem |
|---|---|
| Przyciski | `BUTTON_SABERTHROW` = `BUTTON_COOP_REVIVE` = 512; `BUTTON_REPULSE` 1024 koliduje z bitami zoomu. Wysyłane jest 16 bitów, poszerzyć do 32 |
| Moce | wybór Mocy idzie na 4 bitach, a tablica poziomów ma 18 pozycji; JAEnhanced ma więcej Mocy |
| Bronie | JAEnhanced trzyma je w `ps.weapons[]`, JACoop używa `STAT_WEAPONS`. Kompiluje się, ale działa źle |
| Dane po sieci | brak `eFlags2` i `radarIcon`; powerupy na 16 bitach nie mieszczą nowych |
| Miecze | inna kolejność bajtów RGB; brak kryształów, części rękojeści, drugiego koloru i osobnej głowy w opisie wyglądu |
| Menu | kolidujące numery list `0x18`–`0x1e` |
| Configstringi | sprawdzić limit `MAX_CONFIGSTRINGS` razem z `CS_ICONS` |
| Zapisy | pola coop w `entityState` zmieniają format, potrzebny numer wersji i wczytywanie starego |

### 3. Zasady z tego dokumentu i znane błędy
Błędy JACoop: gość traci miecz lub nie może do niego wrócić, na ekranie zostaje napis „You died”, gra wysypuje się pod koniec Taspir 3, działka nie działają u gości, miny niewidoczne u gości, zapis nie działa, gdy host nie żyje, dołączenie w trakcie scenki na początku mapy może ją zawiesić.

Poprawki do wybrania ręcznie:
- [PR #2](https://github.com/Parricidium/JACoop/pull/2): `52a8c407`, `2c0ed7d3` (rękojeści, miny, crashe), `7a60c663` (imiona i paski życia)
- [Awec4/JACoop](https://github.com/Awec4/JACoop), `feat/overhaul`: `bb961d8b` (odrodzenie), `f6c33f40` (działka, miecz, kamera, zapis, przepaście)
- koevetmc/JACoop-1: `ceb4b2e6` (stan miecza przechodzący między mapami), `7292c065` (skalowanie wrogów, jako wzór)

**Nie scalać tych forków w całości.** `sv_status.cpp` domyślnie wysyła dane o rozgrywce na cudzy serwer.

Dodać:
- „czekamy na graczy 2/3” przed przejściem na następną mapę. Teraz ten, kto wbiegnie pierwszy, ciągnie za sobą resztę.
- wspólny start, gdy wszystkim wczyta się mapa
- blokadę dołączania w trakcie scenki

### 4. Walka Ultra dla każdego gracza
- `playerAction` w `code/game/wp_saber.cpp` to jedna zmienna globalna, a warunki `!self->s.number` oznaczają tylko hosta. Potrzebny stan osobny dla każdego gracza.
- `+kick`, `+saber_special` i `+saber_pistol` (`cg_consolecmds.cpp`) działają lokalnie. Trzeba je wysyłać do hosta.
- Dotyczy to bloku, idealnego bloku (także `g_missile.cpp`), kopnięcia, ataku specjalnego, pistoletu, bloku błyskawic, kamery i iskier oraz planowanych dasha i póz bloku.
- Idealny blok gościa sprawdzić przy opóźnieniu sieci, może potrzebować szerszego okna.

### 5. Gra na trzy osoby
Imiona i życie nad kolegami, wrogowie skalowani do liczby graczy, przełącznik `g_coopFriendlyFire`, nowe Moce w menu, polskie napisy.

#### Powalenie i podnoszenie
JACoop ma już (`g_coop.cpp`, `cg_coop.cpp`): leżenie, podnoszenie z paskiem postępu, oznaczenie leżącego kolegi, brak obrażeń od wrogów w trakcie leżenia, ratunek po upadku w przepaść i przegraną drużyny z powrotem do zapisu. Przytrzymanie klawisza „użyj” działa tam obok osobnego klawisza podnoszenia.

Do zmiany:
- **Czołganie.** W JACoop leżący nie może się ruszać. Dodać powolny ruch po ziemi, bez skoku, walki i Mocy, z niskim obrysem postaci. Ruch liczyć tak samo u hosta i gościa, żeby nie szarpało. Czołgający się nie może spaść w przepaść ani uruchamiać przejścia na następną mapę.
- **Animacja.** W `anims.h` nie ma animacji czołgania. Najpierw spróbować spowolnionego `BOTH_SWIMFORWARD` przy ziemi, a jeśli wygląda źle, zrobić własną.
- **Bez wykrwawiania.** JACoop po 60 s zabija leżącego i odradza go po 10 s obok drużyny. U nas leży, aż ktoś go podniesie. Usunąć też poddanie się skokiem.
- **Klawisz E.** Działa od razu przez „użyj”, a drzwi i przyciski są wtedy już zablokowane. Zmienić tylko podpowiedź na ekranie.
- **Lawa, zgniatające drzwi i woda** zabijają leżącego naprawdę. U nas ma trafić, nadal powalony, na ostatnie bezpieczne miejsce, tak jak po upadku w przepaść.
- Na start: podnoszenie 3 s, zasięg jak w JACoop, 40% życia po wstaniu. Puszczenie E lub trafienie ratującego przerywa podnoszenie.

Sprawdzić: leżący w windzie, przy zamykających się drzwiach, w pojeździe, w scence i przy zmianie mapy (tam wszyscy wstają automatycznie) oraz jednoczesne powalenie całej trójki.

### 6. Paczka i pełne przejście
- Jedna paczka, sprawdzanie zgodności wersji. UDP 29070: sieć lokalna, VPN (np. ZeroTier) albo otwarty port.
- Każdy ma własną kopię gry. Tekstury PBR (ok. 5 GB) są lokalne i nie powinny być konieczne.
- Przejść w trzy osoby wszystkie 34 mapy **i każde przejście między nimi**. Szczególnie: Taspir, Vjun, Hoth, pojazdy, działka, scenki, zapis przy martwym hoście, oba zakończenia.

### 7. Outcast wewnątrz Ultra (po skończonym coopie)
Kampania Jedi Outcast uruchamiana na kodzie gry z Academy, więc z grafiką, walką, postaciami i coopem Ultra. Użytkownik ma Outcasta na Steamie. W coopie potrzebuje go każdy gracz.

Sprawdzone w kodzie (`codeJK2/game` względem `code/game`):
- 156 ze 160 typów obiektów z map jest w Academy. Brakuje `waypoint_navgoal_1`, `_2`, `_4`, `_8`.
- 240 z 242 ustawień i zachowań skryptów jest w Academy. Brakuje `SET_FULLNAME` i `SET_MISSION_STATUS_SCREEN`.
- Pliki Academy zawierają modele i definicje Kyle'a, Jan, Luke'a, Lando, Desanna, Tavion, Galaka, Rebornów i szturmowców.
- Droga zapasowa: silnik, gra i Rend2 w wersji dla Outcasta (`BuildJK2SPEngine`, `BuildJK2SPGame`, `BuildJK2SPRdRend2`) kompilują się na Macu arm64. Nikt ich jeszcze nie uruchomił. Ta droga nie daje walki Ultra ani naszego coopa.

Kolejność prac:
1. Próba solo na jednej mapie: `kejim_post`. Animacje, scenki, wrogowie, walka. Można ją zrobić przed coopem, gdy Ultra działa już na Windowsie.
2. Osobny folder na pliki Outcasta i wybór „Academy / Outcast” w menu. Pliki obu gier mają te same nazwy, więc nie mogą leżeć razem.
3. Szkielet i animacje Kyle'a, scenki, brakujące obiekty i polecenia, przejścia między mapami, rozwój Mocy z Outcasta.
4. Coop: własna kolejność map, bez Akademii i punktów za misję.

Ryzyka: animacje i scenki (podobny mod [Jedi Outcast – Academy](https://www.moddb.com/mods/jedi-outcast-academy) musiał użyć szkieletu Kyle'a z Outcasta, a wygląd gracza nie pokazywał się w scenkach). Głos zostaje Kyle'a. Tekstury PBR są zrobione pod Academy. Plików Outcasta nie rozsyłać w paczce.

### 8. Jeden ciąg: Outcast, potem Academy
Decyzja użytkownika: obie gry jako jedna długa kampania, tymi samymi postaciami.
- Kolejność fabularna: Outcast, a po jego ostatniej mapie od razu `yavin1`. Każdą część można też zacząć osobno z menu.
- Na każdego gracza przechodzi wygląd, imię, miecz i Moc. Zapis postępu gracza (`coop_guid`) wspólny dla obu części.
- Propozycja do potwierdzenia: Moc się nie zeruje, a wrogowie w Academy są mocniejsi.
- Miecz i bronie w Outcaście od początku, choć fabularnie Kyle dostaje miecz później. Sprawdzić, czy skrypty map ich nie zabierają i czy nie psuje to scenek.
- W scenkach bohaterem jest postać hosta, a głos zostaje oryginalny: Kyle w Outcaście, Jaden w Academy.
- Technicznie: przejście zmienia zestaw plików gry, więc wszyscy trzej muszą przeładować zasoby i wrócić do tej samej sesji. Zapis musi pamiętać, z której części pochodzi.

Kolejność budowania bez zmian: coop w Academy, Outcast solo, Outcast w coopie, na końcu połączenie.

## Dwa komputery i dwa agenty

- Agent A: host, buduje i scala kod. Agent B: gość na drugim komputerze, pobiera tę samą wersję, dołącza i opisuje, co widzi.
- Kod przechodzi wyłącznie przez git. Repo nie ma jeszcze własnego zdalnego miejsca (jest tylko `upstream` JAEnhanced), więc najpierw potrzebne **prywatne** repo.
- Tylko jeden agent zmienia dany plik. B zgłasza błędy albo pracuje na własnej gałęzi.
- Przed testem oba podają hash commita. Różne wersje = test nieważny.
- Zgłoszenie: mapa, co robił host, co robił gość, co widać u każdego, logi z obu komputerów.
- Rozmowa między agentami: połączone środowiska T3 Code.
- Trzeciego gracza udaje druga kopia gry na jednym z komputerów.

## Czego nie sprawdzono

- Coop nie był uruchamiany. JACoop tylko skompilowano na Macu arm64, bez błędów.
- Nie sprawdzono JACoop z Rend2 ani Ultra na Windowsie.
- Przejście całej kampanii znamy tylko z notatek autora JACoop. Opinii z JKHub i Nexusa nie dało się pobrać.

## Do ustalenia

- Karty graficzne wszystkich trzech komputerów.
- Gdzie trzymać prywatne repo.
- Gra przez internet czy w jednej sieci.
