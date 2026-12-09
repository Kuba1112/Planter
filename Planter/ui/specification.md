# Specyfikacja modułu: `Planter/ui`

## Odpowiedzialność
Warstwa prezentacji i jedyny właściciel wyświetlacza OLED (korzysta wyłącznie z interfejsu Virtual API `struct display*` z `PlanterDrivers/SH1106/display.h`):
- `graphics.{h,c}` – tablice fontu `Font5x8` i bitmap 64×64 w pamięci Flash.
- `display_renderer.{hpp,cpp}` – renderowanie znaków, napisów, bitmap i statycznych układów ekranów (Home, Watering, Soaking, Details).
- `ui_controller.{hpp,cpp}` – pełna obsługa ekranów i interaktywnych menu (`Home`, `Details`, `24H Analysis`, `Light Lux`, `Settings`, `Calibration`, `Watering`, `Sleep`).

## Obsługiwane edge case'y
- **Napisy bez terminatora `\0` lub znaki spoza ASCII 32..127:** `DisplayRenderer::printString()` ma stały limit `kMaxStringLen = 24` (Reguła 2 Power of Ten), a `printChar()` bezpiecznie ignoruje znaki sterujące.
- **Timeout bezczynności w menu i na pod-ekranach:** każdy ekran (`Details`, `Data`, `Light Lux`, `Settings`, `AskCalibration`) wychodzi po `kInactivityTimeoutMs` (20 s), zwracając `timed_out = true`, aby urządzenie mogło natychmiast przejść w tryb snu zamiast blokować usypianie.
- **Przerwanie kalibracji przez timeout (120 s):** `runCalibration()` przywraca poprzedni próg watchdoga ADC (`HTR`), nie nadpisuje poprzedniej kalibracji i wyświetla komunikat `"Calibration cancelled"`.
- **Wyłączenie watchdoga ADC na czas kalibracji:** zapobiega przypadkowemu uruchomieniu pompy, gdy użytkownik trzyma sondę w powietrzu podczas pomiaru DRY.
- **Zapis ustawień przy wyjściu przez timeout:** edycje w `Settings` są zapisywane do Flasha zarówno przy przytrzymaniu `BUTTON_C` (>= 1 s), jak i przy wyjściu z bezczynności.
