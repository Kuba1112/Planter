# Specyfikacja modułu: `PlanterDrivers/SHT4x`

## Odpowiedzialność
Nieblokujący sterownik czujnika temperatury i wilgotności powietrza Sensirion SHT4x:
- `sht4x_proxy.{h,c}` – Hardware Proxy obsługujący komendy I2C (soft reset, pomiar High/Medium/Low), weryfikację CRC-8 oraz konwersję surowych ramek na format prezentacji (`sht4x_data`).
- `sht4x_adapter.{h,c}` – Hardware Adapter udostępniający proxy przez interfejs `air_sensor`.
- `air_sensor.h` – nieblokujący interfejs Virtual API (`start` + `read`) dla dowolnego czujnika powietrza.

## Obsługiwane edge case'y
- **Błąd sumy kontrolnej CRC-8:** niezależna weryfikacja CRC-8 (wielomian `0x31`, init `0xFF`) dla bajtów temperatury i wilgotności; niezgodność zwraca `DRIVER_STATUS_ECRC` bez modyfikacji struktury wyjściowej.
- **Saturacja wilgotności poza zakresem 0–100%:** wynik obliczeń fizycznych SHT4x może lekko wyjść poniżej 0% lub powyżej 100% — wartość jest przycinana (*clamping*) do `[0, 100]`.
- **Błędny adres I2C lub tryb precyzji:** `sht4x_proxy_configure()` odrzuca adresy spoza zakresu 7-bit (`0x08..0x77`) oraz nieznane wartości `enum sht4x_precision` (`DRIVER_STATUS_EINVAL`).
- **Wywołanie przed konfiguracją lub z `NULL`:** wszystkie funkcje sprawdzają `self == NULL`, `out == NULL` oraz flagę `is_initialized` (`DRIVER_STATUS_ESTATE`).
- **Nieblokujący reset:** `sht4x_proxy_configure()` nie wywołuje delayu — wymagany czas stabilizacji po resecie jest jawnie wyeksponowany jako `SHT4X_RESET_DELAY_MS`.
