# Sensor Expansion Guide

Each sensor below is a self-contained recipe.
Every entry answers the same four questions in the same order:

1. **What changes in the brain** (`schema_registry.c`, `schema_registry.h`, `sensor_schema.h`)
2. **What changes in the hands** (the actual driver code that reads the physical pin)
3. **What changes on the host** (`schema_registry.json`, `receiver.py`)
4. **What errors to expect and what they mean**

Sensors that only need brain changes can be added and smoke-tested on your PC
right now — no hardware required.

---

## Sensor Status at a Glance

| Sensor | Schema ID | Brain done? | Hardware driver? | Frame type |
|---|---|---|---|---|
| DHT22 Temp | 0 | ✅ | ❌ needs hands | `sensor_frame_fixed_t` |
| DHT22 Humidity | 1 | ✅ | ❌ needs hands | `sensor_frame_fixed_t` |
| LDR | 2 | ✅ | ❌ needs hands | `sensor_frame_fixed_t` |
| HC-SR04 | 3 | ❌ add below | ❌ needs hands | `sensor_frame_fixed_t` |
| Rain (analog) | 4 | ❌ add below | ❌ needs hands | `sensor_frame_fixed_t` |
| Vibration SW-420 | 5 | ❌ new type needed | ❌ needs hands | `sensor_frame_fixed_t` |
| Laser break-beam | 6 | ❌ reuses vibration | ❌ needs hands | `sensor_frame_fixed_t` |
| Barcode scanner | 7 | ❌ new type needed | ❌ needs hands | `sensor_frame_var_t` |

---

## Sensor 3: HC-SR04 (Ultrasonic Distance)

### What it does
Emits an ultrasonic pulse on TRIG, measures how long ECHO stays high,
converts pulse width to distance: `distance_mm = (echo_us * 343) / 2000`

Valid range: 2 mm to 4000 mm. Outside that is either too close (cone blind spot)
or too far (signal too weak, no echo returns).

### Brain changes

**`schema_registry.h`** — add the ID constant and bump the size:
```c
#define SCHEMA_ID_HCSR04       3
#define SCHEMA_REGISTRY_SIZE   4   // was 3
```

**`schema_registry.c`** — add config, state, and registry entry:
```c
// Config (read-only, can live in flash)
static const IntSensorConfig hcsr04_cfg = {
    .min = 2,                         // 2mm - below this is the HC-SR04 blind spot
    .max = 4000,                      // 4000mm = 4m - rated max range
    .max_rate_of_change_per_sec = 3000 // 3m/s - fast hand movement toward sensor
};

// State (mutable, lives in RAM)
static IntSensorState hcsr04_state = {0};

// In registry_init(), reset state and add entry:
memset(&hcsr04_state, 0, sizeof(hcsr04_state));

registry[SCHEMA_ID_HCSR04] = (SensorSchema){
    .name        = "HCSR04_distance_mm",
    .type        = SCHEMA_TYPE_INT,
    .cadence     = CADENCE_CONTINUOUS,
    .validate    = validate_int,
    .config      = &hcsr04_cfg,
    .config_size = sizeof(IntSensorConfig),
    .state       = &hcsr04_state
};
```

No new validate function needed — `validate_int` handles this exactly.

### Hands: the physical driver

The HC-SR04 protocol is timing-critical but NOT bit-banged like DHT22.
Use a hardware timer in input-capture mode so the MCU is not blocked:

```c
// --- hcsr04_driver.h ---
#define HCSR04_TRIG_PORT  GPIOB
#define HCSR04_TRIG_PIN   GPIO_PIN_0
#define HCSR04_ECHO_PORT  GPIOB
#define HCSR04_ECHO_PIN   GPIO_PIN_1   // Must be TIMx_CHy pin for input capture

// Call this once in main() setup
void hcsr04_init(void);

// Returns distance in mm, or -1 if no echo within 30ms (object out of range)
int32_t hcsr04_read_mm(void);
```

