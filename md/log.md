# Project Log: STM32 Sensor Data Pipeline

## [2026-09-19] Architectural Refinements & Lesson 1

### 1. Architectural Decisions Updated (`ARCHITECTURE.md`)

We began by critically reviewing the existing architecture document and made the following concrete design choices:

- **Audience & Context:** Clarified that the project targets both an academic PBL panel and serves as a professional portfolio piece.
- **Validation Scope ("Lie, drift, fail"):** Acknowledged that true statistical drift compensation is impossible without a reference sensor. We explicitly scoped our validation to catch errors via:
  - Hard bounds (physically impossible values)
  - Rate-of-change limits (implausible jumps)
  - Stuck-value detection (dead sensors)
- **Concurrency Phasing:** Established a two-phase approach:
  - _Phase 1:_ Bare-metal superloop (validated end-to-end).
  - _Phase 2:_ FreeRTOS implementation, explicitly noting the use of `taskENTER_CRITICAL()` to protect the DHT22 bit-banged read timing.
- **Frame Structure:** Resolved the variable-length vs. fixed-length conflict by defining two distinct frame families:
  - `sensor_frame_fixed_t` (12 bytes) using a C `union` to seamlessly support both `float` and `int32_t` sensors without wasted space.
  - `sensor_frame_var_t` for bounded variable-length payloads (e.g., barcodes) with a hard maximum of 32 bytes.
- **Adaptive Control Loop:** Simplified framing by making COBS overhead **always-on** (~1 byte per 254 bytes is negligible). Re-scoped buffer occupancy degradation to a global link issue for this iteration, acknowledging per-sensor buffers as the future ideal.
- **Memory Management:** Committed to **100% static allocation** for the firmware—no `malloc` or `free` will be used to ensure determinism and prevent fragmentation.
- **Host Re-sync Gap:** Identified a critical missing piece: the MCU needs to send a boot/session ID handshake frame so the host can reset its timestamp offset and re-send RAM-based configurations upon an MCU reboot.

### 2. Implementation: Lesson 1 (Structs and `void*` Pattern)

We started building the "Brain" (the Polymorphic Validator Core) entirely in standard C, independent of the hardware.

**File created:** `sensor_schema.h`

**Key Concepts & Implementations:**

- **Enums for Runtime Type Safety:** Created `SchemaType` (`SCHEMA_TYPE_FLOAT`, `SCHEMA_TYPE_INT`). Because C lacks reflection, this enum acts as a manual "Type Tag" so our dispatcher knows exactly what type a generic pointer points to.
- **Separation of Config and State:**
  - Defined `FloatSensorConfig` and `IntSensorConfig` for static validation rules (min, max, max rate of change). In embedded systems, this Read-Only data can live safely in flash memory.
  - Defined `FloatSensorState` and `IntSensorState` for tracking historical data (last value, timestamp, stuck count). This mutable data must live in RAM.
- **The Master Struct (`SensorSchema`):**
  - Used `void *config` and `void *state` to hold generic pointers. This allows a single `SensorSchema` type to represent _any_ sensor type (DHT22 or LDR).
  - Enforced `const` correctness on the configuration (`const void *config`) to guarantee the core logic never accidentally overwrites static rules.
- **Function Pointers for Polymorphism:**
  - Defined `ValidateFn` as a function pointer signature taking generic `void*` arguments, allowing us to swap validation logic seamlessly depending on the sensor type.

LESSONS
I've gone ahead and written our first file:

sensor_schema.h
. Let's break down exactly what we just built, mapping it to the concepts you've been learning in C.

This covers Lesson 1: The Structs and the void\* Pattern.

1.  enum (The Type Tag)
    c
    typedef enum {
    SCHEMA_TYPE_FLOAT,
    SCHEMA_TYPE_INT
    } SchemaType;
    In C, an enum is just a list of named integers (under the hood, SCHEMA_TYPE_FLOAT is 0, SCHEMA_TYPE_INT is 1). This is our "Type Tag" from architecture point #6. Because C doesn't have classes or reflection, the compiler doesn't know what type a generic pointer actually points to. This enum is how we manually tell our code what data type we're dealing with.

