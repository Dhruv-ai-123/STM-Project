# STM32 Sensor Pipeline: Hardware & Architecture Diagrams

This document contains the visual block diagrams and pinout reference for the Phase 2 firmware implementation. These diagrams are perfect for your project report or assessor presentation.

## 1. System Block Diagram

This block diagram illustrates the end-to-end flow of data from the physical environment to the user dashboard.

```text
[ HARDWARE LAYER ]
  DHT22 Sensor (Temp & Humidity)
    |
    |-- Bit-Banging (PB0) --> [ TIM1 (1MHz Delay) ]
    |
  LDR Light Sensor
    |
    |-- Analog Voltage (PA0) --> [ ADC1 ]

            |
            V

[ STM32 "THE BRAIN" PIPELINE ]
  [ Schema Validator ]
            |
            V
  [ Data Aggregator ]  <--- (Adaptive Controller controls this mode)
            |
            V
  [ COBS Framer ]
            |
            V
  [ USART1 TX (PA9) ]

            |
            V (115200 Baud)

[ PC HOST LAYER ]
  [ CP2102 USB-to-Serial ]
            |
            V (USB)
  [ Python receiver.py (COBS Decode & JSON Mapping) ]
            |
            V
  [ SQLite Database ]
            |
            V
  [ Streamlit Dashboard ]
```

---

## 2. Pinout & Wiring Diagram

Use this table as your exact wiring guide for the breadboard.

### STM32 Black Pill Connections

| STM32 Pin | Peripheral / Function | Connects To | Notes |
| :--- | :--- | :--- | :--- |
| **3.3V** | Power | VCC rail on breadboard | Powers the LDR and DHT22 |
| **GND** | Ground | GND rail on breadboard | Common ground for all components |
| **PA0** | `ADC1_IN0` | LDR Voltage Divider | Connect between LDR and 10k resistor to GND |
| **PB0** | GPIO (Open Drain) | DHT22 Data Pin | Requires a 4.7kΩ or 10kΩ pull-up resistor to 3.3V |
| **PA9** | `USART1_TX` | CP2102 `RX` Pin | Transmits COBS frames to PC |
| **PA10** | `USART1_RX` | CP2102 `TX` Pin | (Optional) For future host-to-MCU commands |

### Component-Specific Wiring

#### LDR (Voltage Divider)
*   **Leg 1**: Connect to **3.3V**
*   **Leg 2**: Connect to **PA0** AND to one leg of a **10kΩ Resistor**.
*   **10kΩ Resistor (Other Leg)**: Connect to **GND**

#### DHT22 (Temperature & Humidity)
*   **Pin 1 (VCC)**: Connect to **3.3V**
*   **Pin 2 (Data)**: Connect to **PB0** AND to one leg of a **4.7kΩ Resistor**.
*   **4.7kΩ Resistor (Other Leg)**: Connect to **3.3V** (This is the pull-up)
*   **Pin 3 (NC)**: No connection
*   **Pin 4 (GND)**: Connect to **GND**

#### CP2102 (USB to TTL Serial)
*   **RXD**: Connect to STM32 **PA9** (TX goes to RX)
*   **TXD**: Connect to STM32 **PA10** (RX goes to TX)
*   **GND**: Connect to STM32 **GND**
*   *Note: Do NOT connect the CP2102's 5V/3.3V pins to the STM32 if the STM32 is already powered by its own USB-C cable.*
