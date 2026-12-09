# Specyfikacja modułu: `PlanterDrivers/TSL25911`

## Odpowiedzialność
Nieblokujący sterownik czujnika natężenia światła AMS TSL25911:
- `tsl25911_proxy.{h,c}` – Hardware Proxy obsługujący weryfikację ID urządzenia (`0x50`), marshaling rejestru `CONTROL` (gain + czas integracji), włączanie/wyłączanie zasilania ALS oraz unmarshaling kanałów CH0/CH1 do luksów w arytmetyce stałoprzecinkowej.
- `tsl25911_adapter.{h,c}` – Hardware Adapter implementujący Virtual API `light_sensor`.
- `light_sensor.h` – nieblokujący interfejs Virtual API (`start` + `read`) dla dowolnego czujnika światła.

## Obsługiwane edge case'y
- **Niewłaściwy układ na magistrali I2C:** `tsl25911_proxy_configure()` odczytuje rejestr ID i zwraca `DRIVER_STATUS_EID`, jeśli nie wynosi `0x50`.
- **Ochrona przed ujemnymi wartościami luksów i dzieleniem przez zero:** przy dużym udziale IR lub błędnych parametrach równania przeliczeniowego wynik jest przycinany do `0`, a `cpl_x1000 <= 0` bezpiecznie zwraca `0`.
- **Wyłączanie czujnika mimo błędu odczytu:** `tsl25911_adapter_read()` zawsze wywołuje `tsl25911_proxy_disable()` po próbie odczytu, aby nie zostawić oscylatora ALS włączonego przy błędzie I2C.
- **Margines czasu integracji:** adapter dodaje `TSL25911_INTEGRATION_MARGIN_MS` (20 ms) do czasu integracji zwracanego przez `start()`, zapobiegając odczytowi niegotowego rejestru ADC.
- **Walidacja argumentów i stanu:** sprawdzanie `NULL`, zakresu adresów I2C (`0x08..0x77`), poprawności enumów gain/integration time oraz stanu inicjalizacji.
