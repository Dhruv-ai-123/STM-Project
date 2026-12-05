# Phase 2: FreeRTOS Migration

## Overview
Phase 2 involves porting the validated, bare-metal data pipeline from Phase 1 into a **preemptive multitasking environment** using FreeRTOS. The data logic (validation, framing, CRC) remains exactly the same, but the way tasks are scheduled and how data moves between them changes fundamentally.

## Core Architectural Concepts
1. **Preemptive Multitasking:** Unlike a superloop where tasks run in a fixed sequence, an RTOS scheduler can preempt (interrupt) a lower-priority task to run a higher-priority task immediately.
2. **Task Separation:** The superloop is broken down into distinct RTOS Tasks (e.g., a Sensor Read Task, a Data Processing/Validation Task, and a UART TX Task).
3. **RTOS Queues vs. Bare-Metal Ring Buffers:** The lock-free SPSC ring buffer from Phase 1 is replaced (or wrapped) by FreeRTOS Queues. This provides thread-safe data passing and allows tasks to "block" (sleep) efficiently while waiting for data, saving CPU cycles.
4. **Critical Sections:** Timing-sensitive hardware interactions (like bit-banging the DHT22 sensor) must be protected from being interrupted by the RTOS scheduler using `taskENTER_CRITICAL()`.

---

## 🎓 Potential Professor / Panel Questions & Answers

> [!IMPORTANT]
> **Q1: If Phase 1 worked perfectly, why migrate to an RTOS in Phase 2?**
> **A:** A bare-metal superloop is great for simple, predictable workloads. However, as we add more sensors with vastly different timing requirements (e.g., a slow I2C sensor vs. a high-speed ADC), a single blocking operation in the superloop will delay everything else. An RTOS allows us to assign priorities, so a slow sensor read doesn't block the critical UART transmission task. 

> [!IMPORTANT]
> **Q2: The DHT22 sensor requires highly precise microsecond timing. How does the RTOS affect this?**
> **A:** Because an RTOS scheduler uses a hardware timer (SysTick) to preempt tasks, it could interrupt the DHT22 read exactly when it's measuring a critical microsecond pulse, corrupting the reading. To prevent this, the DHT22 read function must be wrapped in a **Critical Section** (`taskENTER_CRITICAL()` and `taskEXIT_CRITICAL()`). This temporarily disables interrupts and the scheduler until the read is finished.

> [!IMPORTANT]
> **Q3: How do the different tasks communicate with each other safely?**
> **A:** We use **FreeRTOS Queues**. In Phase 1, we used a bare-metal lock-free ring buffer. In Phase 2, the RTOS Queue manages the memory and handles the locking/mutexes automatically under the hood. Furthermore, if a queue is empty, the consumer task can enter a "Blocked" state, yielding CPU time to other tasks until data arrives.

> [!IMPORTANT]
> **Q4: How did separating the "Brain" and "Hands" in Phase 1 make Phase 2 easier?**
> **A:** Because all of our validation, aggregation, and schema logic (the "Brain") was written in pure C without direct hardware dependencies, it ports directly into FreeRTOS tasks without any modification. We only have to rewrite the "Hands" (how the hardware triggers reads and how tasks are scheduled).

> [!IMPORTANT]
> **Q5: What is priority inversion, and is it a risk in your project?**
> **A:** Priority inversion happens when a low-priority task holds a resource (like a mutex) that a high-priority task needs, while a medium-priority task preempts the low-priority one—effectively delaying the high-priority task. We avoid this by relying primarily on Queues for data passing (which have built-in management) rather than sharing global variables heavily guarded by Mutexes.