2.  struct (Configs vs. States)
    c
    typedef struct {
    float min;
    float max;
    float max_rate_of_change;
    } FloatSensorConfig;
    typedef struct {
    float last_value;
    uint32_t last_timestamp;
    uint16_t stuck_count;
    } FloatSensorState;
    We created separate structures for Config (the static rules: min/max) and State (the historical data: previous reading, timestamp, how long it's been stuck). Why separate them? Because the Config is Read-Only (it defines the sensor), whereas the State changes every single time we read a value. In a real embedded system, the Config can be stored in Flash memory (which is cheap and plentiful), while State must live in RAM (which is very limited).

3.  void* and The Master Struct
    c
    typedef struct {
    const char *name;
    SchemaType type; // The crucial type tag for void\* safety
    ValidateFn validate; // The polymorphic function pointer

        const void   *config;        // Generic pointer to configuration (Read-Only)
        void         *state;         // Generic pointer to mutable state (Read/Write)

    } SensorSchema;
    This is the "Brain's" master struct.

void*: A void* is a generic pointer. It means "I point to an address in memory, but I don't know what data type lives there." This is how we achieve polymorphism in C! SensorSchema can represent a DHT22 (pointing to a FloatSensorConfig) OR an LDR (pointing to an IntSensorConfig).
const: Notice const void *config. This is a promise to the compiler that our code will never try to modify the config data (since it's read-only). state doesn't have const because we do want to modify it. 4. Function Pointers
c
typedef bool (*ValidateFn)(const void *data, uint32_t timestamp, const void *config, void \*state);
This looks scary, but it's just a variable that holds a function instead of a number. It says: "I expect a function that returns a bool and takes a data pointer, a timestamp, a config pointer, and a state pointer." Our master SensorSchema will hold one of these so it knows exactly which validation logic to run.

Take a look at the

sensor_schema.h
file. Does the separation of Config and State, and the use of the void\* generic pointer make sense to you so far?

Once you're comfortable with this, we'll move on to Lesson 2, where we write the .c file and learn how to safely cast those void\* pointers back into real data!

TASK
[x] Lesson 1: The Structs and The void\* Pattern (Headers)
[x] Define config and state structs in sensor_schema.h
[x] Define SensorSchema master struct
[ ] Lesson 2: Polymorphism in C via Function Pointers
[ ] Implement validate_float in sensor_schema.c
[ ] Implement validate_int in sensor_schema.c
[ ] Lesson 3: The Dispatcher and Safe Casting
[ ] Implement schema_validate to correctly dispatch based on type tag
[ ] Lesson 4: The PC Test Harness
[ ] Write main.c with designated initializers for DHT22 and LDR
[ ] Test output with valid, out-of-bounds, jumping, and stuck data

IMPLEMENTATION-
Goal: Build the Polymorphic Validator Core
The objective is to build the "Brain" of the sensor pipeline: a polymorphic validation system that can take any sensor's data, check it against its specific configuration, and determine if the sensor is lying (out of bounds), failing (stuck value), or jumping impossibly (rate-of-change).

Since you are learning C as we go, we will build this layer-by-layer, treating each step as a hands-on lesson in C architecture.

Link to ARCHITECTURE.md
This work directly implements two sections of your architecture:

Section 1 (Philosophy): "A validator that assumes sensors lie and fail, and checks for it explicitly using hard bounds, rate-of-change limits, and stuck-value detection."
Section 3.4 (Polymorphic Validator Core): The C structs, function pointers (ValidateFn), and void\* type-tagging system that allows one unified schema_validate() function to handle any sensor.
Open Questions (For You)
IMPORTANT

State Tracking Design: To calculate "rate of change", we need to know the previous reading and its timestamp. To detect a "stuck sensor", we need to know how many consecutive times the sensor has reported the exact same value.

Currently, sensor_schema.h has a void *config (which holds static things like min and max). We also need a place to store changing state. Question: Should we add a void *state pointer to the SensorSchema struct to hold this historical data, or should we pass the state in separately when calling schema_validate()? (I recommend adding a void \*state pointer to SensorSchema to keep the API clean, but I want your input on the design!).

Teaching Plan (How we will build it)
We will write this entirely on your host machine (laptop) using gcc, completely independent of the STM32 hardware. Here is the step-by-step roadmap for our lessons:

Lesson 1: The Structs and The void* Pattern (Headers)
Concepts: typedef, struct, void*, enum

We will create sensor_schema.h.
We will define the configuration structs (FloatSensorConfig, IntSensorConfig) that hold min, max, and max_rate_of_change.
We will define the state structs (FloatSensorState, IntSensorState) to hold the previous value.
We will build the master SensorSchema struct that uses void* to point to these configs and states.
Lesson 2: Polymorphism in C via Function Pointers
Concepts: Function pointers, const correctness, casting from void*

We will create sensor_schema.c.
We will write validate_float(const void *data, const void *config, void _state).
We will learn how to safely cast the void_ arguments back to float and FloatSensorConfig\* to perform the actual < and > math.
Lesson 3: The Dispatcher and Safe Casting
Concepts: switch statements, encapsulation.

We will write the schema_validate(SensorSchema *schema, void *data) function.
This is the "magic" function that looks at the schema->type (the type tag), verifies it, and then calls the correct function pointer, proving out point #6 from your architecture.
Lesson 4: The PC Test Harness
Concepts: printf, designated initializers, simulated data.

We will write main.c.
We will instantiate a simulated DHT22 (float) and LDR (int) using designated initializers.
We will feed them a sequence of good data, out-of-bounds data, and stuck data, watching the validator catch the errors in the console.
Verification Plan
We will compile the code using gcc -Wall -Wextra main.c sensor_schema.c on your Windows machine and run the executable. The terminal output will prove whether our validation rules are working correctly.

FLAW-

What's actually easy to fix vs. hard
Flaw	Fix cost
Streamlit caching	One decorator — trivial
SQLite busy retry	5 lines of retry loop — trivial
Mock frame generator	~20 lines replacing the binary file — low
Stack overflow hook	One configCHECK_FOR_STACK_OVERFLOW define — low
Task priorities	Document and set explicitly — low
Boot handshake detection	~30 lines in receiver.py — medium
Schema version lock	Add schema_version to JSON + check on decode — medium
Queue memcpy → pointer queue	Redesign phase2 IPC layer — high
UART deafness during DHT22	Architectural — either accept the tradeoff or move DHT22 to its own timer-triggered DMA
Adaptive controller under RTOS	Re-express thresholds in task ticks, not wall-clock
The top 3 I'd fix before anything else: SQLite busy retry, mock frame generator, and boot handshake detection — because those three will silently corrupt data in ways that look like valid results.