# Specyfikacja modułu: `Planter/ui`

## Odpowiedzialność
Warstwa prezentacji i jedyny właściciel wyświetlacza OLED (korzysta wyłącznie z interfejsu Virtual API `struct display*` z `PlanterDrivers/SH1106/display.h`):
- `assets.hpp` – stałe tablice `constexpr` we Flashu: font `5x8`, pogrubiony font cyfrowy `8x14` oraz zestaw ikon `12x12` (termometr, kropla, gleba, słońce, zegar, pompa).
- `display_renderer.{hpp,cpp}` – renderer oparty o 1 KB framebuffer (`128x64`) z maską zmienionych stron `dirty_pages_`, prymitywami 1-pikselowymi (`setPixel`, linie, prostokąty, zaokrąglone ramki, ikony), typografią z wyrównaniem (`Left`/`Center`/`Right`) i widżetami UI (`drawStatusBar`, `drawBatteryIcon`, `drawProgressBar`, `drawMenuItem`).
- `ui_controller.{hpp,cpp}` – pełna obsługa ekranów i interaktywnych menu (`Home`, `Details`, `24H Analysis`, `Light Lux`, `Settings`, `Calibration`, `Watering`, `Soaking`, `Sleep`).

## Obsługiwane edge case'y
- **Przycinanie współrzędnych (clipping):** `setPixel(x, y, mode)` bezpiecznie odrzuca współrzędne poza `0..127 × 0..63`, więc żadna linia, ramka, ikona ani tekst nie wyjdzie poza tablicę framebuffera.
- **2-pikselowy offset matrycy SH1106:** `flush()` automatycznie wysyła strony od kolumny `kSh1106ColOffset = 2`, centrując obszar `128x64` w 132-kolumnowej pamięci GDDRAM.
- **Napisy `NULL`, bez terminatora `\0` lub znaki spoza ASCII 32..127:** pętle tekstowe są ograniczone stałym limitem `kMaxStringLen = 24` (Reguła 2 Power of Ten), a nieobsługiwane znaki są bezpiecznie ignorowane.
- **Wartości procentowe > 100%:** `drawBatteryIcon()` i `drawProgressBar()` przycinają `pct` do `[0, 100]`, zapobiegając przepełnieniu paska poza ramkę.
- **Timeout bezczynności w menu i na pod-ekranach:** każdy ekran (`Details`, `Data`, `Light Lux`, `Settings`, `AskCalibration`) wychodzi po `kInactivityTimeoutMs` (20 s), zwracając `timed_out = true`, aby urządzenie mogło natychmiast przejść w tryb snu.
- **Przerwanie kalibracji przez timeout (120 s):** `runCalibration()` przywraca poprzedni próg watchdoga ADC (`HTR`), nie nadpisuje poprzedniej kalibracji i wyświetla ekran `"Calibration cancelled"`.
- **Wyłączenie watchdoga ADC na czas kalibracji:** zapobiega przypadkowemu uruchomieniu pompy podczas pomiaru DRY w powietrzu.
