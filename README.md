# Planter 🪴

### The aim of the project is to build multi-functional, battery-powered, smart-home device with automatic plant watering functionality.

### Features 🚀
- **Capacitive soil moisture sensor** that triggers **DC 3-5 V mini  water pump** when low soil moisture detected.
- **BME280 temperature and air humidity sensor** to track room conditions.
- **1.6'' LCD** for user-friendly interface that can be 
controlled with buttons.   
- **Low energy consumption** optimalization for long-lasting battery powering.

### Detail description and fun facts 👾
- **Bare-metal C** programmed on **STM32** microcontroller with ARM-Cortex-M3 32-bit RISC core
- **STM32F103C8TX** doesn't provide EEPROM memory - device settings set by user have to be stored in FLASH. 
- **Device sleep mode** turns on after 60 seconds of inactivity, MCU wakes up for sensors measurement triggered by RTC clock. Device goes **active mode** with LCD on, after the button is pressed. 


### How self watering procedure works 🤖
1. Get your new potted plant then go to `Settings > Callibration`. 
2. Take dry and wet soil callibrating measurements.
3. Wait for first soil dry out, and based on your preference set watering point by `Settings > Set Watering Point`. You can also set watering instensity `Settings > Set Watering Time [s]`.
4. Now device will always water your plant at chosen soil humidity percentage. All you need to do is make sure water is provided for water pump! 
