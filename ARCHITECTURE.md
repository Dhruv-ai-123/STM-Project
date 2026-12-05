# STM32 Sensor Data Pipeline — Architecture & Status

**Board:** STM32F401CCU6 Black Pill
**Context:** PBL (Project-Based Learning) panel project (Project A of three proposals), chosen over a DSP Vibration Monitor concept for being more precisely targeted to data-engineering roles. The immediate audience is the academic grading panel, while the artifact secondarily serves as a professional portfolio piece (hence the engineering RFC tone).
**Long-term angle:** the validation core is designed to grow into a standalone, open-source, Pydantic-inspired schema/validation library for embedded sensors — not just a one-off logger for this panel

---

## 1. Why this design looks the way it does

A prior PBL attempt (an IR-based traffic system on a Pico W) failed due to wiring issues and IR crosstalk. That failure is doing real work in this design: **hardware risk is treated as the thing to actively design around**, not an afterthought. Concretely, that shows up as:

- Logic that can be fully written and tested _before_ a single wire is soldered
- A validator that assumes sensors lie and fail, and checks for it explicitly using hard bounds (physically impossible values), rate-of-change limits (implausible jumps), and stuck-value detection (dead sensors). *Note: True statistical drift compensation without a reference sensor is explicitly out of scope.*
- Framing and integrity checks that assume the UART link will drop or corrupt bytes, because it will

## 2. Design philosophy

1. **Validate at the source, not downstream.** Only the sensor's own reader knows what "physically impossible" means for that specific reading. Once bad data leaves the MCU, it's someone else's problem to detect, if they even can.
2. **Fail predictably, not catastrophically.** Store-and-forward buffering and graceful mode degradation exist so the system bends under load instead of silently dropping or corrupting data.
3. **Separate the "brain" from the "hands."** Validation, aggregation, framing, and CRC logic are pure C — no hardware dependency, fully testable on a laptop with plain `gcc`. Only ISR handling, ADC reads, and UART registers are hardware-specific. This split is _why_ development could start before soldering.
4. **Schema-driven, not hardcoded.** No sensor-specific `if` statements scattered through the pipeline. A sensor is declared once (type, cadence, bounds) and the same generic dispatch code handles all of them — the actual mechanism behind the "Pydantic for sensors" idea.
5. **Two independent axes describe any sensor, not one.** _Cadence_ (continuous vs. one-shot) decides whether aggregation applies. _Dtype_ (fixed-width numeric vs. variable-length alphanumeric) decides framing shape and validation style. These are orthogonal — a one-shot integer reading and a continuous integer reading disagree on cadence but agree on dtype, and conflating the two axes was an earlier design mistake that got corrected mid-discussion.
6. **`void*` polymorphism is always paired with a type tag.** C has no runtime type safety, so every generic pointer dispatch carries an explicit type enum, checked before any cast is trusted. This stops being optional the moment configuration can be changed remotely.
7. **The pipeline should know when it's struggling.** Rather than running one fixed mode forever, it watches its own health (buffer occupancy, CRC failure rate) and degrades gracefully under pressure, recovering once pressure eases.
8. **Close the loop from edge to store, not just edge to wire.** A
   validated, CRC-clean frame that lands in a bare CSV is still an
   unfinished pipeline from a data engineering standpoint. The value
   isn't real until it's in a queryable, structured store with at
   least a minimal transform layer on top.
9. **Phased Concurrency (Bare-metal first, RTOS second).** Phase 1 is a bare-metal superloop validated end-to-end. Phase 2 ports this to FreeRTOS tasks. Under RTOS, timing-sensitive protocols (like the DHT22 bit-banged read) will require a critical section (`taskENTER_CRITICAL()`) to prevent scheduler preemption.
10. **Static memory only.** There is zero dynamic memory (`malloc`/`free`) in the firmware. All memory, including sliding windows and variable-length buffers, is statically allocated at compile-time to guarantee determinism and prevent fragmentation.

