#ifndef SENSOR_SCHEMA_H
#define SENSOR_SCHEMA_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// 1. The Type Tags (Enums)
// This enum is our runtime safety net. It tells us what the void* actually points to.
typedef enum { 
    SCHEMA_TYPE_FLOAT, 
    SCHEMA_TYPE_INT
} SchemaType;

typedef enum { 
    CADENCE_CONTINUOUS, 
    CADENCE_ONE_SHOT 
} SensorCadence;

// 2. The Configuration Structs (Static bounds and rules)
// These define what "physically impossible" means for a specific sensor.
typedef struct {
    float min;
    float max;
    float max_rate_of_change_per_sec; // Max allowed change per second
} FloatSensorConfig;

typedef struct {
    int32_t min;
    int32_t max;
    int32_t max_rate_of_change_per_sec;
} IntSensorConfig;

// 3. The State Structs (Historical data)
// We need this to detect rate-of-change spikes and stuck sensors over time.
typedef struct {
    float last_value;
    uint32_t last_timestamp;
    uint16_t stuck_count;
} FloatSensorState;

typedef struct {
    int32_t last_value;
    uint32_t last_timestamp;
    uint16_t stuck_count;
} IntSensorState;

typedef enum {
    VALID_OK = 0,
    ERR_NULL_POINTER,
    ERR_OUT_OF_BOUNDS,
    ERR_RATE_TOO_FAST,
    ERR_SENSOR_STUCK,
    ERR_TYPE_MISMATCH
} ValidationResult;

// 4. The Validation Function Pointer Signature
// Notice everything is void*. This allows ONE function signature to accept ANY struct type.
typedef ValidationResult (*ValidateFn)(const void *data, uint32_t timestamp, const void *config, void *state);

// 5. The Master SensorSchema Struct
typedef struct {
    const char   *name;
    SchemaType    type;          // The crucial type tag for void* safety
    SensorCadence cadence;
    
    ValidateFn    validate;      // The polymorphic function pointer
    
    const void   *config;        // Generic pointer to configuration (Read-Only)
    size_t        config_size;   // Guards against oversized remote writes
    
    void         *state;         // Generic pointer to mutable state (Read/Write)
} SensorSchema;

// 6. The Public Dispatcher Function
// This is the single entry point for all sensor validation.
ValidationResult schema_validate(SensorSchema *schema, const void *data, uint32_t timestamp);

#ifdef __cplusplus
}
#endif

#endif // SENSOR_SCHEMA_H
