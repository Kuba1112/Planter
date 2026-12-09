# Specyfikacja modułu: `PlanterDrivers/SH1106`

## Odpowiedzialność
Sterownik monochromatycznego kontrolera OLED SH1106 (132×64, adresowanie stronicowe) z zachowaniem zasady SRP (bez fontów i logiki UI):
- `sh1106_proxy.{h,c}` – Hardware Proxy obsługujący sekwencję inicjalizacyjną (w Flashu `.rodata`), czyszczenie GDDRAM, ustawianie kursora, transfer bloków danych pikselowych, kontrast oraz tryby `sleep`/`wakeup`.
- `sh1106_adapter.{h,c}` – Hardware Adapter implementujący Virtual API `display`.
- `display.h` – interfejs Virtual API dla monochromatycznego wyświetlacza stronicowego.

## Obsługiwane edge case'y
- **Współrzędne poza ekranem:** `sh1106_marshal_cursor()` odrzuca `page >= 8` lub `col >= 132` kodem `DRIVER_STATUS_ERANGE` przed wysłaniem jakichkolwiek bajtów po I2C.
- **Pusty lub zbyt duży bufor danych:** `sh1106_proxy_write_data()` odrzuca `data == NULL`, `len == 0` oraz `len > SH1106_NUM_COLS` (`DRIVER_STATUS_EINVAL`).
- **Propagacja błędów I2C (Reguła 7 Power of Ten):** każda komenda w sekwencji inicjalizacyjnej, `clear()`, `set_cursor()` i `set_contrast()` sprawdza kod powrotu i natychmiast przerywa operację przy błędzie magistrali.
- **Częściowo nieudana inicjalizacja:** jeśli `sh1106_proxy_clear()` wewnątrz `configure()` zawiedzie, flaga `is_initialized` jest cofana na `false`.
- **Bezpieczne wyłączenie w `deinit()`:** wysyła komendę `Display OFF (0xAE)` przed wyzerowaniem struktury obiektu.
