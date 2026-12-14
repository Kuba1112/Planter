# Planter 🪴

### The aim of the project is to build battery-powered device that controls environment conditions around houseplants with auto-watering function. It can be also connected to Home assistant server and transfer data through Bluetooth Low Energy.

### Features 🚀
- Current **temperature & air humidity & soil moisture** percentage values.
- **Automatic soil watering** when dry level detected (level set by user).
- **24h cycle analysis** for appropriate conditions. Growing database of supported plant species.
- **Light intensity** live preview in lux.
- **Home Assistant integration** over Bluetooth Low Energy - temperature, air humidity, soil moisture and battery level are sent every 15 s as **encrypted BTHome v2** packets.
- **Auto sleep** after 20 s of user inactivity on every screen and menu.
- **Long lasting battery** with USB-C charging option.

### Technical Details 👾
- System based on **STM32F1** microcontroller with ARM-Cortex-M3 32-bit RISC core.
- **Capacitive soil moisture sensor** that triggers **DC 3-5 V mini  water pump** when low soil moisture detected.
- **SHT40** temperature and air humidity sensor.
- **TSL25911** light intensity sensor.
- **1.6'' LCD** for user-friendly interface.   
- **Raytac MDBT42T (nRF52805)** BLE module running **Zephyr RTOS** - UART to BLE bridge that wakes up only to broadcast data.
- **AES-128-CCM** encrypted telemetry, encryption key kept outside the repository in `.env` file.
- **Low energy consumption** optimalization for long-lasting battery powering - STM32 sleeps in **STOP mode** with RTC wakeup every 15 s, BLE module sleeps in **System OFF** mode between transmissions.
- Software created using **FreeRTOS** micro-kernel.
- **Custom 4-layer PCB** designed in Altium Designer.  

### Controls 🎮
- `A` button -> **24h analysis** screen, then `C` -> **light intensity** screen.
- `B` button -> **details** screen (battery voltage & percentage, time since last watering).
- `C` button -> **settings** menu. Click to edit selected option, hold to save and exit.
- Any button wakes the device up from sleep.


### Device setup 🤖
1. Get your new potted plant then go to `Settings`. 
2. Select `Plant > [species]` for suitable 24h cycle analysis.
3. Select `Callibraion` and then take dry and wet soil callibrating measurements.
3. Wait for first soil dry out, and when you decide it is appropriate moment for plant watering just go to  `Settings > Set Watering Point`. 
4. Now device will always water your plant at chosen soil humidity percentage and you can always check its conditions. All you need to do is make sure water is provided for water pump!

### Home Assistant setup 🏠
1. Copy `.env.example` to `.env` and set your own 128-bit key in `BTHOME_BINDKEY` (32 hex chars). You can generate one with `python -c "import secrets; print(secrets.token_hex(16))"`.
2. Build and flash STM32 firmware (CMake). Build fails with clear message if the key is missing.
3. Build `BLE_module` in nRF Connect for VS Code (board `nrf52dk/nrf52805`) and flash it e.g. with Raspberry Pi Pico as debug probe: `pyocd flash -t nrf52805_xxaa build/BLE_module/zephyr/zephyr.hex`.
4. Make sure Home Assistant has Bluetooth adapter or ESPHome Bluetooth proxy in range of the device.
5. Go to `Settings > Devices & services`, Home Assistant will discover **BTHome** device `PLNT`. Click `Configure` and paste the same key as in `.env`.
6. Temperature, air humidity, soil moisture and battery sensors are now available in Home Assistant!

### First prototype 
<table border="0">
  <tr>
    <td><img src="https://github.com/user-attachments/assets/2c7e1b37-ecd7-4d7e-af04-37477bce8162" width="400" alt="Planter 1"></td>
    <td><img src="https://github.com/user-attachments/assets/0c07f65e-2f88-4aee-a04d-450c1952be42" width="400" alt="Planter 2"></td>
  </tr>
</table>


### Planter v1.0 - PCB version

<table border="0">
  <tr>
    <td><img src="https://github.com/user-attachments/assets/2463f6fe-d5a0-47f0-a87f-885654845808" width="400" alt="Planter 1"></td>
    <td><img src="https://github.com/user-attachments/assets/e1fa6546-c123-42e0-8a53-2252f291b174" width="400" alt="Planter 2"></td>
  </tr>
</table>

### Planter v2.0 - Home assistant version

<table border="0">
  <tr>
    <td><img src="docs/imgs/pcb2.png" width="400" alt="Planter 1"></td>
    <td><img src="docs/imgs/pcb2-1.png" width="400" alt="Planter 2"></td>
  </tr>
</table>

Various **Home Assistant views** available, adequate for varius parameter values:


<table border="0">
  <tr>
    <td><img src="docs/imgs/HA-icon2.png" width="400" alt="Planter 1"></td>
    <td><img src="docs/imgs/HA-icon3.png"width="400" alt="Planter 2"></td>
  </tr>
</table>





