# CAN Bus Thermal Controller

A two-node ESP32 project for measuring temperature, sending sensor data over CAN, and controlling a cooling fan. The project will also use a USB-to-CAN adapter and SavvyCAN to observe traffic and validate the controller’s behavior.

## December 22, 2026 — ESP32 and thermistor bring-up

### What I built

- Set up ESP-IDF v6.1.1 in VS Code. Built and flashed the Hello World example, then changed its greeting and verified the new message in the serial monitor.
- Flashed SLCAN firmware onto the Jhoinrch RH-02 USB-to-CAN adapter and set it up in SavvyCAN on Windows.
- Built a voltage divider using a 10 kΩ NTC thermistor and a fixed 10 kΩ resistor. Connected the thermistor to `3V3`, the fixed resistor to `GND`, and the midpoint to `GPIO36` (`VP`, ADC1 channel 0).
- Configured the ESP32’s ADC in oneshot mode with 6 dB attenuation. The firmware now prints a raw ADC count once per second.

### What I measured and debugged

- The ESP32’s supply measured a steady **3.13 V**.
- The thermistor resistance dropped from about **10 kΩ to 9 kΩ** when warmed by hand. In a separate divider test, the midpoint voltage rose from about **1.3 V to 1.7 V**.
- The ADC initially returned intermittent zeros. I checked the midpoint with the multimeter and reconnected the jumper to `VP`. After that, the room-temperature ADC readings stabilized around **3,370 counts**.
- I verified that the raw count rises when the thermistor warms and falls as it cools.

### Next milestone

Send a known counter from one ESP32 to the other over CAN and verify the received values in the serial monitor. Once that link works, send the live ADC count in place of the counter. CAN communication and fan control are still pending.