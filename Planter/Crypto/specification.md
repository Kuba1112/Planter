# Specyfikacja modułu: `Planter/Crypto`

## Odpowiedzialność
Niskopoziomowa kryptografia w czystym C (bez dynamicznej alokacji pamięci) używana do szyfrowania ramek telemetrycznych BTHome v2:
- `aes.{h,c}` – implementacja AES-128 (ECB/CTR).
- `aes_ccm.{h,c}` – tryb uwierzytelnianego szyfrowania AES-128-CCM z 13-bajtowym nonce i 4-bajtowym tagiem MIC zgodnym ze specyfikacją BTHome v2.

## Obsługiwane edge case'y
- **Szyfrowanie w miejscu (in-place):** `AES_CCM_Encrypt()` szyfruje bufor wejściowy bez alokacji pomocniczych buforów na stercie.
- **Zgodność z C++:** oba nagłówki posiadają strażniki `extern "C"`, dzięki czemu `domain::BthomeService` linkuje się z nimi bez błędów name-manglingu.
- **Dowolna długość payloadu niebędąca wielokrotnością 16 B:** padding ostatniego bloku CBC-MAC oraz obcinanie strumienia klucza CTR obsługują krótkie ramki telemetryczne (np. 11 B).
