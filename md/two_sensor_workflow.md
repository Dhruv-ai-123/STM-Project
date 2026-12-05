# 2-Sensor Workflow Block Diagram (Phase 1)

This block diagram maps out the exact flow of data for a 2-sensor setup (e.g., the **DHT22** and **LDR** from your Bill of Materials) passing through the Phase 1 bare-metal superloop architecture.

```mermaid
graph TD
    %% Hardware / Hands
    subgraph Hardware [Hardware Layer / The "Hands"]
        DHT[DHT22 Sensor] -->|GPIO / Timer ISR| ISR_DHT[DHT22 ISR]
        LDR[LDR Sensor] -->|ADC Complete ISR| ISR_ADC[ADC ISR]
    end

    %% Memory Buffer
    subgraph Buffer [Memory Layer]
        ISR_DHT -->|Push Raw Data| SPSC[Lock-Free SPSC Ring Buffer]
        ISR_ADC -->|Push Raw Data| SPSC
    end

    %% Software / Brain
    subgraph Pipeline [Data Pipeline / The "Brain" / Superloop]
        SPSC -->|Pop Data| DISPATCH{Polymorphic Dispatcher}
        
        DISPATCH -->|Matches DHT22 Schema| VAL_DHT[Validate DHT22 <br/> Checks Temp/Humidity Bounds]
        DISPATCH -->|Matches LDR Schema| VAL_LDR[Validate LDR <br/> Checks Light Level Bounds]
        
        VAL_DHT -->|Valid| AGG[Aggregator <br/> Sliding Window]
        VAL_LDR -->|Valid| AGG
        
        VAL_DHT -.->|Invalid / Physically Impossible| DROP[Flag Error / Drop]
        VAL_LDR -.->|Invalid / Physically Impossible| DROP
        
        AGG -->|Window Full or Degraded Mode| FRAME[Frame Packing & CRC16]
    end

    %% Output
    subgraph Output [Transmission]
        FRAME --> TX[UART TX]
        TX --> HOST[Python Host / SQLite]
    end
```

### Walkthrough of the Flow

1. **Hardware / The "Hands" (ISRs)**
   - The **DHT22** (Temperature/Humidity) triggers a GPIO interrupt. Its ISR reads the microsecond pulses, decodes the temperature, and pushes the raw value into the ring buffer.
   - The **LDR** (Light Sensor) triggers an Analog-to-Digital (ADC) conversion complete interrupt. Its ISR grabs the raw integer value and pushes it into the *same* ring buffer.

2. **Memory Buffer (Lock-Free)**
   - Both ISRs act as producers, feeding the **SPSC (Single-Producer Single-Consumer) Ring Buffer**. They do this instantly and return control to the main loop so they don't block the CPU.

3. **Data Pipeline / The "Brain" (Superloop)**
   - The superloop constantly watches the ring buffer. When it pops a new reading, it hits the **Polymorphic Dispatcher**.
   - Because of the schema-driven design, the dispatcher looks at the data's type tag and routes it to the correct validation function automatically. 
   - If the data is invalid (e.g., the LDR reports a value outside the physical ADC limits, meaning the sensor is broken or the wire is loose), it is flagged or dropped.
   - If valid, the data moves to the **Aggregator**. If the system is healthy, it waits for a few readings (a window) to calculate a mean/min/max. (If the buffer is >80% full, the Adaptive Control Loop forces it into Degraded Mode, skipping aggregation).
   - Finally, the data is packed into a strict C-struct (the frame) and stamped with a **CRC16** checksum for integrity.

4. **Transmission**
   - The completed frame is transmitted byte-by-byte over UART to the host laptop, where the Python receiver will re-calculate the CRC to ensure the wire didn't corrupt the data.