```c
// --- hcsr04_driver.c ---
// Requires: TIM2 or TIM3 configured in input-capture mode in CubeMX.
// ECHO pin must be routed to the corresponding timer channel pin.

void hcsr04_init(void) {
    // TIM configured by CubeMX. Nothing extra needed here.
}

int32_t hcsr04_read_mm(void) {
    // 1. Send 10µs trigger pulse
    HAL_GPIO_WritePin(HCSR04_TRIG_PORT, HCSR04_TRIG_PIN, GPIO_PIN_SET);
    // __NOP() loop for ~10µs at 84MHz: 840 NOPs
    for (volatile int i = 0; i < 840; i++) __NOP();
    HAL_GPIO_WritePin(HCSR04_TRIG_PORT, HCSR04_TRIG_PIN, GPIO_PIN_RESET);

    // 2. Wait for ECHO to go high (timeout 1ms)
    uint32_t t_start = HAL_GetTick();
    while (HAL_GPIO_ReadPin(HCSR04_ECHO_PORT, HCSR04_ECHO_PIN) == GPIO_PIN_RESET) {
        if (HAL_GetTick() - t_start > 1) return -1; // No echo start
    }

    // 3. Measure how long ECHO stays high (timeout 30ms = ~5m range)
    uint32_t echo_start = HAL_GetTick();
    while (HAL_GPIO_ReadPin(HCSR04_ECHO_PORT, HCSR04_ECHO_PIN) == GPIO_PIN_SET) {
        if (HAL_GetTick() - echo_start > 30) return -1; // Out of range
    }
    uint32_t echo_us = (HAL_GetTick() - echo_start) * 1000; // rough µs (1ms tick)

    // 4. distance = (echo_us * 343) / 2000   [speed of sound 343 m/s]
    return (int32_t)((echo_us * 343UL) / 2000UL);
}
```

> **Note on precision:** `HAL_GetTick()` has 1ms resolution. For better accuracy,
> use `DWT->CYCCNT` (cycle counter) or a TIM in µs mode. 1ms gives ±17mm error
> which is acceptable for most projects. Fix this if you need sub-cm accuracy.

### Host changes

**`schema_registry.json`**:
```json
"3": { "name": "HCSR04_distance_mm", "type": "int", "unit": "mm" }
```

### Errors you will see and what they mean

| `ValidationResult` | What caused it |
|---|---|
| `ERR_OUT_OF_BOUNDS` | Object is in the 0–2mm blind spot, or driver returned -1 (no echo) which then gets passed as a huge number |
| `ERR_RATE_TOO_FAST` | Object moved faster than 3m/s — usually means a wiring glitch or a bounce echo |
| `ERR_SENSOR_STUCK` | `hcsr04_read_mm()` keeps returning the same value — check TRIG/ECHO wiring |

---

## Sensor 4: Rain Sensor (Analog)

### What it does
A resistive pad whose conductivity increases with water coverage.
The module outputs an analog voltage proportional to wetness.
ADC reads it as 0–4095 (12-bit). 0 = very wet (low resistance), 4095 = dry.
Some modules invert this — test yours with a few drops of water.

### Brain changes

**`schema_registry.h`**:
```c
#define SCHEMA_ID_RAIN         4
#define SCHEMA_REGISTRY_SIZE   5   // bump by 1
```

**`schema_registry.c`**:
```c
static const IntSensorConfig rain_cfg = {
    .min = 0,
    .max = 4095,
    .max_rate_of_change_per_sec = 2000  // Rain doesn't appear/disappear instantly
};

static IntSensorState rain_state = {0};

// In registry_init():
memset(&rain_state, 0, sizeof(rain_state));

registry[SCHEMA_ID_RAIN] = (SensorSchema){
    .name        = "Rain_analog",
    .type        = SCHEMA_TYPE_INT,
    .cadence     = CADENCE_CONTINUOUS,
    .validate    = validate_int,
    .config      = &rain_cfg,
    .config_size = sizeof(IntSensorConfig),
    .state       = &rain_state
};
```

Identical pattern to LDR. Zero new code.

### Hands: the physical driver

The rain sensor analog output goes to any ADC pin. In CubeMX:
- Enable `ADC1 → IN5` (or whichever pin you use)
- Set resolution: 12-bit
- Trigger: Software

```c
// In your superloop or sensor polling function:
int32_t rain_read_raw(void) {
    HAL_ADC_Start(&hadc1);
    if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) {
        return (int32_t)HAL_ADC_GetValue(&hadc1);
    }
    return -1; // ADC timeout
}
```

If you share ADC1 with the LDR, configure ADC1 for multi-channel scan mode
in CubeMX (both channels enabled, DMA transfers results into an array).

### Host changes

**`schema_registry.json`**:
```json
"4": { "name": "Rain_analog", "type": "int", "unit": "raw_adc" }
```

