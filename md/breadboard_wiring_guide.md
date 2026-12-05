# Breadboard Wiring Guide: STM32 + CP2102 + DHT22

This guide illustrates the complete breadboard wiring for the **Phase 2 Resilient Sensor Pipeline**. The entire setup runs off a **single laptop USB port** (connected to the CP2102).

---

## 1. Visual Circuit Diagram

![Breadboard Wiring Diagram for STM32, CP2102, and DHT22](../pics/breadboard_wiring_1791704304547.jpg)

---

## 2. Power Distribution (Breadboard Rails)

The CP2102 draws 5V from the laptop USB and regulates it to **3.3V**, powering both the Black Pill and the DHT22:

* **3.3V Power Bus (Red Strip `+`):**
  * Wire from **CP2102 `3.3V`** $\rightarrow$ **Red Rail (`+`)**
  * Wire from **Red Rail (`+`)** $\rightarrow$ **Black Pill `3.3V`** pin
  * Wire from **Red Rail (`+`)** $\rightarrow$ **DHT22 `VCC`** (or `+`) pin
* **Ground Bus (Blue/Black Strip `-`):**
  * Wire from **CP2102 `GND`** $\rightarrow$ **Blue Rail (`-`)**
  * Wire from **Blue Rail (`-`)** $\rightarrow$ **Black Pill `GND`** pin
  * Wire from **Blue Rail (`-`)** $\rightarrow$ **DHT22 `GND`** (or `-`) pin

---

## 3. Signal Connections (Jumper Wires)

| Wire Color | From (Origin) | To (Destination) | Function | Notes |
| :--- | :--- | :--- | :--- | :--- |
| **Green** | **Black Pill `PA9`** | **CP2102 `RXD`** | Serial UART Data (TX $\rightarrow$ RX) | 115,200 baud packet stream |
| **Yellow** | **DHT22 `DATA`** | **Black Pill `PB0`** | 1-Wire DHT22 Protocol | Handled by timer-based GPIO read |

> [!NOTE]
> If your DHT22 is a bare 4-pin plastic sensor (not a 3-pin module with a built-in PCB resistor), place a **4.7kΩ – 10kΩ resistor** between `VCC` and `DATA`. If it is already on a small 3-pin PCB module, the pull-up resistor is already included on-board.

---

## 4. Unused Ports Checklist

* [x] **ST-Link:** Disconnected and stored away.
* [x] **Black Pill USB-C Port:** Left disconnected (powered via the 3.3V header).
* [x] **CP2102 TXD:** Not connected (data is one-way from MCU to PC).
