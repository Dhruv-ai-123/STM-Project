# STM32 Resilient Sensor Pipeline

This repository contains the architecture and implementation for a **Resilient Sensor Data Pipeline** running on an STM32F401 (Blackpill). The goal of this project is to safely sample physical data (like temperature and humidity), process it on the edge to prevent data floods, and stream it securely to a host PC dashboard.

## Core Features (The "Honest Engineering" approach)
1. **Edge Processing:** Validates and filters sensor noise locally on the STM32 to protect the backend database.
2. **Decimation (Aggregation):** Averages multiple sensor readings into a single mean value to save UART bandwidth.
3. **Load Shedding / Hysteresis:** An ISR-safe Ring Buffer that dynamically drops incoming sensor data if the UART buffer gets overwhelmed, preventing the MCU from memory crashes.
4. **Wire Safety:** Uses COBS (Consistent Overhead Byte Stuffing) and CRC16-CCITT for flawless packet boundary detection and corruption handling over UART.

## Repository Structure

*   `phase1/`: Contains the PC-based C simulations that validate the mathematical architecture (Schema Validation, Load Shedding, Framing) before moving to hardware.
*   `phase2/`: The actual hardware implementation.
    *   `phase2/firmware/SensorPipeline/`: The STM32CubeIDE project containing the C firmware (`Core/Src/main.c` has the main logic).
    *   `phase2/host/`: The Python backend and frontend. Contains `receiver.py` to decode UART COBS frames into SQLite, and `dashboard.py` (Streamlit) for real-time visualization.
*   `pics/`: Architecture diagrams (Context, Block) and wiring diagrams (`pin_diagram.svg`).
*   `sensor_schema.h / .c`: The shared contract defining how sensor data is structurally validated.

## Hardware Wiring
We are using the **STM32F401 Blackpill**, a **DHT22 (VM00497 Module)**, and a **CP2102 USB-to-TTL Adapter**.
See `pics/pin_diagram.svg` for the exact visual layout.
*   **DHT22 VCC** -> STM32 `3.3V`
*   **DHT22 GND** -> STM32 `GND`
*   **DHT22 DATA** -> STM32 `PA0`
*   **CP2102 RX** -> STM32 `PA9` (UART TX)
*   **CP2102 GND** -> STM32 `GND`

*(Note: The STM32 USART1 global interrupt MUST be enabled in the `.ioc` file for the non-blocking UART transmission to work).*

## How to Run the Host Software (Python)
1. Navigate to the host directory: `cd phase2/host`
2. Install requirements: `pip install -r requirements.txt` (Needs `pyserial`, `cobs`, `streamlit`, `plotly`, `pandas`).
3. Find your CP2102 COM port (e.g., `COM3`).
4. **Terminal 1 (Backend):** `python receiver.py --serial COM3 --baud 115200`
5. **Terminal 2 (Frontend):** `streamlit run dashboard.py`

## Next Steps / TODOs
*   Continue refining the Ring Buffer atomics if migrating to FreeRTOS.
*   Expand the `schema_registry.json` to support more complex analog sensors (like LDR).