### Errors you will see and what they mean

| `ValidationResult` | What caused it |
|---|---|
| `ERR_OUT_OF_BOUNDS` | ADC returned -1 (timeout) — check your ADC channel config |
| `ERR_SENSOR_STUCK` | Module is faulty or pad is fully dry/wet and hasn't changed — normal in stable conditions, not a real error |
| `ERR_RATE_TOO_FAST` | ADC is reading noise — add a 100nF cap between the analog pin and GND |

---

## Sensor 5: Vibration Sensor (SW-420)

### What it does
A spring-ball tilt switch. When vibration shakes the ball off its contact, it
fires a digital HIGH pulse on its output pin. It is NOT a continuous sensor —
it fires events. This is the first sensor that needs `CADENCE_EVENT`.

### New type needed: `CADENCE_EVENT` + `validate_event`

This is the one new concept. Add to **`sensor_schema.h`**:

```c
// In the SensorCadence enum — add EVENT:
typedef enum {
    CADENCE_CONTINUOUS,
    CADENCE_ONE_SHOT,
    CADENCE_EVENT          // ISR-driven, fires asynchronously
} SensorCadence;

// New config for event sensors (debounce only — no bounds apply)
typedef struct {
    uint32_t min_interval_ms;  // Ignore repeat events within this window (debounce)
} EventSensorConfig;

// New state for event sensors
typedef struct {
    uint32_t last_event_ts;   // Timestamp of last accepted event
    uint16_t event_count;     // Total events accepted (not debounced away)
} EventSensorState;
```

Add to **`sensor_schema.h`** — the new ValidationResult for debounce:
```c
// In the ValidationResult enum, add:
ERR_DEBOUNCE_REJECT,   // Event arrived too soon after last one (debounce)
```

Add to **`sensor_schema.c`** — the new validate function:
```c
// Forward declare in schema_registry.c alongside validate_float/validate_int:
ValidationResult validate_event(const void *data, uint32_t timestamp,
                                 const void *config, void *state) {
    if (!data || !config || !state) return ERR_NULL_POINTER;

    const EventSensorConfig *cfg = (const EventSensorConfig *)config;
    EventSensorState *st = (EventSensorState *)state;

    // Debounce: reject if event arrived too soon after the last one
    if (st->last_event_ts != 0) {
        uint32_t dt = timestamp - st->last_event_ts;
        if (dt < cfg->min_interval_ms) {
            return ERR_DEBOUNCE_REJECT;  // Bounce or EMI noise
        }
    }

    // Accept the event — update state
    st->last_event_ts = timestamp;
    st->event_count++;
    return VALID_OK;
}
```

Also update the dispatcher in `schema_validate()` in `sensor_schema.c`:
```c
// Add this block alongside the existing type checks:
if (schema->type == SCHEMA_TYPE_INT && schema->validate == validate_event) {
    // validate_event registered under SCHEMA_TYPE_INT is intentional —
    // the "value" passed is always 1 (event occurred). No type mismatch.
}
```

> **Design note:** We store `EventSensorConfig` under `SCHEMA_TYPE_INT`
> because the frame value is always `1` (the event happened). The type tag
> exists for dispatcher safety, not because the data is a meaningful integer.
> This is a deliberate simplification — it avoids adding `SCHEMA_TYPE_EVENT`
> and keeps the framing path identical.

### Brain changes

**`schema_registry.h`**:
```c
#define SCHEMA_ID_VIBRATION    5
#define SCHEMA_REGISTRY_SIZE   6
```

**`schema_registry.c`**:
```c
static const EventSensorConfig vibration_cfg = {
    .min_interval_ms = 50   // 50ms debounce — ignore events faster than 20Hz
};

static EventSensorState vibration_state = {0};

// In registry_init():
memset(&vibration_state, 0, sizeof(vibration_state));

registry[SCHEMA_ID_VIBRATION] = (SensorSchema){
    .name        = "Vibration_event",
    .type        = SCHEMA_TYPE_INT,     // frame value = 1 (event occurred)
    .cadence     = CADENCE_EVENT,
    .validate    = validate_event,
    .config      = &vibration_cfg,
    .config_size = sizeof(EventSensorConfig),
    .state       = &vibration_state
};
```

### Hands: the physical driver

The SW-420 output pin goes to any GPIO with interrupt capability:

