# Embedded Project Architectures

Below are the detailed blueprints for all three projects. Review the hardware requirements, risks, and timelines to make your final choice.

---

## 1. Embedded Data Pipeline Node (Core Data Engineering)
**Focus:** Data contracts, validation, windowed aggregation, data integrity.

### Pin Configuration (STM32 Black Pill F411)
| Component | Pin | Protocol / Function | Notes |
| :--- | :--- | :--- | :--- |
| **ST-Link V2** | DIO, CLK, GND, 3V3 | SWD | Programming & Debugging |
| **DHT22** | PA1 | 1-Wire (Custom) | Requires 4.7kΩ pull-up resistor to 3.3V |
| **LDR (Light)** | PA0 | ADC1_IN0 | Requires 10kΩ resistor for voltage divider |
| **PC Comm** | PA2 (TX), PA3 (RX) | USART2 | Connects to USB-TTL adapter (or ST-Link UART) |
| **OLED (Opt.)** | PB6 (SCL), PB7 (SDA)| I2C1 | 0.96" SSD1306 Display |

### Architecture Flowchart
```mermaid
flowchart TD
    subgraph STM32 Bare Metal
        S1[DHT22 Sensor] -->|Bit-bang| GPIO[GPIO Driver]
        S2[LDR Sensor] -->|Analog| ADC[ADC Driver]
        GPIO --> V[Validator\nSchema Check]
        ADC --> V
        V -->|Valid Data| AGG[Aggregator\nRolling Window]
        V -->|Invalid| ERR[Drop / Error Log]
        AGG --> F[CRC16 Framer]
        F --> B[RAM Buffer\nStore & Forward]
        B --> TX[UART TX]
    end
    
    subgraph Laptop / Server
        TX -->|Serial| PY[Python Receiver]
        PY --> CRC[CRC Validator]
        CRC -->|Pass| DB[(CSV / DB)]
        CRC -->|Fail| DLQ[Drop]
    end
```

### Tier-Wise Build Process
* **Tier 1 (Minimum):** Setup toolchain. Blink LED. Configure ADC for LDR. Write bit-bang code for DHT22. Send raw comma-separated text over UART.
* **Tier 2 (Target):** Define `schema.h`. Implement windowed aggregation (mean/min/max over 10 samples). Implement CRC16. Pack data into binary structs and send over UART.
* **Tier 3 (Portfolio):** Implement Exponentially Weighted Moving Average (EWMA) for anomaly flagging. Add a store-and-forward RAM ring buffer to survive simulated UART disconnects.

### Timeline (3.5 Weeks)
* **Week 1:** CubeIDE setup, LED blink, UART text output, ADC reading, DHT22 readings. (Tier 1 Done).
* **Week 2:** Struct creation, range validation logic, rolling window math, Python serial reader.
* **Week 3:** CRC16 C implementation, binary packing, Python CRC validation. (Tier 2 Done).
* **Week 4 (Half):** RAM buffering logic, EWMA math, stress testing by unplugging UART and verifying no data loss upon reconnect.

### Fallbacks (If things break)
* **DHT22 Timing too hard:** Drop the DHT22 and use the STM32's *internal* temperature sensor (connected internally to the ADC). Prove the pipeline works with internal temp + LDR.
* **CRC16 too complex:** Fallback to a simple 8-bit XOR checksum.
* **Store-and-forward RAM issues:** If pointers/ring-buffers cause HardFaults, fallback to a simple 1-element buffer (retrying only the last failed packet).

---

## 2. Edge ML Anomaly Detection (ML Engineering)
**Focus:** Edge inference, telemetry pipelines, model quantization, data drift.

### Pin Configuration
| Component | Pin | Protocol / Function | Notes |
| :--- | :--- | :--- | :--- |
| **ST-Link V2** | DIO, CLK, GND, 3V3 | SWD | Programming & Debugging |
| **MPU6050** | PB6 (SCL), PB7 (SDA)| I2C1 | Accelerometer/Gyro. Pull-up resistors usually on module. |
| **MPU6050 INT** | PA4 | EXTI (Interrupt)| Triggers STM32 when new data is ready |
| **PC Comm** | PA2 (TX), PA3 (RX) | USART2 | Telemetry to PC |

### Architecture Flowchart
```mermaid
flowchart TD
    subgraph PC (Training Phase)
        TD[Raw UART Data] --> J[Jupyter Notebook]
        J -->|Train| M[TF Model]
        M -->|Quantize| TFLite[TFLite Micro C-Array]
    end

    subgraph STM32 Bare Metal
        TFLite -.-> INF
        MPU[MPU6050] -->|I2C| BUF[Axis Ring Buffer]
        BUF -->|Windowed Data| INF[TFLM Inference Engine]
        INF -->|Class + Confidence| TX[UART TX]
    end
    
    subgraph PC (Production Phase)
        TX --> PY[Python Monitor]
        PY --> DR[Drift Detector]
        DR --> DB[(Telemetry DB)]
    end
```

