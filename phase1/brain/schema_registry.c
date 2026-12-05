#include "schema_registry.h"
#include "sensor_schema.h"
#include <string.h>  // memset

// =============================================================================
// Sensor registry — one-time static initialisation of all sensor schemas.
// All memory is statically allocated (zero malloc).
// =============================================================================

// ---------- Static configs (read-only; could live in flash on MCU) ----------
static const FloatSensorConfig dht22_temp_cfg = {
    .min = -40.0f,
    .max =  80.0f,
    .max_rate_of_change_per_sec = 2.0f   // 2 degC/s is physically impossible for ambient
};

static const FloatSensorConfig dht22_hum_cfg = {
    .min = 0.0f,
    .max = 100.0f,
    .max_rate_of_change_per_sec = 5.0f   // 5%RH/s
};

static const IntSensorConfig ldr_cfg = {
    .min = 0,
    .max = 4095,                         // 12-bit ADC on STM32F401
    .max_rate_of_change_per_sec = 4095   // ADC can swing full range in 1s (light switch)
};

// ---------- Static states (mutable; lives in RAM) ----------
static FloatSensorState dht22_temp_state = {0};
static FloatSensorState dht22_hum_state  = {0};
static IntSensorState   ldr_state        = {0};

// ---------- The registry array ----------
static SensorSchema registry[SCHEMA_REGISTRY_SIZE];

// Forward declarations from sensor_schema.c (the validate functions are not
// declared in sensor_schema.h because they are internal to the dispatcher,
// but we need them here to wire up the registry correctly).
// Note: these are defined in sensor_schema.c and linked in.
ValidationResult validate_float(const void *data, uint32_t timestamp,
                                const void *config, void *state);
ValidationResult validate_int(const void *data, uint32_t timestamp,
                              const void *config, void *state);

void registry_init(void) {
    // Zero all mutable states so re-init gives a clean slate (no stale timestamps)
    memset(&dht22_temp_state, 0, sizeof(dht22_temp_state));
    memset(&dht22_hum_state,  0, sizeof(dht22_hum_state));
    memset(&ldr_state,        0, sizeof(ldr_state));

    registry[SCHEMA_ID_DHT22_TEMP] = (SensorSchema){
        .name        = "DHT22_temp",
        .type        = SCHEMA_TYPE_FLOAT,
        .cadence     = CADENCE_CONTINUOUS,
        .validate    = validate_float,
        .config      = &dht22_temp_cfg,
        .config_size = sizeof(FloatSensorConfig),
        .state       = &dht22_temp_state
    };

    registry[SCHEMA_ID_DHT22_HUM] = (SensorSchema){
        .name        = "DHT22_humidity",
        .type        = SCHEMA_TYPE_FLOAT,
        .cadence     = CADENCE_CONTINUOUS,
        .validate    = validate_float,
        .config      = &dht22_hum_cfg,
        .config_size = sizeof(FloatSensorConfig),
        .state       = &dht22_hum_state
    };

    registry[SCHEMA_ID_LDR] = (SensorSchema){
        .name        = "LDR_raw",
        .type        = SCHEMA_TYPE_INT,
        .cadence     = CADENCE_CONTINUOUS,
        .validate    = validate_int,
        .config      = &ldr_cfg,
        .config_size = sizeof(IntSensorConfig),
        .state       = &ldr_state
    };
}

SensorSchema *registry_get(uint8_t schema_id) {
    if (schema_id >= SCHEMA_REGISTRY_SIZE) return NULL;
    return &registry[schema_id];
}

uint8_t registry_get_version(void) {
    return SCHEMA_VERSION;
}