## 3. Architecture

### 3.1 Data path (steady state)

```
Sensor → ISR + ring buffer (SPSC) → Pipeline → UART TX → Host / Python receiver
                                        │
                          validate → aggregate → frame → CRC16
```

The Black Pill's own USB-C port is a USB _device_ port, not a UART bridge — it cannot double as the host link. A separate CP2102 USB-to-UART module is the actual wire to the laptop, unless USB-CDC (a virtual COM port implemented in firmware) replaces it later.

### 3.2 Adaptive control loop

Two independent pressure signals feed a mode controller with empirical hysteresis thresholds (to be tuned on hardware, but these are the starting hypotheses to avoid mode-thrashing):

| Signal                            | What it reacts to                | What it gates                  | Hypothesis Thresholds |
| --------------------------------- | -------------------------------- | ------------------------------ | --------------------- |
| Buffer occupancy                  | How backed up the ring buffer is | Aggregation on/off             | Degrade at 80% full, recover at 40% full |
| CRC failure rate (rolling window) | Line corruption                  | Triggers host alerts (logged)  | Alert >5% fail rate, recover <1% (rolling 50-frame window) |

| Mode           | Trigger                                   | Aggregation                | Framing          |
| -------------- | ----------------------------------------- | -------------------------- | ---------------- |
| Full           | Low buffer occupancy                      | On                         | COBS (Always-on) |
| Degraded       | High buffer occupancy                     | Off                        | COBS (Always-on) |

*Note on shared buffers:* Currently, buffer occupancy throttles the whole system globally. For a 2-sensor scope, cross-throttling is more theoretical than practical. Per-sensor buffers are the architectural ideal but are deliberately deferred for this scope. Also, COBS framing is now permanent (~1 byte overhead per 254 bytes is negligible) instead of conditional.
Mode selection is driven entirely by **link/buffer health**, never by which sensor is attached — that distinction was a deliberate correction during design (the adaptive layer is not a per-sensor-profile lookup).

### 3.3 Frame structure

```c
// Frame Family 1: Fixed-width numeric (Int or Float)
typedef struct __attribute__((packed)) {
    uint8_t  schema_id;   // 1 byte
    uint32_t timestamp;   // 4 bytes (relative ms since boot)
    union {
        float    f;
        int32_t  i;
    } value;              // 4 bytes
    uint8_t  flags;       // 1 byte (bit 0: aggregated, bit 1: degraded mode, bit 2: stuck/error suspected)
    uint16_t crc;         // 2 bytes
} sensor_frame_fixed_t;    // Total: 12 bytes

// Frame Family 2: Bounded variable-length alphanumeric (e.g. barcodes)
typedef struct __attribute__((packed)) {
    uint8_t  schema_id;
    uint32_t timestamp;   // relative ms since boot
    uint8_t  length;
    char     payload[32]; // Statically bounded max length
    uint8_t  flags;
    uint16_t crc;
} sensor_frame_var_t;
```

Fits ~1,000 cached readings (~16 minutes at 1Hz) in under 10% of the MCU's RAM.

### 3.4 Polymorphic validator core (the "brain" — implemented and tested)

The only part of the system with working, compiled, verified code so far. Lives in `sensor_schema.h` / `sensor_schema.c` / `main.c`, compiles clean under `gcc -Wall -Wextra`, tested entirely on a PC (no hardware required):

```c
typedef enum { SCHEMA_TYPE_FLOAT, SCHEMA_TYPE_INT } SchemaType;
typedef enum { CADENCE_CONTINUOUS, CADENCE_ONE_SHOT } SensorCadence;
typedef bool (*ValidateFn)(const void *data, const void *config);

typedef struct {
    const char   *name;
    SchemaType    type;         // the type tag — checked before any cast is trusted
    SensorCadence cadence;
    ValidateFn    validate;      // function pointer — the polymorphism
    void         *config;        // generic config — paired with the type tag
    size_t        config_size;   // guards against oversized remote writes
} SensorSchema;
```

