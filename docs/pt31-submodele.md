# Pt31: specyfikacja submodeli mechanizmu napędowego i rozrządu

Dokument dla sesji, która modeluje Pt31, i dla sesji, która napisze kod animacji. Opisuje, jak w modelu 3D mają wyglądać ruchome części mechanizmu: nazwy, punkty obrotu, hierarchia i pozycja odniesienia. Kod animacji będzie się na tym opierał, więc nazwy i punkty obrotu z tego dokumentu są wiążące.

## 0. Źródło prawdy

- **Wymiary:** `physics/steam/parameters.h` w `staging` repozytorium MaSzyna-EU07/maszyna (z PR #505). Wymiary rozrządu pochodzą z rysunku 21.04, a cylindra i korbowodu z 21.04, 19.28 i L20.01.
- **Kinematyka:** `physics/steam/valve_gear.cpp`. Animacja będzie wołała ten sam solver co fizyka, więc model musi zgadzać się z tą geometrią, a nie z własnym odczytem rysunku.
- **Rozbieżności:** jeśli rysunek pokazuje coś innego niż `parameters.h`, nie poprawiaj tego po cichu w modelu. Zapisz rozbieżność w sekcji 8 i zgłoś ją. Zmienić trzeba wtedy `parameters.h`, a model dopasować do nowej wartości.

## 1. Układy współrzędnych

### Model MaSzyny
- Jednostki: **metry**.
- **+Z: przód pojazdu** (komin), **+Y: góra**, **X: bok**. Wynika to z kodu pantografów: długość pojazdu jest czytana z Z modelu, a bok z X.
- **Do sprawdzenia na istniejącym modelu MaSzyny:** który znak X to prawa strona. Wpisz wynik do sekcji 8.
- Prawa i lewa strona są liczone **patrząc w kierunku jazdy kominem do przodu**.

### Płaszczyzna mechanizmu, czyli układ fizyki
- Jednostki: **milimetry**.
- Początek układu: **środek osi napędnej**.
- **x: do przodu**, **y: do góry**. Ten sam układ obowiązuje po obu stronach, bo strony różnią się tylko położeniem w bok (X modelu).
- Przeliczenie na model:
  - `Z_modelu = Z_osi_napędnej + x / 1000`
  - `Y_modelu = Y_osi_napędnej + y / 1000`
  - `X_modelu` to płaszczyzna danej części, odczytana z rysunku. Fizyka jest płaska i tego wymiaru nie zna.
- **Oś cylindra leży na wysokości osi napędnej (y = 0) i jest pozioma.** Fizyka tak zakłada. Jeśli na rysunku oś cylindra jest pochylona albo przesunięta w pionie, zgłoś to w sekcji 8 i nie zmieniaj tego w modelu na własną rękę.

### Kąt korby
- 0° oznacza korbę skierowaną do przodu, czyli tłok w przednim martwym punkcie.
- Kąt rośnie tak, jak obracają się koła przy jeździe do przodu. Patrząc z prawej strony, jest to ruch zgodny z ruchem wskazówek zegara: przód, dół, tył, góra.
- **Lewa korba jest opóźniona o 90° względem prawej**, czyli prawa strona wyprzedza.
- Czop korby ma współrzędne `(r·cos c, −r·sin c)`, gdzie r = 350 mm.

## 2. Pozycja odniesienia, w której modelujesz

Wszystkie ruchome części modeluj w jednej, wspólnej pozycji:

| | Prawa strona | Lewa strona |
|---|---|---|
| Kąt korby | **0°** (czop do przodu) | **−90°** (czop do góry) |
| Nastawnica | **0**, czyli położenie środkowe (wał nastawczy 0,586°) | to samo |

W tej pozycji obrót kół w modelu wynosi 0. Kod animacji liczy ruch jako różnicę względem tej pozycji, więc jeśli część będzie gdzie indziej, będzie w złym miejscu przez cały obrót.

## 3. Zasady dla każdego ruchomego submodelu

1. **Jedna sztywna bryła to jeden submodel.** Detale, które się względem niej nie ruszają (śruby, smarowniczki, panewki), mogą być jego dziećmi albo częścią siatki.
2. **Punkt obrotu (origin) submodelu leży dokładnie w osi przegubu** wskazanego w tabeli w sekcji 4. Tolerancja to ±1 mm w płaszczyźnie mechanizmu.
3. **Osie lokalne są równoległe do osi modelu.** Transformacja submodelu może zawierać tylko przesunięcie: bez obrotu, bez skali i bez odbicia lustrzanego. Kod obraca części wokół lokalnej osi X.
4. **Hierarchia jest płaska.** Wszystkie submodele z sekcji 4.2 są bezpośrednimi dziećmi nieruchomej ramy albo kadłuba, a nie dziećmi siebie nawzajem. Wyjątek to części, które obracają się razem z kołem (sekcja 4.1): te są dziećmi koła albo częścią jego siatki.
5. **Nazwy są dokładnie takie jak w tabeli:** ASCII, małe litery, numer strony na końcu, **1 = prawa, 2 = lewa**. Kod będzie czytał prefiksy z `.mmd`, więc później da się je zmienić, ale te nazwy są domyślne.
6. **Nic z mechanizmu nie może być wtopione w siatkę kadłuba ani ramy.**
7. **Warianty LOD:** jeśli istnieją, muszą mieć te same nazwy i punkty obrotu.

## 4. Submodele

### 4.1. Koła (istniejący mechanizm `animwheelprefix:`)

Układ osi Pt31 to 1'D1', czyli 6 osi. Numeracja od przodu:

| Nazwa (prefiks + numer) | Oś | Punkt obrotu |
|---|---|---|
| `<prefiks>1` | toczna przednia | środek osi |
| `<prefiks>2` … `<prefiks>5` | wiązane, 4 osie | środek osi |
| `<prefiks>6` | toczna tylna | środek osi |

- Która z osi wiązanych jest napędna, trzeba odczytać z rysunku zestawieniowego i wpisać do sekcji 8.
- Czopy korb, przeciwwagi i **przeciwkorba** (tylko na kole napędnym) są częścią koła albo jego dziećmi i obracają się razem z nim. Nie dostają osobnej animacji.
- W pozycji odniesienia czopy korb **wszystkich osi wiązanych** stoją tak samo jak czop koła napędnego po tej samej stronie: po prawej **do przodu**, po lewej **do góry**. Zgodność faz sprawdź na rysunku.
- Czop przeciwkorby ma promień 180 mm i jest opóźniony o 96,4594° (96°27'34") względem korby.

### 4.2. Mechanizm (nowe animacje)

Litery przegubów odnoszą się do tabeli w sekcji 5.

| Nazwa | Część | Ruch | Punkt obrotu | Zawiera |
|---|---|---|---|---|
| `wiazar<k>_1`, `wiazar<k>_2` | wiązar, sekcja k licząc od przodu | tylko przesunięcie po okręgu, bez obrotu | czop korby, na którym sekcja jest zaczepiona | sekcję wiązara z panewkami |
| `korbowod1`, `korbowod2` | korbowód | przesunięcie i obrót | **K**, czop korby napędnej | korbowód z obiema główkami |
| `krzyzulec1`, `krzyzulec2` | krzyżulec, tłoczysko i tłok | tylko przesunięcie wzdłuż x | **C**, czop krzyżulca | krzyżulec, tłoczysko, tłok, ewentualny przedłużacz tłoczyska i ramię krzyżulca z czopem **U** |
| `drag_mimosrodowy1/2` | drąg mimośrodowy | przesunięcie i obrót | **E**, czop przeciwkorby | |
| `jarzmo1/2` | jarzmo | tylko obrót | **P**, oś jarzma (czop) | jarzmo z czopem stopy **F** |
| `kamien1/2` | kamień jarzma | przesunięcie i obrót | **B** | |
| `drazek_suwakowy1/2` | drążek suwakowy z ogonem | przesunięcie i obrót | **B** | drążek od **T** przez **B** do **H** |
| `wahacz1/2` | wahacz (dźwignia łącząca) | przesunięcie i obrót | **S**, czop trzonu suwaka | wahacz od **H** przez **S** do **G** |
| `lacznik1/2` | łącznik | przesunięcie i obrót | **U** | łącznik od **G** do **U** |
| `trzon_suwaka1/2` | trzon suwaka, suwak i krzyżulec suwaka | tylko przesunięcie wzdłuż x | **S** | |
| `wieszak1/2` | wieszak (łącznik podnoszący) | przesunięcie i obrót | **A** | wieszak od **A** do **T** |
| `ramie_podnoszace1/2` | ramię podnoszące na wale nastawczym | tylko obrót | **W**, oś wału | |

Uwagi:
- **Wiązary:** sekcje połączone przegubami poruszają się identycznie, bo wszystkie czopy mają tę samą fazę. Każda sekcja to osobny submodel. Liczba sekcji i ich długości pochodzą z rysunku i są równe rozstawom osi.
- **Wał nastawczy** jest jeden, wspólny dla obu stron. Oba ramiona podnoszące mają zawsze ten sam kąt. Sam wał może być nieruchomy albo osobnym submodelem `wal_nastawczy`, który obraca się wokół **W**.
- **Ramię drążka nastawczego** na wale (570 mm) i **drążek nastawczy** do budki na razie są statyczne. Fizyka nie podaje ich położenia kątowego, więc ich animacja to osobny temat.

## 5. Przeguby w pozycji odniesienia

Wartości policzone solverem z `staging` (`valve_gear::follow`) w pozycji z sekcji 2. Współrzędne są w mm w płaszczyźnie mechanizmu, z początkiem w osi napędnej, x do przodu i y do góry.

| | Przegub | Prawa (c = 0°) | Lewa (c = −90°) |
|---|---|---|---|
| **K** | czop korby | 350,0 / 0,0 | 0,0 / 350,0 |
| **E** | czop przeciwkorby | −20,2 / 178,9 | −178,9 / −20,2 |
| **P** | oś jarzma (stała) | 2550,0 / 736,0 | 2550,0 / 736,0 |
| **F** | czop stopy jarzma (drąg mimośrodowy) | 2530,0 / 286,4 | 2349,1 / 333,4 |
| **B** | kamień jarzma, czop drążka suwakowego | 2550,0 / 735,5 | 2550,2 / 736,4 |
| **T** | koniec ogona drążka suwakowego (wieszak) | 2300,0 / 735,5 | 2300,2 / 735,5 |
| **A** | czop ramienia podnoszącego (wieszak) | 2320,0 / 1235,1 | 2320,0 / 1235,1 |
| **W** | oś wału nastawczego (stała) | 1820,0 / 1230,0 | 1820,0 / 1230,0 |
| **H** | głowa wahacza (drążek suwakowy) | 4550,0 / 735,5 | 4550,2 / 744,0 |
| **S** | czop trzonu suwaka | 4595,0 / 620,0 | 4548,1 / 620,0 |
| **G** | stopa wahacza (łącznik) | 4899,9 / −162,7 | 4533,8 / −219,9 |
| **C** | czop krzyżulca, oś tłoczyska | 4150,0 / 0,0 | 3783,8 / 0,0 |
| **U** | czop łącznika na ramieniu krzyżulca | 4150,0 / −192,0 | 3783,8 / −192,0 |

Kąty w tej pozycji, mierzone od poziomu do przodu, dodatnie w górę:

| Element | Prawa | Lewa |
|---|---|---|
| korbowód K→C | 0,000° | −5,285° |
| drąg mimośrodowy E→F | 2,416° | 7,963° |
| jarzmo | 0,000° | −23,975° |
| drążek suwakowy B→H | 0,001° | 0,216° |
| wahacz, odchylenie od pionu | −21,284° | 0,972° |
| łącznik G→U | −177,763° | 177,871° |
| wieszak A→T | −92,287° | −92,265° |
| ramię podnoszące | 0,586° | 0,586° |

Suwak: po prawej stronie jest przesunięty o **+45,0 mm** do przodu od położenia środkowego (to przekrycie 40 mm plus wyprzedzenie 5 mm). Po lewej o **−1,9 mm**.

## 6. Długości: rozstaw przegubów

Wymiary między osiami przegubów z `parameters.h`. Przy sprawdzaniu modelu każdy drąg musi mieć dokładnie taki rozstaw.

| Element | Wymiar [mm] |
|---|---|
| promień korby (K od osi) | 350 |
| korbowód K–C | 3800 |
| przeciwkorba (E od osi) | 180, opóźniona o 96,4594° |
| drąg mimośrodowy E–F | 2552,52 |
| jarzmo: P–F | 450, przy czym F jest cofnięte o 20 mm względem pionu przez P |
| jarzmo: promień łuku kulisy | 2000, środek łuku w H przy suwaku w położeniu środkowym (4550 / 744) |
| drążek suwakowy B–H | 2000 |
| ogon drążka suwakowego B–T | 250, w przedłużeniu H→B |
| wahacz H–S | 124 |
| wahacz S–G | 840 |
| łącznik G–U | 750,52 |
| ramię krzyżulca C–U | 192 (w dół) |
| ramię podnoszące W–A | 500 |
| wieszak A–T | 500 |
| trzon suwaka nad osią cylindra | 620 |
| położenie S przy suwaku w środku | x = 4550 |

## 7. Odbiór modelu

1. Każdy submodel z sekcji 4 istnieje, ma dokładnie podaną nazwę i nie ma obrotu ani skali w transformacji.
2. Punkt obrotu każdego submodelu leży w przegubie z sekcji 5, z tolerancją ±1 mm.
3. Rozstawy przegubów zgadzają się z sekcją 6, z tolerancją ±1 mm.
4. Obrót kół 0 odpowiada sekcji 2: prawy czop do przodu, lewy do góry.
5. Sekcja 8 jest wypełniona.

## 8. Do uzupełnienia przez sesję od modelu

| Pozycja | Wartość | Źródło (rysunek) |
|---|---|---|
| Znak X modelu dla prawej strony | | |
| Numer osi napędnej (od 2 do 5) | | |
| Średnica kół wiązanych | | |
| Rozstawy osi wiązanych, czyli długości sekcji wiązarów | | |
| Liczba sekcji wiązara na stronę | | |
| X modelu, czyli płaszczyzna w bok, każdej części z sekcji 4.2 | | |
| Położenie osi napędnej w modelu (Y, Z) | | |
| Czy oś cylindra jest pozioma i na wysokości osi napędnej | | |
| Zgodność faz czopów wszystkich osi wiązanych | | |
| Rozbieżności między rysunkiem a `parameters.h` | | |
