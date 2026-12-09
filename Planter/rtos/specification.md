# Specyfikacja modułu: `Planter/rtos`

## Odpowiedzialność
Cienkie, bezkosztowe (header-only) wrappery C++ nad CMSIS-RTOS v2 oraz sekcją krytyczną Cortex-M3:
- `mutex.hpp` – klasy `rtos::Mutex`, `rtos::LockGuard` (RAII) oraz `rtos::CriticalSection` (RAII na rejestrze `PRIMASK`).
- `task_flags.hpp` – silnie typowane flagi wątków (`GuiFlag`, `WateringFlag`, `BleFlag`) oraz szablon `rtos::ThreadFlags<FlagEnum>`.

## Obsługiwane edge case'y
- **Wyjście z funkcji na błędzie z zablokowanym mutexem:** `rtos::LockGuard` gwarantuje zwolnienie mutexa w destruktorze na każdej ścieżce wyjścia.
- **Wywołanie `Mutex::lock()` przed startem schedulera (`handle_ == nullptr`):** bezpiecznie zwraca `true` bez dereferencji niezainicjalizowanego uchwytu.
- **Zagnieżdżone sekcje krytyczne:** `rtos::CriticalSection` zapisuje poprzednią wartość `PRIMASK` i przywraca ją w destruktorze (nie włącza bezwarunkowo `__enable_irq()`).
- **Błędy/timeouty `osThreadFlagsWait`:** `ThreadFlags::waitAny()` odfiltrowuje `osFlagsErrorTimeout` oraz bity błędu `osFlagsError`, zwracając `0`.
- **Wywołanie `ThreadFlags::set()` z ISR lub przed `bind()`:** bezpieczne wywołanie `osThreadFlagsSet` tylko gdy uchwyt wątku jest niezerowy.