- `schema_validate(schema, data)` — one call site validates _any_ sensor type; the dispatcher never branches on sensor identity.
- `schema_update_config(schema, incoming_type, new_config, new_config_size)` — the safe path for remote reconfiguration: rejects the update unless the type tag matches **and** the byte size matches exactly, before ever calling `memcpy`.

Verified behavior (actual program output):

```
DHT22_temp: 25.0 -> valid? 1
LDR_raw: 5200 -> valid? 0
Remote config update applied? 1
DHT22_temp: 60.0 -> valid after update? 0
Bad-type config update rejected correctly? 1
```

### 3.5 Sensor taxonomy — two independent axes

|                             | Fixed-width numeric (Float/Int Union)                                                       | Bounded Variable-length alphanumeric (e.g., max 32 bytes)                                                                          |
| --------------------------- | ------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------- |
| **Continuous**              | Full pipeline: bounds-check → aggregate → fixed frame → CRC → adaptive mode control applies | Rare/low priority — bounds-check n/a, no aggregation, length-prefixed frame                                                        |
| **One-shot** (e.g. barcode) | Bounds-check → **no aggregation** → small fixed frame → CRC → mode control never engages    | Checksum-check (format-specific, e.g. UPC/EAN check digit) → **no aggregation** → timeout-delimited or length-prefixed frame → CRC |

Barcode-class sensors are explicitly lowest priority — added only if time permits.

### 3.6 Remote reconfiguration channel (designed, not yet wired to real UART)

A config update is a distinct frame type on the same UART link, or optionally a separate I2C control-plane bus (data/control separation, at the cost of a second physical bus). Before any incoming command touches a live config struct, three checks must pass, in order:

1. **Frame integrity** — CRC, same discipline as sensor data
2. **Size match** — payload size must exactly equal the target config's `config_size`
3. **Value sanity** — even a correctly-typed, correctly-sized update can still contain nonsense bounds (e.g. `min > max`) and needs its own check before being committed

Persistence (RAM-only vs. flash-backed, surviving power cycle) is an open decision, not yet made.

### 3.7 Downstream data layer (edge-to-store)

The pipeline as originally scoped stops at "(CSV/DB)" — vague, and not
enough to constitute an actual data engineering story. This layer is
what closes that gap:

- **Ingestion**: the Python host receiver (already doing UART read +
  CRC recheck + schema-aware decode) writes validated readings into a
  real structured store instead of a bare CSV — SQLite is enough to
  start, Postgres if more weight is wanted later. Schema: sensor_id,
  timestamp, value, flags, ingested_at.
- **Transform**: a small scheduled job (cron, or a lightweight
  Python scheduler) runs periodic rollups on top of the raw table —
  hourly/daily min/mean/max per sensor, expressed as SQL views or a
  minimal dbt-style model. This is the "orchestration" surface area
  a DE reviewer actually looks for.
- **Query layer**: a thin access point on top of the store — a
  small FastAPI endpoint or a Streamlit dashboard — so "queryable
  for analysis" is a demonstrable fact, not a claim.

This is the layer that turns the project's story from "embedded
logger with a validation layer" into "validated sensor data at the
edge, ingested into a structured store, transformed and queryable" —
the second sentence is one a DE reviewer recognizes; the first isn't.

## 4. Current status

**Built and verified:**

- Host-testable validator core (`sensor_schema.h/.c`, `main.c`) — compiles clean, runs correctly, demonstrates polymorphic dispatch, a legitimate remote config update, and correct rejection of a mismatched-type update
- Dev toolchain confirmed: Windows + w64devkit (gcc) for host-side "brain" testing, STM32CubeIDE installed for the eventual embedded target

**Not yet done:**

