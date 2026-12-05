# Phase 1: Bare-Metal Superloop (End-to-End Validation)

## Overview
Phase 1 focuses on building a highly defensive, schema-driven data pipeline without the overhead of an operating system. By keeping the concurrency model simple (Interrupts + Superloop), the primary focus remains on **data integrity, validation, and system resilience**. 

## Core Architectural Concepts
1. **Separation of Concerns (Brain vs. Hands):** 
   - **Brain:** Validation, aggregation, and CRC framing are pure C logic with no hardware dependencies.
   - **Hands:** ISRs (Interrupt Service Routines), ADC reads, and UART are hardware-specific.
2. **Interrupt-Driven Concurrency:** Hardware triggers ISRs to grab raw sensor data. 
3. **Lock-Free SPSC Ring Buffer:** The ISR (Single Producer) drops data into a statically allocated ring buffer. The main `while(1)` superloop (Single Consumer) pulls it out to process it. No mutexes or locks are needed.
4. **Adaptive Degradation:** If the ring buffer fills up (e.g., >80% capacity), the system dynamically disables data aggregation to process frames faster, recovering only when the buffer pressure drops.
5. **No Dynamic Memory:** Zero use of `malloc()` or `free()`. Everything is statically allocated at compile-time to guarantee deterministic execution and avoid memory fragmentation.

---

## 🎓 Potential Professor / Panel Questions & Answers

> [!IMPORTANT]
> **Q1: Why did you choose a bare-metal superloop over an RTOS for Phase 1?**
> **A:** An RTOS introduces complexity like task starvation, priority inversion, and preemption bugs. By starting bare-metal, we isolate and prove the core data pipeline (validation, CRC, framing, aggregation) first. Once the "brain" is proven reliable, introducing an RTOS in Phase 2 becomes purely an exercise in scheduling, rather than debugging data corruption and threading issues simultaneously.

> [!IMPORTANT]
> **Q2: How do you achieve concurrency without an Operating System?**
> **A:** We use hardware interrupts. When a sensor is ready, an ISR preempts the main loop just long enough to grab the data and place it in a lock-free Single-Producer Single-Consumer (SPSC) ring buffer. The main loop (superloop) continuously consumes from this buffer in the foreground. This provides pseudo-parallelism without an OS scheduler.

> [!IMPORTANT]
> **Q3: What makes your validation layer "Pydantic-like"?**
> **A:** Instead of hardcoding `if/else` checks for every specific sensor, we defined a polymorphic schema system using `void*` pointers paired with explicit type tags (e.g., Float vs. Int). A generic dispatcher validates the data against predefined bounds and cadences. This allows new sensors to be added declaratively.

> [!IMPORTANT]
> **Q4: What happens if the sensors produce data faster than the UART can send it?**
> **A:** The system monitors its own "health" via buffer occupancy. If the SPSC buffer fills beyond a safe threshold (e.g., 80%), it degrades gracefully by skipping the aggregation phase and immediately shipping data. This allows it to clear the backlog faster instead of silently dropping data or crashing.

> [!IMPORTANT]
> **Q5: Why is there no `malloc()` in your code?**
> **A:** In embedded systems, dynamic memory allocation leads to heap fragmentation and non-deterministic execution times, which eventually cause system crashes. By statically allocating all ring buffers, sliding windows, and frames at compile-time, memory safety and deterministic behavior are guaranteed.
