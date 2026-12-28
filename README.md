# CAN Bus Thermal Monitoring and Fan Controller

Two ESP32 boards control a 5 V cooling fan over **250 kbps Classical CAN**. The sensor node measures temperature with a 10 kΩ NTC thermistor. The controller node adjusts fan power using PWM and commands maximum duty if the sensor reports a fault or valid messages stop arriving.

**Bench testing complete · December 28, 2026.** Tests covered fan startup, variable duty, switching thresholds, frame rejection, fault response and recovery. SavvyCAN captured live traffic and replaced the sensor node during controlled tests.

## Fan control

The receiver uses ESP32 LEDC on GPIO25 at **100 Hz with 10-bit resolution**. The fan starts at 25 °C and turns off at 22 °C. Between those thresholds, the controller keeps the previous duty.

| Condition | PWM command |
|---|---|
| Startup after LEDC initialization | 1023 (maximum configured duty) |
| At or below 22 °C | 0 (off) |
| Above 22 °C and below 25 °C | Hold previous duty |
| 25 °C to below 30 °C | Increase linearly from 50% toward 100% |
| At or above 30 °C | 1023 |
| Sensor fault or 3.1 seconds without an accepted frame | 1023 |

At 24 °C the fan stays off if the previous reading was 20 °C. It stays at maximum duty if the previous reading was 30 °C. The same rule applies after a fault clears. A valid reading at or below 22 °C turns the fan off.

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
| Bus | Classical CAN at 250 kbps |
| Frame | Standard 11-bit ID `0x001`, data frame, DLC 2 |
| Interval | Approximately once per second |
| Payload | Signed 16-bit integer, high byte first |
| Encoding | Round temperature in °C × 100 to the nearest integer |
| Reserved fault code | `0x8000` (`INT16_MIN`) |
| TWAI pins on both nodes | TX GPIO32, RX GPIO33 |

The encoding resolution is 0.01 °C. Absolute sensor accuracy has yet to be verified against a reference thermometer.

| Payload (hex) | Signed value | Meaning |
|---|---:|---|
| `08 52` | 2130 | 21.30 °C |
| `0A 03` | 2563 | 25.63 °C |
| `FC 18` | −1000 | −10.00 °C (injected) |
| `80 00` | −32768 | Sensor fault |

## Hardware

| Component | Quantity | Purpose |
|---|---:|---|
| ESP32 Development Board | 2 | Sensor and controller nodes |
| SN65HVD230 CAN Transceiver | 2 | CAN physical layer |
| 10 kΩ NTC Thermistor | 1 | Temperature sensing |
| 10 kΩ Resistor | 1 | Voltage divider |
| 5 V Cooling Fan | 1 | Two-wire Adafruit mini fan (3368) |
| MOSFET Driver | 1 | Adafruit STEMMA MOSFET + diode driver on GPIO25 |
| External 5 V USB supply | 1 | Fan power, measured at 5.10 V |
| Jhoinrch RH02 USB-to-CAN adapter | 1 | SavvyCAN monitoring and test frame injection |

## Bench wiring

- **CAN** — Connect each ESP32 TX (GPIO32) and RX (GPIO33) to its local transceiver. Join CANH to CANH, CANL to CANL and all grounds. Use one 120 Ω termination at each end. With all power disconnected, the two terminators measure about 60 Ω in parallel. Leave the RH02 R120 switch off.
- **Sensor** — Connect the thermistor from the transmitter’s 3.3 V rail to GPIO36 and the fixed 10 kΩ resistor from GPIO36 to ground.
- **Fan** — Connect receiver GPIO25 to the driver input, external 5 V to V+ and supply ground to the shared ground. Connect the fan across the driver’s positive and switched negative outputs.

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

Build and flash each node separately from its project directory using ESP-IDF. Set both nodes to 250 kbps and use matching firmware revisions. Early builds used 200 kbps or sent raw ADC counts under the same message ID.

## Reproduce the bench tests

1. Connect the RH02 as a third node. In SavvyCAN V208, select LAWICEL / SLCAN, the adapter’s COM port, serial speed 115200 and CAN speed 250000.
2. Load `docs/thermal_controller.dbc` in the DBC File Manager and enable **Interpret Frames**. The `ThermalData` message contains one signed Motorola signal starting at bit 7, with length 16, factor 0.01 and offset 0. A captured payload of `08 A4` decoded to 22.12 °C.
3. For injection, stop the physical transmitter and keep the receiver running. In Frame Sender, use bus 0, ID `0x001`, length 2 and trigger `1000ms`. Leave **Ext** and **Rem** unchecked. Enable one row at a time.
4. Send the payloads below in order. Check the receiver’s serial output and fan behavior. Disable the sender before restoring the physical transmitter.

| Payload | Temperature or event | Expected fan command |
|---|---|---|
| `07 D0` | 20 °C | Off |
| `09 C4` | 25 °C | Start from rest at 50% |
| `0A 28`, `0A 8C`, `0A F0`, `0B 54` | 26, 27, 28, 29 °C | 60%, 70%, 80%, 90% respectively |
| `0B B8` | 30 °C | Maximum |
| `09 60` | 24 °C | Hold maximum |
| `08 34` | 21 °C | Off |
| `80 00` | Sensor fault | Maximum |
| `07 D0`, then stop transmission | 20 °C, then silence | Off, then maximum after about 3.1 seconds |

**DBC limitation** — SavvyCAN displayed `80 00` as −327.68 °C during testing. The receiver recognizes the reserved code before scaling and reports a sensor fault.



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

---

### December 28, 2026 — SavvyCAN validation and variable-speed fan control

Moved both ESP32 nodes to 250 kbps to match an available SLCAN bitrate. Captured live frames, checked the temperature conversion by hand and verified DBC decoding.

| Bench test | Observed result |
|---|---|
| Signed decoding | `FC 18` printed −10.00 °C and turned the fan off |
| Upper threshold | Fan stayed off at 24.99 °C, started at 25.00 °C and remained on at 25.01 °C |
| Lower threshold | Fan stayed on at 22.01 °C, turned off at 22.00 °C and remained off at 21.99 °C |
| Frame rejection | ID `0x002`, extended ID, DLC 1 and remote requests each allowed the timeout to expire despite continuous traffic |
| Recovery | Restoring valid 20 °C messages cleared the timeout and turned the fan off |
| PWM control | Fan started from rest at 50% and responded to the 25–30 °C sweep. Sensor faults and timeouts commanded maximum duty |

#### PWM frequency selection

| Frequency | Duty | Observation |
|---|---|---|
| 25 kHz | 50% | Stalled even after a one-second startup boost |
| 25 kHz | 80% | Failed to start from rest |
| 25 kHz | 99.9% | Spun |
| 1 kHz | 50% | Spun with an audible whine |
| 100 Hz | 50% | Started from rest and ran quietly |

Selected 100 Hz for this fan. Duty percentages describe the electrical command. Fan rotation and noise were observed qualitatively, without RPM measurements.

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