- CubeMX pin configuration (UART pins, ADC pin for LDR, GPIO for DHT22)
- Soldering the Black Pill
- Aggregation module (rolling mean/min/max, O(1) via a statically sized circular array/monotonic-deque, e.g., window size of 10 readings)
- CRC16 implementation and frame packing wired into the schema system
- ISR-driven UART RX + lock-free SPSC ring buffer
- Real UART parsing of remote config commands (the "hands" side of §3.6 — waits for hardware)
- Python host receiver (CRC recheck, schema-aware decode)
- Barcode/one-shot pipeline shape (deprioritized)
- Downstream data layer: structured store (SQLite/Postgres) + scheduled rollup transforms + a thin query/dashboard layer

## 5. Known flaws and open gaps

Ranked roughly by how much they'd actually hurt if ignored:

1. **Schema-version mismatch isn't caught by CRC.** A firmware struct change with a lagging host parser produces frames that are byte-perfect, pass CRC, and decode into garbage values. `schema_id` exists for exactly this but isn't yet actively checked against an expected version on the host.
2. **No back-pressure from host to MCU.** Every adaptive decision reacts to MCU-side state only. A stalled host (disk write, GC pause) causes silent UART FIFO drops the system currently has no way to detect or attribute correctly.
3. **Host re-sync on reboot.** Timestamps are relative (`HAL_GetTick()`) and RAM configs revert to defaults on reboot. The MCU needs to send a boot/session ID in a handshake frame immediately after boot so the host knows to reset its timestamp offset and re-push non-default configs.
4. **Cold-start state is undefined.** At boot, the CRC-failure rolling window has zero samples and buffer occupancy is 0 — needs an explicit starting mode rather than computing a meaningless ratio.
5. **Endianness/packing is an implicit contract.** `__attribute__((packed))` controls padding, not byte order. Works by accident today (both STM32 and typical host machines are little-endian) but isn't pinned explicitly.
6. **`void*` is still the sharpest edge in the design.** The type tag and size check mitigate it, but the risk is real and grows once actual UART-sourced (not simulated) config writes are added.
7. **Current "brain" code isn't Pydantic-level yet**, honestly: `schema_validate` returns a bare `bool` with no failure reason, there's no schema registry (sensors are separate named variables, not looked up dynamically), and aggregation/CRC/framing aren't wired in.

## 6. Bill of materials (summary)

| Item                                                               | Purpose                                            |
| ------------------------------------------------------------------ | -------------------------------------------------- |
| STM32F401CCU6 Black Pill                                           | MCU                                                |
| ST-Link V2                                                         | SWD flashing/debugging                             |
| CP2102 USB-to-UART module                                          | Host link (Black Pill's USB-C is device-mode only) |
| DHT22 (AM2302) module                                              | Temp/humidity sensor                               |
| LDR module                                                         | Light sensor                                       |
| Breadboard, jumper wires, 10kΩ resistors, USB-C + micro-USB cables | Prototyping                                        |

## 7. Roadmap

1. Finish the brain: sliding-window aggregation, CRC16, framing (fixed + COBS), schema registry, descriptive validation failures
2. CubeMX pin configuration
3. Solder the Black Pill
4. Build the hands: ISR-driven UART RX, SPSC ring buffer, ADC read, DHT22 timing-sensitive bit-banged protocol
5. Integrate brain + hands, flash, test on real hardware
6. Python host receiver: CRC recheck, schema-aware decode, version check against `schema_id`
7. Stretch goals: EWMA anomaly flagging, one-shot/barcode pipeline shape, RTOS migration if sensor count/diversity grows
8. Build the downstream data layer: land validated readings in a structured store, add scheduled rollup transforms, expose via a thin query/dashboard layer

## 8. Learning log

Started this project with zero C knowledge. Concepts covered so far, in order: variables and types, functions, `if`/boolean logic, structs, pointers (`&`, `->` vs `.`), function pointers, `void*` and casting, `const` correctness, `sizeof`, `memcpy`, designated initializers.

Working convention: write → compile → run, every time, always with `-Wall -Wextra` enabled.
