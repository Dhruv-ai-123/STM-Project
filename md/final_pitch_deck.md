# Resilient Multi-Sensor Pipeline Architecture for STM32

*Design Proposal: A resilient sensor pipeline for STM32*

---

## Slide 1: Title Slide
*   **Title:** Resilient Multi-Sensor Pipeline Architecture for STM32
*   **Subtitle:** A Zero-Allocation, Load-Shedding Assembly Line for Sensor Data
*   **Concept:** Small devices fail in three ways: they are fed junk data, they run out of memory, or their receivers get overloaded. This proposal solves all three.

---

## Slide 2: The Core Problems in IoT
*   **Junk Data:** Cheap sensors are noisy. Spikes and glitches corrupt databases and trigger false alarms.
*   **Memory Leaks:** `malloc()` causes heap fragmentation, leading to unpredictable crashes after days of uptime.
*   **Receiver Bottleneck:** The microcontroller (84 MHz) can process data vastly faster than a slow/stalled receiver can handle over UART or radio. Without a strategy, the transmission queue overflows.

---

## Slide 3: Our Solution - The Assembly Line
We designed a reusable, generic pipeline in C where every failure has a defined behavior and a counter.
*   **Validation Checkpoint:** Every reading is checked against a strict schema (min, max). Junk is immediately thrown out and counted.
*   **Decimating Aggregator:** We don't just send raw data. 10 readings are mathematically averaged into 1 output frame.
*   **The Result:** The wire carries one-tenth of the traffic, drastically easing the receiver bottleneck.

![Phase 1 Pipeline Architecture](brain_pipeline.svg)

---

## Slide 4: Load Shedding & Hysteresis (Overflow Protection)
*   **The Problem:** During a CPU spike or receiver stall, the transmission buffer fills up.
*   **The Innovation:** The system monitors its own buffer health. If the line fills to 80%, it triggers **Load Shedding**.
*   **How it works:** Like a nightclub bouncer with a clicker, new incoming readings are dropped at the gate and a `dropped_packets` metric is incremented. It sheds load until the buffer safely drains to 50% (hysteresis).
*   **The Result:** Memory capacity never blows up, and the system gracefully survives floods.

---

## Slide 5: Load Shedding Proven in Simulation
*Our Phase 1 PC Simulation successfully validates the Load Shedding mathematics:*

**Queue Depth Over Time (Simulated Receiver Stall):**
*   `Tick 23 | Buf: 16/20 | Ingress Mode: FULL `
*   `Tick 24 | Buf: 16/20 | Ingress Mode: DEGRADED | Shed: 1 | OVF: 0 | Junk: 0`
*   `Tick 25 | Buf: 16/20 | Ingress Mode: DEGRADED | Shed: 2 | OVF: 0 | Junk: 0`
*   `...`
*   `Tick 28 | Buf: 10/20 | Ingress Mode: DEGRADED | Shed: 5 | OVF: 0 | Junk: 0`
*   `Tick 29 | Buf:  8/20 | Ingress Mode: FULL | Shed: 6 | OVF: 0 | Junk: 0`

---

## Slide 6: Wire Safety & Memory Constraints
*   **Wire Safety:** Each binary packet is framed using COBS (Consistent Overhead Byte Stuffing) to allow the receiver to find message boundaries after a glitch.
*   **Error Detection:** A CRC-16 checksum detects frame corruption, and Sequence Numbers allow the Python dashboard to track lost packets.
*   **Zero Dynamic Memory:** The design explicitly bans dynamic memory. 
    *   **Target Estimated Budget:** Under 32 KB Flash, under 8 KB Static RAM.
    *   **Heap Used:** 0 Bytes. Verified by linker map file and a trapping `malloc`.

---

## Slide 7: Validation Plan & Roadmap
*   **Phase 1 (Complete):** Pipeline logic, validation dropping, decimation, and load-shedding hysteresis built and verified in PC simulation.
*   **Phase 2 (Planned):** Hardware bring-up on STM32F401. Non-blocking UART TX, IWDG (Watchdog), and soaking tests.
*   **Phase 3 (Future):** RTOS Migration for fully concurrent DMA and hardware interrupts.

---

## Slide 8: Why this design stands out
*   **Engineering Rigor:** We aren't just reading a sensor and printing to a screen. The design ensures bad data is rejected and counted, overload is shed and counted, and corruption is detected and counted.
*   **Robustness First:** We designed for the worst-case scenario. 
*   **Questions?** I'm happy to discuss the schema validation rules, the hysteresis math, or our static memory mapping.
