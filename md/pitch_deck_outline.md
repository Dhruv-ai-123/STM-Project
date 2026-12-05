# STM32 Resilient Sensor Pipeline - Pitch Deck Outline

This outline is structured as a "Sales Pitch" to convince your professor. The goal is to show that you aren't just building another simple Arduino project—you are engineering a robust, industry-grade embedded architecture.

## Slide 1: Title Slide
*   **Title:** Resilient Multi-Sensor Pipeline Architecture for STM32
*   **Subtitle:** A Zero-Allocation, Adaptive Framework for Fault-Tolerant IoT
*   **Visual:** The high-level block diagram (Hardware -> Brain -> PC) or the `wiring_diagram.svg`.

## Slide 2: The Problem (Why does this matter?)
*   **Hook:** Most university IoT projects fail the moment they are deployed in the real world. Why?
*   **Pain Point 1: Data Chaos.** Sensors spit out garbage data (spikes, dropouts, noise). Naive code trusts this data and crashes.
*   **Pain Point 2: Blocking Delays.** Standard libraries use `delay()` which completely freezes the processor, destroying real-time performance.
*   **Pain Point 3: Data Floods.** When a CPU gets busy handling a network request, sensor data piles up and overflows buffers.

## Slide 3: The Solution (The "Brain")
*   **Concept:** Instead of writing messy `if/else` statements for every sensor, we built a generic **Sensor Pipeline**.
*   **Key Feature 1:** Pydantic-style Schema Validation in pure C. Every sensor has strict minimum, maximum, and rate-of-change limits. Garbage data is rejected *before* it enters the system.
*   **Key Feature 2:** Zero Dynamic Memory (`malloc/free`). Completely eliminates memory fragmentation and crash risks common in embedded systems.

## Slide 4: Architectural Overview
*   *Visual: The ASCII block diagram from `hardware_diagrams.md`*
*   **Layer 1:** Hardware (DHT22, LDR, Black Pill MCU).
*   **Layer 2:** The Brain (Validator -> Aggregator -> COBS Framer).
*   **Layer 3:** The Host (Python COBS Decoder -> SQLite -> Streamlit Dashboard).
*   **Takeaway:** A decoupled, highly scalable architecture. Adding a new sensor takes 5 lines of code.

## Slide 5: The "Wow" Factor - Adaptive Controller
*   **The Scenario:** What happens if the MCU gets bogged down and the Ring Buffer hits 80% capacity?
*   **The Response:** The Adaptive Controller automatically switches the pipeline into `DEGRADED` mode.
*   **The Result:** It bypasses heavy math (aggregation) and instantly flushes raw data out via UART to prevent buffer overflows. When the load drops, it recovers back to `FULL` mode automatically. *(Mention our C simulation that proves this works!)*

## Slide 6: COBS Framing & Bandwidth Efficiency
*   **The Issue:** Sending raw text over Serial wastes massive amounts of bandwidth and CPU cycles.
*   **The Innovation:** We use **COBS (Consistent Overhead Byte Stuffing)**.
*   **Benefit:** 
    *   Compresses data into tight binary packets.
    *   Ensures packets never merge or split accidentally.
    *   Guarantees the Python dashboard never crashes from half-received data.

## Slide 7: Current Status & Roadmap
*   **Phase 1 (Complete):** PC-based unit testing. The core "Brain" is fully written in generic C and passes all unit and simulated stress tests.
*   **Phase 2 (In Progress):** MCU Integration. Ported to the STM32F401, bit-banging the DHT22 and polling the LDR ADC via Superloop.
*   **Phase 3 (Future):** RTOS Migration. Moving to FreeRTOS with hardware interrupts pushing to an RTOS Queue for true real-time multitasking.

## Slide 8: Why this deserves top marks
*   **Engineering Rigor:** We are solving real embedded systems problems (memory constraints, data integrity, asynchronous loads) rather than just wiring up a module and printing to a screen.
*   **Q&A:** "Thank you. I'm happy to answer any questions about the memory architecture or validation schemas."
