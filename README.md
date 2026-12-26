# CAN Bus Thermal Monitoring and Fan Controller

A distributed embedded system using two ESP32 microcontrollers communicating over a CAN bus to monitor temperature and control a cooling fan.

The project focuses on embedded C programming, hardware integration, real-time communication, sensor acquisition, and fault handling using ESP-IDF and FreeRTOS.

## Project Status

**In development — Two-node CAN communication operational.**

The transmitter currently samples a thermistor through an ADC and transmits the raw reading over CAN. The receiver reconstructs the transmitted value and displays it through a serial monitor.

Temperature conversion, fan control, and fault handling are planned for future development.

## System Architecture

### Node 1 — Sensor and Transmitter

- Samples a 10 kΩ NTC thermistor using a voltage divider.
- Reads analog voltage through the ESP32 ADC.
- Encodes a 12-bit ADC reading into two bytes.
- Transmits a CAN frame every second.

### Node 2 — Receiver and Controller

- Receives CAN frames using the ESP32 TWAI peripheral.
- Processes incoming messages through an interrupt-driven callback.
- Reconstructs the original ADC reading using bitwise operations.
- Transfers received readings to the main task using a FreeRTOS queue.
- Displays received values through the serial monitor.
- Will control a cooling fan based on temperature thresholds.

## Hardware

| Component | Quantity | Purpose |
|---|---:|---|
| ESP32 Development Board | 2 | Sensor and controller nodes |
| SN65HVD230 CAN Transceiver | 2 | CAN physical layer |
| 10 kΩ NTC Thermistor | 1 | Temperature sensing |
| 10 kΩ Resistor | 1 | Voltage divider |
| 5 V Cooling Fan | 1 | Planned cooling actuator |
| MOSFET Driver | 1 | Planned fan switching and PWM control |
| Red LED | 1 | Planned status indicator |
| 220 Ω Resistor | 1 | LED current limiting |

## Development Environment

- Language — C
- Framework — ESP-IDF v6.1.1
- IDE — Visual Studio Code
- Operating System — FreeRTOS
- CAN Driver — ESP-IDF TWAI
- Target — ESP32

## CAN Communication Configuration

| Parameter | Configuration |
|---|---|
| Protocol | Classical CAN |
| Bitrate | 200 kbps |
| Identifier Format | Standard 11-bit |
| Message ID | 0x001 |
| Payload Length | 2 bytes |
| Transmission Interval | 1000 ms nominal |
| Byte Order | Big-endian |
| TX GPIO | GPIO32 |
| RX GPIO | GPIO33 |
| ADC Input | GPIO36 (ADC1 Channel 0) |

### Message Format

| Byte | Description |
|---|---|
| Byte 0 | Upper eight bits of the 16-bit representation |
| Byte 1 | Lower eight bits of the 16-bit representation |

The 12-bit ADC reading is stored in a 16-bit representation with the upper four bits set to zero.

For example, an ADC reading of 3216 is encoded as follows.

| Field | Value |
|---|---|
| Decimal Reading | 3216 |
| Hexadecimal Representation | 0x0C90 |
| High Byte | 0x0C |
| Low Byte | 0x90 |
| Reconstructed Reading | 3216 |

## Repository Structure

    CANbus-Thermal-Controller/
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

Troubleshooting included:

- Measuring transceiver supply voltages.
- Verifying CAN bus termination resistance.
- Inspecting GPIO connections and common ground wiring.
- Investigating intermittent electrical connections.
- Configuring a USB logic analyzer and PulseView.
- Testing temporary diagnostic firmware to monitor CAN transmission results and controller error counters.

During a successful diagnostic test, the transmitter reported:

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

## Future Development

- [x] ESP32 development environment setup
- [x] Thermistor voltage divider
- [x] ADC sampling
- [x] CAN physical layer integration
- [x] CAN frame transmission
- [x] Interrupt-driven CAN reception
- [x] FreeRTOS queue implementation
- [x] End-to-end sensor data transmission
- [ ] ADC calibration and voltage conversion
- [ ] Thermistor resistance calculation
- [ ] Temperature conversion to Celsius and Fahrenheit
- [ ] Temperature-based fan activation
- [ ] MOSFET integration
- [ ] PWM fan speed control
- [ ] LED status indication
- [ ] Bidirectional CAN communication
- [ ] CAN message filtering and validation
- [ ] Communication timeout detection
- [ ] Sensor fault detection
- [ ] CAN bus error handling and recovery
- [ ] Independent CAN traffic validation using SavvyCAN
- [ ] Logic analyzer waveform verification
- [ ] Electrical schematic and wiring documentation
- [ ] Long-duration reliability testing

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
