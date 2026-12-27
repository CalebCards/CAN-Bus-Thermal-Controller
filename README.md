# CAN Bus Thermal Monitoring and Fan Controller

Two ESP32 boards control a 5 V cooling fan over Classical CAN. One measures temperature using a 10 kΩ NTC thermistor. The other switches the fan through a MOSFET driver and commands cooling if the sensor reports a fault or temperature messages stop.

**Bench status · December 27, 2026** — All nine controller tests passed. A separate test confirmed that frames with the wrong CAN ID cannot keep the temperature timeout from expiring.

> **Firmware compatibility** — Use the temperature versions of both [transmitter](transmitter/main/main.c) and [receiver](receiver/main/main.c) together. The earlier firmware sent raw ADC counts using the same ID and payload length. Mixing versions can silently produce incorrect temperatures.

## Fan control

The receiver configures GPIO25 and drives it HIGH before waiting for the first message. A 3 °C gap between switching thresholds prevents rapid cycling near a single threshold.

| Condition | Fan command |
|---|---|
| Startup, after GPIO initialization | ON |
| Temperature ≥ 25 °C | ON |
| 22 °C < temperature < 25 °C | Keep previous state |
| Temperature ≤ 22 °C | OFF |
| Sensor fault code received | ON immediately |
| No accepted frame for approximately 3.1 seconds | ON |

Normal control resumes on the next valid temperature. For example, after a timeout, a reading of 23 °C keeps the fan on until the temperature reaches 22 °C or below.

## System architecture

### Sensor and transmitter

The transmitter samples the divider midpoint on GPIO36 (ADC1 channel 0) with 6 dB attenuation. ESP-IDF line fitting converts the raw count to millivolts. The thermistor sits between the supply and the midpoint, with a 10 kΩ resistor from the midpoint to ground.

The prototype uses a measured 3130 mV supply and assumes a 10 kΩ thermistor at 25 °C with a beta value of 3950 K.

```text
R_ntc = 10000 × (3130 / V_out_mV − 1)
T_C   = 1 / (1 / 298.15 + ln(R_ntc / 10000) / 3950) − 273.15
```

Raw counts ≤ 50 or > 4050, or a nonpositive calibrated voltage, trigger a sensor fault. These limits flag suspect readings without identifying the exact electrical fault.

### Receiver and controller

The TWAI receive callback checks the ID, identifier format, DLC and remote request flag before combining the bytes. It copies accepted values into a five-entry FreeRTOS queue. The main task checks for the fault code, decodes signed temperatures and updates GPIO25. Rejected frames never enter the queue, so unrelated traffic cannot reset the timeout.

## CAN message format

| Parameter | Value |
|---|---|
| Bus | Classical CAN at 200 kbps |
| Frame | Standard 11-bit ID `0x001`, data frame, DLC 2 |
| Interval | Approximately once per second |
| Payload | Signed 16-bit integer, high byte first |
| Encoding | Round temperature in °C × 100 to the nearest integer |
| Reserved fault code | `0x8000` (`INT16_MIN`) |
| TWAI pins on both nodes | TX GPIO32, RX GPIO33 |

Check for the fault code before dividing the signed value by 100. The encoding resolution is 0.01 °C. Absolute sensor accuracy has yet to be verified against a reference thermometer.

| Payload (hex) | Signed value | Meaning |
|---|---:|---|
| `08 52` | 2130 | 21.30 °C |
| `0A 03` | 2563 | 25.63 °C |
| `FF 9C` | −100 | −1.00 °C (encoding example) |
| `80 00` | −32768 | Sensor fault |

## Hardware

| Component | Quantity | Purpose |
|---|---:|---|
| ESP32 Development Board | 2 | Sensor and controller nodes |
| SN65HVD230 CAN Transceiver | 2 | CAN physical layer |
| 10 kΩ NTC Thermistor | 1 | Temperature sensing |
| 10 kΩ Resistor | 1 | Voltage divider |
| 5 V Cooling Fan | 1 | On/off cooling |
| MOSFET Driver | 1 | Adafruit STEMMA MOSFET + diode driver on GPIO25 |
| External 5 V USB supply | 1 | Fan power, measured at 5.10 V |

## Development Environment

- Language — C
- Framework — ESP-IDF v6.1.1
- IDE — Visual Studio Code
- Operating System — FreeRTOS
- CAN Driver — ESP-IDF TWAI
- Target — ESP32

## Repository Structure

    CAN-Bus-Thermal-Controller/
    ├── transmitter/
    │   ├── CMakeLists.txt
    │   └── main/
    │       ├── CMakeLists.txt
    │       └── main.c
    ├── receiver/
    │   ├── CMakeLists.txt
    │   └── main/
    │       ├── CMakeLists.txt
    │       └── main.c
    ├── docs/
    ├── .gitignore
    └── README.md

Each node is maintained as an independent ESP-IDF project and flashed separately.

## Development Log

### December 22, 2026 — ESP32 Bring-Up and Sensor Acquisition

#### Completed

