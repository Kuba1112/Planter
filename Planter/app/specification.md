# Specyfikacja modułu: `Planter/app`

## Odpowiedzialność
Kompozycja całego systemu, koordynacja stanów urządzenia, pętle wątków FreeRTOS oraz cienki mostek `extern "C"` dla kodu CubeMX w `Core/Src/main.c`:
- `system_coordinator.hpp` – wątkowo- i ISR-bezpieczna maszyna stanów (`Awake`, `Watering`, `Sleeping`).
- `app.{hpp,cpp}` – statyczny obiekt `App` łączący wszystkie warstwy (zero alokacji na stercie) oraz implementacje 5 wątków: `InitTask`, `SensorsTask`, `GuiTask`, `WateringTask`, `BleTask`.
- `app_bridge.{h,cpp}` – funkcje `extern "C"` (`App_EarlyInit`, `App_InitRtos`, `Start*Task`, `App_OnButtonIrq`, `App_OnAdcWatchdogIrq`, `HAL_RTC_AlarmAEventCallback`).

## Obsługiwane edge case'y
- **Wybudzanie z trybu `Sleeping` przez przycisk (EXTI):** `onButtonIrq()` w sekcji krytycznej przełącza `Sleeping → Awake` i wysyła wyłącznie flagę `GuiFlag::Wakeup` (pierwsze kliknięcie budzi ekran, nie otwiera przypadkowo menu).
- **Przyciski podczas podlewania:** `GuiTask` ignoruje i czyści flagi przycisków, gdy `coordinator_.isWatering()` jest `true`, utrzymując odświeżony timer aktywności.
- **Jeden właściciel ekranu podczas podlewania:** `WateringTask` nie rysuje po OLED-zie — zmienia tylko fazę w `WateringController`, a `GuiTask` renderuje ekran `Watering`/`Soaking` i wraca do `Home` po zakończeniu.
- **Brak wyścigu o UART DMA podczas snu:** `BleTask` wysyła telemetrię wyłącznie gdy urządzenie jest `Awake` i nie podlewa; w trybie snu wysyła `SensorsTask`, a dodatkowo `BleUart` chroni transfer mutexem.
- **Brak wejścia w tryb STOP podczas podlewania:** gdy `SensorsTask` w oknie snu wykryje suchą glebę, wybudza system, sygnalizuje `WateringTask` i nie wywołuje `enterStopMode()`.