### Tier-Wise Build Process
* **Tier 1 (Minimum):** Setup I2C. Read raw X,Y,Z acceleration from MPU6050 registers. Stream raw values over UART to PC to collect a dataset (e.g., normal vs shaking).
* **Tier 2 (Target):** Train a TFLite model in Python. Export to a C header file. Integrate TFLite for Microcontrollers (TFLM) into CubeIDE. Run inference locally on the buffer. Send `[Class, Confidence]` over UART.
* **Tier 3 (Portfolio):** Add Python backend that monitors the confidence score. If average confidence drops below 80% over 100 samples, trigger a "Model Drift" alert.

### Timeline (3.5 Weeks)
* **Week 1:** I2C setup, reading MPU6050 registers, raw UART streaming, collecting 5 minutes of CSV training data. (Tier 1 Done).
* **Week 2:** Jupyter notebook model training, quantization, generating the `model.h` file.
* **Week 3:** **The Trench.** Fighting CubeIDE to compile C++ TFLM source files. Memory allocation (TensorArena) tuning. (Tier 2 Done).
* **Week 4 (Half):** Python telemetry dashboard and drift detection logic.

### Fallbacks (If things break)
* **TFLM won't compile / RAM overflows:** Ditch Neural Networks. Fallback to a pure-C algorithmic anomaly detector (e.g., calculate standard deviation of Z-axis. If STD > threshold, flag anomaly). It still proves the Edge Compute concept.
* **I2C hangs:** Implement an I2C timeout and peripheral reset routine in your driver.

---

## 3. Distributed Ingestion Gateway (Distributed Systems)
**Focus:** Handling asynchronous sources, packet loss, deduplication, time-series DBs.

### Pin Configuration (Requires TWO STM32 boards)
**Node 1 (Sensor) AND Node 2 (Gateway)** use the same pins for the radio:
| Component | Pin | Protocol / Function | Notes |
| :--- | :--- | :--- | :--- |
| **ST-Link V2** | DIO, CLK, GND, 3V3 | SWD | Programming & Debugging |
| **NRF24L01** | PA5 (SCK), PA6 (MISO), PA7 (MOSI) | SPI1 | Communication bus |
| **NRF24 CSN** | PB0 | GPIO Output | SPI Chip Select |
| **NRF24 CE** | PB1 | GPIO Output | Chip Enable (TX/RX mode switch) |
| **PC Comm** | PA2/PA3 | USART2 | **(Gateway Node Only)** Connects to PC |

### Architecture Flowchart
```mermaid
flowchart TD
    subgraph Sensor Node (STM32 #1)
        S1[Sensors] --> P[Packager]
        P -->|Seq ID + Data| SPI1[SPI Driver]
        SPI1 --> NRF1[NRF24 TX]
    end
    
    subgraph Gateway Node (STM32 #2)
        NRF2[NRF24 RX] --> SPI2[SPI Driver]
        SPI2 --> D[Deduplicator\nCheck Seq ID]
        D -->|Duplicate| DROP[Drop Packet]
        D -->|New| Q[Message Queue]
        Q --> TX[UART TX]
    end
    
    subgraph PC/Server
        TX --> PY[Python Ingestion]
        PY --> TSDB[(InfluxDB)]
    end
    
    NRF1 -.->|2.4GHz| NRF2
```

### Tier-Wise Build Process
* **Tier 1 (Minimum):** Get SPI working. Get NRF24 modules to ping each other (hardest part). Sensor node sends a counter variable. Gateway prints it to PC via UART.
* **Tier 2 (Target):** Define a network struct. Sensor node includes a `sequence_id` in every packet. Gateway node tracks the last seen `sequence_id` and drops duplicates. Python saves to InfluxDB.
* **Tier 3 (Portfolio):** Implement Gateway broadcasting. Gateway sends a heartbeat timestamp to Node 1. Node 1 uses this to sync its internal clock and attaches accurate timestamps to its packets. Dead Letter Queue for corrupted packets.

### Timeline (3 - 4 Weeks)
* **Week 1:** SPI peripheral configuration. NRF24 register configuration. Soldering capacitors to NRF24 power pins. (Tier 1 Done).
* **Week 2:** Struct definitions, transmission retries, sequence ID implementation.
* **Week 3:** Gateway deduplication logic, ring buffer for UART bottlenecking, Python InfluxDB script. (Tier 2 Done).
* **Week 4:** Clock synchronization logic (2-way NRF24 communication is tricky), final testing.

### Fallbacks (If things break)
* **NRF24 modules refuse to talk:** Hardware failure is common here. Fallback: Connect the two STM32 boards directly using a wire (UART TX from Node 1 to UART RX on Node 2). You still get to write the deduplication, framing, and distributed systems logic without the wireless headache.
* **InfluxDB too heavy:** Fallback to SQLite or flat CSV files with timestamps.
