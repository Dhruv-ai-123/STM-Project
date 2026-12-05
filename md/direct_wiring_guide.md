# Direct Wiring Guide: STM32 + CP2102 + DHT22 (No Breadboard)

This guide shows how to wire the setup directly using **6 Female-to-Female jumper wires**. No breadboard is needed.

---

## 1. Visual Connection Diagram

![Direct Wire-to-Wire Connection Diagram without Breadboard](../pics/direct_wiring_diagram_1791705143215.jpg)

---

## 2. Pin-to-Pin Wiring Table (6 Wires Total)

| Wire Color | From Device & Pin | To Device & Pin | Purpose |
| :--- | :--- | :--- | :--- |
| 🔴 **Red** | **CP2102 `3.3V`** | **Black Pill `3.3V`** *(Left rail)* | Powers the STM32 board |
| ⚫ **Black** | **CP2102 `GND`** | **Black Pill `GND`** *(Left rail)* | Common Ground |
| 🟢 **Green** | **Black Pill `PA9`** | **CP2102 `RXD`** | Serial UART Data (TX $\rightarrow$ RX) |
| 🔴 **Red** | **Black Pill `3.3V`** *(Right rail)* | **DHT22 `VCC`** (or `+`) | Powers the DHT22 sensor |
| ⚫ **Black** | **Black Pill `GND`** *(Right rail)* | **DHT22 `GND`** (or `-`) | Sensor Ground |
| 🟡 **Yellow** | **DHT22 `DATA`** (or `OUT`) | **Black Pill `PB0`** *(pin `B0`)* | 1-Wire Temperature/Humidity signal |

---

## 3. Important Notes

1. **Power Daisy-Chaining:** Because the Black Pill has `3.3V` and `GND` pins on both the left and right rails, you feed 3.3V power in from the CP2102 on one side, and tap 3.3V power out to the DHT22 from the other side!
2. **STM32 Type-C Port:** Left completely disconnected.
3. **ST-Link:** Left completely disconnected.
4. **Laptop Connection:** Only the CP2102 USB connector plugs into your laptop.
