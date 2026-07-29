# Planter 🪴

### The aim of the project is to build multi-functional, battery-powered, smart-home device with automatic plant watering functionality. You just need to put betteries in and go through quick callibration.

### Features 🚀
- **Capacitive soil moisture sensor** that triggers **DC 3-5 V mini  water pump** when low soil moisture detected.
- **BME280 temperature and air humidity sensor** to track room conditions.
- **1.6'' LCD** for user-friendly interface that can be 
controlled with buttons.   
- **Low energy consumption** optimalization for long-lasting battery powering.

### Details 👾
- **Bare-metal C** programmed on **STM32** microcontroller with ARM-Cortex-M3 32-bit RISC core 
- Device goes into **sleep mode** after user inactivity is detected to provide long lasting battery powering. Goes back to **active mode** after button wakeup.

    #### LCD Views 

- **Home view** informs user about room conditions (temperature and air humidity) & soil moisture percentage level.
- **Details view** contains time that has passed from last plant watering & information about battery voltage. 
- **Settings view** lets user enter device callibration and change watering settings.

### How self watering procedure works 🤖
1. Get your new potted plant then go to `Settings > Callibration`. 
2. Take dry and wet soil callibrating measurements.
3. Wait for first soil dry out, and when you decide it is appropriate moment for plant watering just go to  `Settings > Set Watering Point`. 
4. Now device will always water your plant at chosen soil humidity percentage. All you need to do is make sure water is provided for water pump!

### First prototype 
<table border="0">
  <tr>
    <td><img src="https://github.com/user-attachments/assets/2c7e1b37-ecd7-4d7e-af04-37477bce8162" width="400" alt="Planter 1"></td>
    <td><img src="https://github.com/user-attachments/assets/0c07f65e-2f88-4aee-a04d-450c1952be42" width="400" alt="Planter 2"></td>
  </tr>
</table>



### Planter v1.0 - PCB version
Designed 4-layer PCB with new device features.
- Switched to **SHT40** temperature & humidity sensor
- Added **TSL 25911** light intensity sensor 
- Possibility of **battery charging** through USB-C port 

<table border="0">
  <tr>
    <td><img src="https://github.com/user-attachments/assets/2463f6fe-d5a0-47f0-a87f-885654845808" width="400" alt="Planter 1"></td>
    <td><img src="https://github.com/user-attachments/assets/e1fa6546-c123-42e0-8a53-2252f291b174" width="400" alt="Planter 2"></td>
  </tr>
</table>







