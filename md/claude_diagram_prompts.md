# Claude 3.5 Sonnet Diagram Prompts

Copy and paste these prompts directly into Claude to generate beautiful SVG flowcharts and block diagrams for your presentation.

---

## 1. Phase 1: Core Logic Flowchart (The "Brain")
*Use this diagram to show the pure logical pipeline that you tested on the PC.*

> Claude, please act as an expert technical diagram designer. I need a clean, modern, dark-mode SVG flowchart demonstrating the logical data pipeline for "The Brain" of my sensor architecture. Style it with a dark blue/black background, neon accents, and a clean sans-serif font.
>
> **Logical Flow:**
> *   Node 1: "Raw Sensor Input (Value, Timestamp, Sensor ID)"
> *   Node 1 pushes data into Node 2: "Ring Buffer (Data Queue)"
> *   Node 2 feeds into Node 3 (Diamond): "Schema Validator"
>     *   If Invalid (Red Path): Goes to Node 4: "Discard Data & Log Error"
>     *   If Valid (Green Path): Goes to Node 5 (Diamond): "Adaptive Controller (Check Buffer Fill Level)"
> *   From Node 5 (Adaptive Controller):
>     *   If Buffer < 80% Full (`MODE_FULL`, Blue Path): Goes to Node 6: "Aggregator (Calculate Rolling Average)" -> Then goes to Node 7.
>     *   If Buffer > 80% Full (`MODE_DEGRADED`, Orange Path): Bypasses Aggregator directly to Node 7.
> *   Node 7: "COBS Framer (Pack into binary frame)"
> *   Node 7 goes to Node 8: "Output Buffer"
>
> Please output ONLY the raw SVG code. Make it look professional and highly readable.

---

## 2. Phase 2: MCU Superloop Block Diagram
*Use this diagram to show how you ported the Brain onto the STM32 hardware using a traditional `while(1)` polling loop.*

> Claude, please act as an expert technical diagram designer. I need a modern, dark-mode SVG block diagram showing a Phase 2 "Superloop" firmware architecture on an STM32. Style it with a dark blue/black background, bright accents, and a clean sans-serif font.
>
> **Diagram Structure:**
> Create a large outer box labeled "STM32 `main.c` Superloop".
> Inside this box, show a continuous circular loop containing these steps in order:
> 
> 1. "Poll ADC (LDR)"
> 2. "Push to Brain Pipeline"
> 3. "Bit-Bang DHT22 (Temp/Humid)"
> 4. "Push to Brain Pipeline"
> 5. "UART Blocking Transmit"
> 6. "HAL_Delay(100)"
>
> Next to step 2 and step 4, have an arrow pointing to a separate block called "The Brain (Validate, Aggregate, Frame)".
>
> Please include a floating note pointing to the `HAL_Delay()` step that says: "Problem: Blocking delays and polling waste CPU cycles and drop data. Solved in Phase 3."
>
> Please output ONLY the raw SVG code. Make the circular flow very obvious.

---

## 3. Phase 3: RTOS Architecture (Real-Time)
*Use this diagram to show the final, professional embedded architecture.*

> Claude, please act as an expert technical diagram designer. I need a modern, dark-mode SVG flowchart demonstrating a FreeRTOS-based sensor pipeline running on an STM32. Style it with a dark blue/black background, bright accents, and a clean sans-serif font.
>
> **Here is the logical flow to map out:**
>
> **Top Layer: Hardware Interrupts (Producers)**
> *   Node A: "Timer Interrupt" -> Triggers LDR read.
> *   Node B: "EXTI Interrupt" -> Triggers DHT22 read.
>
> **Middle Layer: RTOS Queues & Tasks (The Core)**
> *   Both Node A and B push raw data into: Node C: "FreeRTOS Queue (Ring Buffer)"
> *   Node C feeds into Node D: "Brain Consumer Task". 
> *   Inside Node D, show: Validate -> Aggregate -> COBS Frame.
> *   Node D pushes framed data into: Node E: "FreeRTOS Queue (UART TX Buffer)"
>
> **Bottom Layer: DMA (Consumer)**
> *   Node E feeds into Node F: "UART DMA TX Task (Background)".
>
> **Key Note:** Add a visual indicator pointing to the "Brain Consumer Task" that says: "Adaptive Controller monitors Queue C. If > 80% full, switches to DEGRADED mode (bypasses aggregation)."
>
> Please output ONLY the raw SVG code.
