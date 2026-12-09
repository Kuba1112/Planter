# Specyfikacja modułu: `Planter/bsp`

## Odpowiedzialność
Warstwa *Board Support Package* dla płytki PlantCare na STM32F103C8 (jedyna warstwa w `Planter/` zależna od STM32 HAL i konkretnych pinów GPIO):
- `stm32_i2c_bus.{hpp,cpp}` – implementacja C Virtual API `struct i2c_bus` nad `HAL_I2C_*` z synchronizacją `rtos::Mutex`.
- `power_control.{hpp,cpp}` – szyna zasilania czujników, nieużywane piny PC/PD jako Analog, odczyt licznika RTC, alarm RTC i tryb `STOP`.
- `soil_adc.{hpp,cpp}` – pomiar ADC gleby (CH7, 16 próbek) i obsługa progu watchdoga analogowego `HTR`.
- `battery_adc.{hpp,cpp}` – pomiar napięcia baterii niezależny od `VDDA` (`VREFINT` + CH2) oraz krzywa rozładowania Li-Po (LUT w Flashu).
- `pump_actuator.{hpp,cpp}` – sterowanie pompą przez PWM (`TIM2 CH4`) z miękkim startem (soft-start).
- `flash_storage.{hpp,cpp}` – zapis i odczyt ostatniej strony Flash (`0x0800FC00`) dla ustawień i epoki licznika BLE.
- `ble_uart.{hpp,cpp}` – transmisja ramek po `USART1` DMA, sterowanie pinami `RF_RST`/`RF_WAKEUP`/`RF_UART_PD` i obsługa rejestrów backup RTC (`BKP_DR1/DR2`).
- `buttons.{hpp,cpp}` – odczyt i debouncing przycisków active-low (`BUTTON_A/B/C`).

## Obsługiwane edge case'y
- **Nieskończona pętla ISR alarmu RTC na STM32F1:** `PowerControl::handleRtcAlarmIrq()` ręcznie czeka na bit `RTOFF` (z ograniczonym limitem iteracji) przed i po wyczyszczeniu `RTC_CRL_ALRF` oraz `EXTI17`.
- **Rozerwany odczyt 32-bitowego licznika RTC (`CNTH`/`CNTL`):** `rtcCounter()` synchronizuje `RSF` i powtarza odczyt do zgodności `high1 == high2` (z górnym limitem pętli).
- **Wykasowana pamięć Flash (`0xFFFF` / `0xFFFFFFFF`):** `FlashStorage::load()` wykrywa pustą stronę i zwraca `false`; `save()` działa w `rtos::CriticalSection` i zawsze wywołuje `HAL_FLASH_Lock()`.
- **Przełączanie kanałów ADC (`VREFINT` ↔ `CH2` ↔ `CH7`):** odrzucenie pierwszej próbki po zmianie kanału, ochrona przed `vref_raw == 0`, przywracanie kanału `CH7` po pomiarze baterii.
- **Zacięty przycisk w menu:** `Buttons::consumeClick()`, `measureHoldMs()` i `waitRelease()` mają stałą górną granicę czasu (Reguła 2 Power of Ten), więc wciśnięty przycisk nigdy nie zablokuje na stałe taska GUI.
- **Wybudzenie nRF52805 z System OFF:** `BleUart::transmitFrame()` chroni bufor DMA mutexem, wysyła 5 ms impuls `RF_WAKEUP`, czeka 200 ms na boot Zephyra, transmituje po DMA z timeoutem i izoluje linie UART (`RF_UART_PD = LOW`).