- Installed and configured ESP-IDF with Visual Studio Code.
- Established USB serial communication with the ESP32.
- Built, flashed, and modified the ESP-IDF Hello World example.
- Constructed a voltage divider using a 10 kΩ NTC thermistor and a fixed 10 kΩ resistor.
- Verified thermistor resistance and voltage changes using a digital multimeter.
- Configured ADC1 Channel 0 on GPIO36 using the ADC oneshot driver.
- Implemented continuous ADC sampling at approximately one-second intervals.
- Verified that warming the thermistor increased the measured ADC reading.

#### Technical Challenges

- Resolved USB driver and bootloader configuration issues.
- Investigated unstable ADC readings caused by intermittent electrical connections.
- Corrected ESP-IDF component dependencies through CMake configuration.
- Identified discrepancies between development board pinout references.

#### Result

Successfully acquired repeatable raw ADC readings that responded to changes in thermistor temperature.

---

### December 26, 2026 — Two-Node CAN Communication

#### Completed

- Integrated two SN65HVD230 CAN transceivers with independent ESP32 development boards.
- Constructed a two-node CAN network using CANH, CANL, and a common ground.
- Verified approximately 60 Ω of resistance across the unpowered CAN bus, consistent with two parallel 120 Ω termination resistors.
- Configured the ESP32 TWAI peripheral on both nodes at 200 kbps.
- Created independent transmitter and receiver firmware projects.
- Implemented ADC payload encoding using bit shifting and masking.
- Configured standard 11-bit CAN frames with a two-byte payload.
- Implemented interrupt-driven CAN reception.
- Reconstructed transmitted readings using bit shifting and bitwise OR.
- Implemented a FreeRTOS queue to transfer received data from interrupt context to the main application task.
- Implemented blocking queue reception to avoid continuous polling.
- Verified end-to-end communication between both physical microcontrollers.

#### Troubleshooting and Validation

Initial communication attempts produced no received readings.

The following checks helped isolate the issue.

- Measuring transceiver supply voltages.
- Verifying CAN bus termination resistance.
- Inspecting GPIO connections and common ground wiring.
- Investigating intermittent electrical connections.
- Configuring a USB logic analyzer and PulseView.
- Testing temporary diagnostic firmware to monitor CAN transmission results and controller error counters.

During a successful diagnostic test, the transmitter reported the following results.

| Diagnostic | Result |
|---|---:|
| Successful Transmissions | 46 |
| Failed Transmissions | 0 |
| Missing Acknowledgments | 0 |
| Transmit Error Counter | 0 |
| Receive Error Counter | 0 |
| Bus Errors | 0 |

Following diagnostic testing, the original transmitter and receiver firmware were restored individually and successfully retested without changing the wiring.

The exact cause of the initial communication failure remains unconfirmed.

#### Example Serial Output

**Transmitter**

```text
ADC raw: 3216
High Byte: 0C
Low Byte: 90
```

**Receiver**

```text
Value: 2978
Value: 3067
Value: 3178
Value: 3171
Value: 3200
Value: 3216
```

#### Result

Successfully transmitted live sensor readings between two ESP32 microcontrollers over a physical CAN network.

The receiver reproduced the original ADC values, and warming the thermistor produced corresponding changes at the receiving node.

---

### December 27, 2026 — Temperature control and fault testing

Replaced raw ADC payloads with signed temperature readings. Added ADC calibration, thermistor conversion, frame validation, hysteresis and fan control. During a warming test, divider voltage rose from 1415 to 1586 mV while calculated resistance fell from 12.12 to 9.74 kΩ. The estimated temperature rose from 20.73 to 25.61 °C.

#### Controller validation

All nine tests passed on the physical two-node setup.

| Test | Observed fan behavior |
|---|---|
| Start receiver without transmitter | ON |
| Receive room temperature near 20 °C | OFF |
| Warm to 23 °C | Stayed OFF |
| Reach 25 °C | Turned ON |
| Cool to 23 °C | Stayed ON |
| Reach 22 °C | Turned OFF |
| Disconnect thermistor | Turned ON |
| Stop transmitter | Turned ON after approximately 3.1 seconds |
| Restore communication below 22 °C | Turned OFF |

#### CAN ID rejection

Changing the transmitter ID to `0x002` stopped temperature updates. The receiver timed out and commanded the fan on despite ongoing bus traffic. Restoring `0x001` resumed normal control.

## Next steps

The Jhoinrch RH02 USB-to-CAN adapter has its 120 Ω termination disabled. The next bench test is to connect it as a third node, verify approximately 60 Ω across CANH and CANL with all power disconnected, and capture traffic in SavvyCAN at 200 kbps.

- [ ] Verify rejection of extended frames, incorrect DLCs and remote requests.
- [ ] Inject known temperature payloads and verify threshold behavior.
- [ ] Compare temperature estimates against a reference thermometer.
- [ ] Document wiring and verify waveforms with a logic analyzer.
- [ ] Test bus-off recovery and long-duration reliability.
- [ ] Evaluate PWM fan control, LED indication, Fahrenheit display and bidirectional CAN messaging.

## Learning Objectives

- Embedded C development
- Microcontroller peripheral configuration
- Analog sensor acquisition
- CAN bus communication and arbitration
- Interrupt service routines
- FreeRTOS task synchronization
- Binary data serialization
- Hardware and firmware debugging
- Real-time control systems
- Fault detection and recovery

## Author

Caleb Cardona  
Computer Engineering  
Michigan State University
