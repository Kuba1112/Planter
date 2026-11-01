# BLE Module Firmware (Zephyr RTOS for Nordic nRF52805)

Oprogramowanie dla modułu **Raytac MDBT42T (Nordic nRF52805)** realizujące ultra-energooszczędny mostek **UART -> BLE BTHome v2 Broadcaster** dla Home Assistanta.

---

## Jak działa oprogramowanie
1. **Wybudzenie:** Moduł budzi się z trybu głębokiego snu **System OFF (0.3 µA)** po otrzymaniu impulsu na pinie `RF_WAKEUP` (P0.20).
2. **Odbiór ramki UART:** Odbiera z STM32 zaszyfrowaną ramkę BTHome `[0xAA] [LEN] [PAYLOAD...] [CRC8] [0x55]`.
3. **Nadawanie BLE:** Wkłada payload do Service Data UUID `0xFCD2` i nadaje serię pakietów rozgłoszeniowych na kanałach 37, 38, 39 przez ~30 ms.
4. **Uśpienie:** Natychmiast usypia rdzeń do trybu **System OFF (0.3 µA)**.



