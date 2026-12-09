# Specyfikacja modułu: `PlanterDrivers/common`

## Odpowiedzialność
Dostarcza wspólne, niezależne od platformy definicje dla całej warstwy driverów (`PlanterDrivers/`):
- `driver_common.h` – ujednolicone kody błędów `driver_status_t` oraz makro `container_of` do odzyskiwania obiektu z interfejsu Virtual API.
- `i2c_bus.h` – kontrakt Virtual API dla magistrali I2C (`struct i2c_bus`, `struct i2c_bus_ops` oraz bezpieczne wrappery `static inline`).

## Obsługiwane edge case'y
- **Wskaźnik `NULL` w wywołaniu interfejsu:** helpery `i2c_bus_write/read/mem_write/mem_read` weryfikują `iface == NULL`, `iface->ops == NULL` oraz `ops->fn == NULL`, zwracając `DRIVER_STATUS_EINVAL` bez dereferencji `NULL`.
- **Niezależność od kolejności pól w strukturze adaptera:** `container_of` wylicza przesunięcie przez `offsetof` w czasie kompilacji, dzięki czemu pole interfejsu `base` nie musi być pierwszym polem struktury.
- **Zgodność z C++:** nagłówki zawierają strażniki `extern "C"`, umożliwiając bezpośrednie inkludowanie z warstwy aplikacji w C++.