```c
// In CubeMX: set PB5 as GPIO_EXTI5, trigger on RISING edge

// Global flag — set by ISR, cleared by superloop
volatile uint8_t g_vibration_event = 0;
volatile uint32_t g_vibration_ts = 0;

// This is your EXTI callback (auto-generated by CubeMX, just add the body):
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin) {
    if (GPIO_Pin == GPIO_PIN_5) {
        g_vibration_event = 1;
        g_vibration_ts = HAL_GetTick();
    }
}

// In your superloop — poll the flag:
if (g_vibration_event) {
    g_vibration_event = 0;  // Clear first (re-entrant safe for single-core)
    int32_t event_val = 1;
    ValidationResult r = schema_validate(
        registry_get(SCHEMA_ID_VIBRATION), &event_val, g_vibration_ts
    );
    if (r == VALID_OK) {
        // Pack and send the frame
        sensor_frame_fixed_t frame;
        frame_pack_fixed(&frame, SCHEMA_ID_VIBRATION, seq++,
                         g_vibration_ts, 0.0f, 1, false, 0);
        // COBS encode and TX...
    }
    // ERR_DEBOUNCE_REJECT is normal — just discard silently
}
```

### Host changes

**`schema_registry.json`**:
```json
"5": { "name": "Vibration_event", "type": "int", "unit": "event" }
```

### Errors you will see and what they mean

| `ValidationResult` | What caused it |
|---|---|
| `VALID_OK` | Real vibration event accepted |
| `ERR_DEBOUNCE_REJECT` | Second event within 50ms — switch bounce or EMI. Discard silently. |
| `ERR_NULL_POINTER` | State or config not initialized — forgot `memset` in `registry_init()` |

---

## Sensor 6: Laser Break-Beam Sensor

### What it does
A laser emitter + photodetector pair. When an object breaks the beam,
the detector output changes state (HIGH → LOW or LOW → HIGH depending on
the module). Electrically identical to the vibration sensor — a GPIO interrupt.

### Brain changes

**`schema_registry.h`**:
```c
#define SCHEMA_ID_LASER        6
#define SCHEMA_REGISTRY_SIZE   7
```

**`schema_registry.c`**:
```c
static const EventSensorConfig laser_cfg = {
    .min_interval_ms = 10   // 10ms debounce — laser events can be very fast
};

static EventSensorState laser_state = {0};

// In registry_init():
memset(&laser_state, 0, sizeof(laser_state));

registry[SCHEMA_ID_LASER] = (SensorSchema){
    .name        = "Laser_beam_break",
    .type        = SCHEMA_TYPE_INT,
    .cadence     = CADENCE_EVENT,
    .validate    = validate_event,
    .config      = &laser_cfg,
    .config_size = sizeof(EventSensorConfig),
    .state       = &laser_state
};
```

Reuses `validate_event` from sensor 5. No new code.

### Hands: the physical driver

Exactly the same EXTI pattern as vibration. Use a different pin (e.g. PB6).
The only difference: configure the trigger on **BOTH EDGES** if you want to
detect both "beam broken" and "beam restored" as separate events.

```c
// To distinguish beam-break from beam-restore, use the GPIO state as value:
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin) {
    if (GPIO_Pin == GPIO_PIN_6) {
        g_laser_event = 1;
        g_laser_val = HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_6); // 0=broken, 1=restored
        g_laser_ts = HAL_GetTick();
    }
}

// In superloop:
if (g_laser_event) {
    g_laser_event = 0;
    int32_t event_val = g_laser_val;  // 0 or 1
    ValidationResult r = schema_validate(
        registry_get(SCHEMA_ID_LASER), &event_val, g_laser_ts
    );
    if (r == VALID_OK) {
        sensor_frame_fixed_t frame;
        frame_pack_fixed(&frame, SCHEMA_ID_LASER, seq++,
                         g_laser_ts, 0.0f, event_val, false, 0);
        // COBS + TX...
    }
}
```

### Host changes

**`schema_registry.json`**:
```json
"6": { "name": "Laser_beam_break", "type": "int", "unit": "0=break,1=restore" }
```

### Errors you will see and what they mean

| `ValidationResult` | What caused it |
|---|---|
| `VALID_OK` | Real beam event accepted |
| `ERR_DEBOUNCE_REJECT` | Object edge is jittering in the beam — increase `min_interval_ms` |
| `ERR_NULL_POINTER` | State not initialized |

---

## Sensor 7: Barcode Scanner (UART)

