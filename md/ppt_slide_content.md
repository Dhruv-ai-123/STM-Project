# Slide Content: Resilient Sensor Pipeline

*Copy and paste these bullet points directly onto your PowerPoint slides. They are written to be read aloud, guiding your professor through the engineering problems and your specific solutions.*

---

## Slide 1: Title Slide
*   **Title:** Resilient Multi-Sensor Pipeline Architecture for STM32
*   **Subtitle:** A Zero-Allocation, Adaptive Framework for Fault-Tolerant IoT
*   *(Visual: Put the Hardware SVG diagram here)*

---

## Slide 2: The Core Problem in IoT
*   **Data Chaos:** Cheap sensors are noisy. Spikes and dropouts cause systems to crash or report false positives.
*   **Blocking Delays:** Standard code uses `delay()`, which completely freezes the processor and ruins real-time performance.
*   **Data Floods:** When the CPU is busy, unhandled sensor data piles up, overflowing buffers and crashing the microcontroller.

---

## Slide 3: Our Solution - "The Brain"
*   **Generic Pipeline:** We replaced messy `if/else` logic with a unified "Sensor Pipeline" that handles any sensor type.
*   **Pydantic-style Validation:** Every sensor is assigned strict min, max, and rate-of-change limits. Garbage data is rejected *before* it enters the system.
*   **Zero Dynamic Memory:** We strictly avoid `malloc()` and `free()`. All memory is pre-allocated, guaranteeing zero fragmentation or memory leak crashes.
*   *(Visual: Put the Phase 1 Brain Pipeline SVG diagram here)*

---

## Slide 4: Adaptive Rate Controller
*   **The Problem:** What happens during a CPU spike when the data queue hits 80% capacity? 
*   **The Innovation:** The system monitors its own buffer health. If it detects a flood, it automatically switches to `DEGRADED` mode.
*   **The Result:** It bypasses heavy CPU math (aggregation) and instantly flushes raw data to the PC to prevent a crash. It auto-recovers to `FULL` mode when the flood clears.

---

## Slide 5: COBS Framing (Bandwidth Efficiency)
*   **The Issue:** Sending raw text (like JSON) over Serial wastes massive bandwidth and CPU cycles.
*   **The Innovation:** We use **COBS** (Consistent Overhead Byte Stuffing).
*   **The Benefit:** Data is compressed into tight binary packets. It guarantees that packets never merge or split, meaning the PC dashboard never crashes from half-received data.

---

## Slide 6: Phase 3 Architecture - True Real-Time (RTOS)
*   **Interrupts over Polling:** Hardware interrupts grab data in 1 microsecond without freezing the CPU (no more `delay()`).
*   **FreeRTOS Queues:** Sensors push to queues asynchronously. The "Brain" pulls from the queue only when it has free cycles, perfectly decoupling hardware from software.
*   **DMA Background Transfer:** The CPU hands framed data to the DMA hardware, which transmits it over UART in the background while the CPU goes to sleep.
*   *(Visual: Put the Phase 3 RTOS Pipeline SVG diagram here)*

---

## Slide 7: Project Roadmap & Status
*   **Phase 1 (Complete):** Core "Brain" logic fully tested via PC-based simulation (proving the Adaptive Controller works).
*   **Phase 2 (In Progress):** Firmware ported to STM32F401 hardware running a superloop architecture.
*   **Phase 3 (Future):** Migration to FreeRTOS and DMA for complete real-time, fault-tolerant execution.

---

## Slide 8: Conclusion
*   **Engineering Rigor:** This project moves beyond simple "Arduino tutorials" by implementing industry-standard constraints.
*   **Focus:** Memory safety, data integrity, and asynchronous load handling.
*   **Thank you. Any questions regarding the validation schemas or RTOS architecture?**
