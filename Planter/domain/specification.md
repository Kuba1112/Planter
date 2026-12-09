# Specyfikacja modułu: `Planter/domain`

## Odpowiedzialność
Logika biznesowa i usługi domenowe aplikacji PlantCare (korzystające z interfejsów Virtual API `air_sensor`, `light_sensor` oraz usług BSP):
- `plant_profile.hpp` – stałe profile roślin w Flashu (`Poinsettia`, `Monstera`, `Succulent`).
- `plant_stats.{hpp,cpp}` – wątkowo bezpieczny akumulator próbek 10-minutowych, histereza dzień/noc oraz ocena dobowego cyklu 24h.
- `settings.{hpp,cpp}` – `UserSettings` (przeliczanie kalibracji surowego ADC ↔ %) i wątkowo bezpieczny `SettingsStore` z zapisem do Flash.
- `telemetry_store.{hpp,cpp}` – chroniony mutexem `TelemetrySnapshot` z najnowszymi odczytami wszystkich czujników.
- `sensor_service.{hpp,cpp}` – nieblokująca orkiestracja pomiarów (`start` + `osDelay` + `read`), 3-próbkowy filtr medianowy dla światła, pomiar gleby i baterii.
- `watering_controller.{hpp,cpp}` – procedura automatycznego podlewania (pompa → wsiąkanie → ponowny odczyt, maks. 3 próby) i zapis znacznika RTC.
- `bthome_service.{hpp,cpp}` – szyfrowanie BTHome v2 (AES-128-CCM), monotoniczny licznik anty-replay (BKP + epoka Flash) i ramkowanie UART z CRC-8.

## Obsługiwane edge case'y
- **Odwrócona lub błędna kalibracja czujnika gleby (`calib_max <= calib_min + 100`):** `UserSettings::sanitizeCalibration()` automatycznie zamienia wartości miejscami przy odwróconej kolejności lub przywraca bezpieczne domyślne (`1400..4065`), eliminując dzielenie przez zero.
- **Indeks profilu rośliny lub próg podlewania poza zakresem:** `plantProfileAt()` i `sanitizeCalibration()` bezpiecznie ograniczają indeksy do `0..kNumPlantProfiles-1` i próg do `0..50%`.
- **Chwilowe cienie/błyski światła oraz przekłamania I2C:** `SensorService::sampleLightMedian()` stosuje 3-punktowy filtr medianowy, a `PlantStatsTracker::recordSample()` odrzuca artefakty spoza zakresu `[-20°C..70°C]`, `>100% RH` i `>100 000 lx`.
- **Histereza dzień/noc:** zmiana stanu wymaga przekroczenia `>15 lx` (dzień) lub `<5 lx` (noc), co zapobiega migotaniu statystyk o zmierzchu.
- **Zimny start po wymianie baterii (replay attack w BTHome / Home Assistant):** `BthomeService::init()` wykrywa utratę rejestrów BKP i przesuwa licznik o pełną epokę (`+1000`) ponad wartość zapisaną w Flashu, gwarantując ścisłą monotoniczność.
- **Ograniczona liczba prób podlewania:** `WateringController::runProcedure()` kończy po maks. 3 próbach nawet przy pustym zbiorniku na wodę, chroniąc pompę przed pracą na sucho.