### What it does
Most barcode scanners output the decoded barcode string as ASCII over UART
at 9600 or 115200 baud, terminated by `\r\n`. It is a one-shot sensor —
it reads only when a barcode is presented, not continuously.

This is the only sensor that uses `sensor_frame_var_t` instead of
`sensor_frame_fixed_t`. It is also the only sensor needing a new
`validate_string` function.

### New type needed: `validate_string` + `StringSensorConfig/State`

Add to **`sensor_schema.h`**:

```c
// New SchemaType value:
typedef enum {
    SCHEMA_TYPE_FLOAT,
    SCHEMA_TYPE_INT,
    SCHEMA_TYPE_STRING     // For barcode, RFID, QR code payloads
} SchemaType;

// New config for string sensors
typedef struct {
    uint8_t min_length;          // Reject strings shorter than this
    uint8_t max_length;          // Reject strings longer than this (max 32 per frame)
    bool    require_printable;   // If true, reject non-ASCII-printable characters
} StringSensorConfig;

// New state for string sensors
typedef struct {
    uint8_t  last_length;
    uint16_t stuck_count;        // Same barcode scanned N times in a row
} StringSensorState;
```

Add `ERR_INVALID_FORMAT` to the `ValidationResult` enum:
```c
ERR_INVALID_FORMAT,   // String failed format check (non-printable, wrong length)
```

Add to **`sensor_schema.c`**:
```c
ValidationResult validate_string(const void *data, uint32_t timestamp,
                                  const void *config, void *state) {
    if (!data || !config || !state) return ERR_NULL_POINTER;

    const char *str = (const char *)data;
    const StringSensorConfig *cfg = (const StringSensorConfig *)config;
    StringSensorState *st = (StringSensorState *)state;

    // 1. Length check
    uint8_t len = 0;
    while (str[len] != '\0' && len < 32) len++;  // No strlen — avoid libc dependency
    if (len < cfg->min_length || len > cfg->max_length) return ERR_OUT_OF_BOUNDS;

    // 2. Printable ASCII check (optional)
    if (cfg->require_printable) {
        for (uint8_t i = 0; i < len; i++) {
            if (str[i] < 0x20 || str[i] > 0x7E) return ERR_INVALID_FORMAT;
        }
    }

    // 3. Stuck scan check (same barcode scanned repeatedly — likely a scan loop)
    if (len == st->last_length) {
        st->stuck_count++;
    } else {
        st->stuck_count = 0;
    }
    st->last_length = len;

    (void)timestamp;  // Timestamp not used for one-shot — no rate-of-change applies
    return VALID_OK;
}
```

Update the dispatcher in `schema_validate()`:
```c
// Add alongside the existing type checks:
if (schema->type == SCHEMA_TYPE_STRING && schema->validate != validate_string) {
    return ERR_TYPE_MISMATCH;
}
```

### Brain changes

**`schema_registry.h`**:
```c
#define SCHEMA_ID_BARCODE      7
#define SCHEMA_REGISTRY_SIZE   8
```

**`schema_registry.c`**:
```c
static const StringSensorConfig barcode_cfg = {
    .min_length       = 8,    // EAN-8 minimum
    .max_length       = 32,   // Bounded by sensor_frame_var_t payload field
    .require_printable = true
};

static StringSensorState barcode_state = {0};

// In registry_init():
memset(&barcode_state, 0, sizeof(barcode_state));

registry[SCHEMA_ID_BARCODE] = (SensorSchema){
    .name        = "Barcode_payload",
    .type        = SCHEMA_TYPE_STRING,
    .cadence     = CADENCE_ONE_SHOT,
    .validate    = validate_string,
    .config      = &barcode_cfg,
    .config_size = sizeof(StringSensorConfig),
    .state       = &barcode_state
};
```

### Hands: the physical driver

The scanner talks UART. Use USART2 (USART1 is already the host link).
Configure USART2 in CubeMX at the scanner's baud rate (check its manual — usually 9600).

