# PZ_Projekt_AI – wielowątkowe obliczanie liczby π

Projekt realizowany w ramach przedmiotu **Programowanie zaawansowane** na Akademii Nauk Stosowanych w Nowym Sączu, w roku akademickim 2026/2027.

**Autor:** Piotr Majchrzak

## Opis projektu

Celem projektu jest numeryczne wyznaczenie wartości liczby π oraz analiza wpływu liczby wątków na czas wykonywania obliczeń. Program napisano w C++17, natomiast automatyzację pomiarów i generowanie wykresów zrealizowano w Pythonie.

Wartość π obliczana jest metodą prostokątów środkowych na podstawie całki:

$$\pi = \int_0^1 \frac{4}{1+x^2}\,dx$$

## Funkcjonalności

- Wielowątkowe obliczenia z wykorzystaniem `std::thread` i wyrażeń lambda.
- Konfigurowalna liczba podziałów oraz od 1 do 50 wątków.
- Pomiar czasu za pomocą `std::chrono::steady_clock`.
- Automatyczne wykonywanie pomiarów i obliczanie błędu bezwzględnego.
- Zapis wyników do CSV, wznawianie pomiarów i generowanie wykresów.
- Dokumentacja kodu w formacie Doxygen.

## Technologie i wymagania

- C++17 oraz kompatybilny kompilator (np. GCC lub Clang).
- CMake 3.16 lub nowszy.
- Python 3 i Matplotlib (`>=3.6,<4`).
- Git – kontrola wersji.
- GPT-6.2 oraz Gemini 4 Hydrogen – wsparcie projektowania i analizy kodu.

## Struktura projektu

```text
PZ_Projekt_AI/
├── src/
│   └── main.cpp
├── scripts/
│   └── benchmark.py
├── results/
│   ├── results.csv
│   ├── results_quick.csv
│   └── benchmark.png
├── Wytyczne/
│   └── zadanie5.pdf
├── CMakeLists.txt
├── requirements.txt
└── README.md
```

## Kompilacja i uruchomienie

Polecenia należy wykonywać w katalogu głównym projektu (macOS/Linux).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Uruchomienie programu dla 100 milionów podziałów i 8 wątków:

```bash
./build/PiCalculator 100000000 8
```

Składnia: `./build/PiCalculator <intervals> <threads>`.

## Benchmark

Instalacja zależności w środowisku wirtualnym:

```bash
python3 -m venv .venv
source .venv/bin/activate
python3 -m pip install -r requirements.txt
```

Pełny benchmark:

```bash
python3 scripts/benchmark.py
```

Badanie obejmuje 100 milionów, 1 miliard oraz 3 miliardy podziałów, każdorazowo dla 1–50 wątków. Domyślnie wykonywany jest jeden pomiar każdej konfiguracji (150 pomiarów). Skrypt pomija konfiguracje już zapisane w CSV. Aby wykonać pomiary od początku, należy wcześniej przenieść istniejący plik wyników poza jego domyślną lokalizację.

| Polecenie | Zastosowanie |
|---|---|
| `python3 scripts/benchmark.py --quick` | Szybki benchmark dla mniejszych liczb podziałów |
| `python3 scripts/benchmark.py --repeats 3` | Trzy powtórzenia każdej konfiguracji, z uwzględnieniem zapisanych pomiarów |
| `python3 scripts/benchmark.py --timeout 120` | Limit czasu pojedynczego uruchomienia w sekundach |
| `python3 scripts/benchmark.py --plot-only` | Generowanie wykresu z istniejących wyników |

## Wyniki badań

![Wykres czasów wykonania](results/benchmark.png)

Najkrótsze czasy z pełnego benchmarku:

| Liczba podziałów | Liczba wątków | Czas [s] | Przyspieszenie względem 1 wątku |
|---:|---:|---:|---:|
| 100 000 000 | 48 | 0,008644 | 6,73× |
| 1 000 000 000 | 15 | 0,081862 | 6,61× |
| 3 000 000 000 | 29 | 0,240730 | 6,77× |

Wyniki pokazują, że zwiększanie liczby wątków nie zawsze prowadzi do skrócenia czasu wykonania. Ponieważ każda konfiguracja została zmierzona jednokrotnie, wyniki nie pozwalają oszacować zmienności pomiarów.

## Wykorzystanie sztucznej inteligencji

W projekcie wykorzystano GPT-6.2 (OpenAI) do wsparcia opracowania rozwiązania i analizy teoretycznej oraz Gemini 4 Hydrogen (Google DeepMind) do niezależnej analizy poprawności kodu. Odpowiedzi modeli zestawiono z implementacją i wynikami badań wydajnościowych.

## Dokumentacja

Dokumentacja projektowa została opracowana w LaTeX i obejmuje wymagania, analizę problemu, projektowanie, implementację oraz wnioski. Zawiera również prompty, odpowiedzi modeli AI i analizę wyników benchmarku.