```c
// barcode_driver.c
// Use a small static receive buffer — scanner output is short
#define BARCODE_BUF_SIZE 34   // 32 chars + \r + \n

static char barcode_buf[BARCODE_BUF_SIZE];
static uint8_t barcode_len = 0;
volatile uint8_t barcode_ready = 0;

// Called by USART2 RX interrupt (wire into HAL_UART_RxCpltCallback):
void barcode_uart_rx_char(uint8_t byte) {
    if (byte == '\r' || byte == '\n') {
        if (barcode_len > 0) {
            barcode_buf[barcode_len] = '\0';
            barcode_ready = 1;           // Signal superloop
        }
        barcode_len = 0;                 // Reset for next scan
        return;
    }
    if (barcode_len < BARCODE_BUF_SIZE - 1) {
        barcode_buf[barcode_len++] = (char)byte;
    }
    // If buffer full without \n: overflow — drop and reset
    else { barcode_len = 0; }
}

// In superloop — poll the ready flag:
if (barcode_ready) {
    barcode_ready = 0;
    ValidationResult r = schema_validate(
        registry_get(SCHEMA_ID_BARCODE), barcode_buf, HAL_GetTick()
    );
    if (r == VALID_OK) {
        // Pack as var frame
        sensor_frame_var_t frame;
        frame.frame_type = FRAME_TYPE_DATA;
        frame.schema_id  = SCHEMA_ID_BARCODE;
        frame.seq_num    = seq++;
        frame.timestamp  = HAL_GetTick();
        frame.length     = barcode_len;
        memcpy(frame.payload, barcode_buf, barcode_len);
        frame.flags      = 0;
        // CRC + COBS + TX (var frame path)
    }
}
```

### Host changes

**`schema_registry.json`**:
```json
"7": { "name": "Barcode_payload", "type": "string", "unit": "ascii" }
```

**`receiver.py`** — add var frame parsing (frame type `0x02` or extend `0x01`):
The current receiver handles only `frame_type == 0x01` (fixed frames).
You need to add a branch for var frames:

```python
elif frame_type == 0x02:  # Variable-length frame
    # schema_id(1) + seq(2) + ts(4) + length(1) + payload(32) + flags(1) = 41 bytes payload
    if len(payload) != 41:
        logger.error(f"Invalid var frame length: {len(payload)}")
        return
    schema_id = payload[1]
    seq_num   = struct.unpack('<H', payload[2:4])[0]
    ts        = struct.unpack('<I', payload[4:8])[0]
    length    = payload[8]
    raw_str   = payload[9:9+length].decode('ascii', errors='replace')
    flags     = payload[41]
    logger.info(f"BARCODE: id={schema_id} seq={seq_num} ts={ts} val={raw_str!r}")
    # Insert into DB with value as string column
```

### Errors you will see and what they mean

| `ValidationResult` | What caused it |
|---|---|
| `ERR_OUT_OF_BOUNDS` | Barcode string shorter than 8 chars or longer than 32 |
| `ERR_INVALID_FORMAT` | Non-printable byte in the string — wiring noise on UART RX |
| `VALID_OK` but `stuck_count` rising | Same barcode is being scanned in a loop — scanner trigger is stuck |

---

## Adding a Sensor: Quick Checklist

Use this every time you add a new sensor.

```
Brain (PC — no hardware needed):
[ ] Add #define SCHEMA_ID_xxx  N  in schema_registry.h
[ ] Bump SCHEMA_REGISTRY_SIZE  in schema_registry.h
[ ] Add static config struct   in schema_registry.c
[ ] Add static state struct    in schema_registry.c
[ ] Add memset() call          in registry_init()
[ ] Add registry[...] = entry  in registry_init()
[ ] If new validate function:  add to sensor_schema.c + forward-declare
[ ] Rebuild and run smoke tests: all existing tests must still pass

Host:
[ ] Add entry to schema_registry.json
[ ] If SCHEMA_TYPE_STRING: add var frame parsing branch in receiver.py

Hardware (when you're ready to solder):
[ ] Add driver header/source file
[ ] Wire ISR or polling into superloop
[ ] Test with logic analyzer before trusting data
```

---

## What NOT to do

- **Do not add a sensor to the registry before writing its smoke test.**
  Every new sensor needs at least one `ASSERT` in `main_test.c` that pushes
  a valid reading and checks `VALID_OK`. Otherwise you won't know if the
  config bounds are wrong until real hardware gives you garbage.

- **Do not write the hardware driver before the brain entry passes smoke tests.**
  Brain-first is the design philosophy and it means you can always tell
  whether a problem is in the validation logic or the hardware.

- **Do not reuse the same schema_id for two sensors.**
  The host uses `schema_id` to look up the sensor name in `schema_registry.json`.
  A collision silently misnames your data in the database.
