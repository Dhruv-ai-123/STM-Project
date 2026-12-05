#include "sensor_schema.h"

// -----------------------------------------------------------------------------
// Lesson 2: Polymorphism in C via Function Pointers (The Implementation)
// -----------------------------------------------------------------------------

// Validate function for Float-based sensors (e.g., DHT22)
ValidationResult validate_float(const void *data, uint32_t timestamp, const void *config, void *state) {
    // Safety check: Ensure no null pointers were passed
    if (!data || !config || !state) return ERR_NULL_POINTER;

    // 1. SAFE CASTING
    // This is the core of C polymorphism. We know (because of the dispatcher) 
    // that these void* pointers actually hold float data and Float configs/states.
    // We cast them back to their real types so we can interact with them.
    const float *val = (const float *)data;
    const FloatSensorConfig *cfg = (const FloatSensorConfig *)config;
    FloatSensorState *st = (FloatSensorState *)state;

    // 2. HARD BOUNDS CHECK (Does it violate physics?)
    if (*val < cfg->min || *val > cfg->max) {
        return ERR_OUT_OF_BOUNDS;
    }

    // 3. STUCK SENSOR CHECK (Is it a dead sensor repeating itself?)
    // Note: Comparing floats for exact equality can be tricky due to precision,
    // but for simple sensors returning exact bit patterns, this works as a basic check.
    if (*val == st->last_value) {
        st->stuck_count++;
        // We could fail here if stuck_count > threshold, but for now we just track it.
    } else {
        st->stuck_count = 0;
    }

    // 4. RATE OF CHANGE CHECK (Did it jump impossibly fast?)
    if (st->last_timestamp != 0) { // Skip this check on the very first reading
        uint32_t dt = timestamp - st->last_timestamp;
        if (dt > 0) {
            float delta = *val - st->last_value;
            if (delta < 0) delta = -delta; // Get absolute value without including <math.h>
            
            float rate_per_second = (delta * 1000.0f) / (float)dt;
            if (rate_per_second > cfg->max_rate_of_change_per_sec) {
                return ERR_RATE_TOO_FAST;
            }
        }
    }

    // 5. UPDATE MUTABLE STATE
    // Save current readings so the next cycle can use them for history checks
    st->last_value = *val;
    st->last_timestamp = timestamp;

    return VALID_OK;
}

// Validate function for Int-based sensors (e.g., LDR)
ValidationResult validate_int(const void *data, uint32_t timestamp, const void *config, void *state) {
    if (!data || !config || !state) return ERR_NULL_POINTER;

    // 1. SAFE CASTING
    const int32_t *val = (const int32_t *)data;
    const IntSensorConfig *cfg = (const IntSensorConfig *)config;
    IntSensorState *st = (IntSensorState *)state;

    // 2. HARD BOUNDS CHECK
    if (*val < cfg->min || *val > cfg->max) {
        return ERR_OUT_OF_BOUNDS;
    }

    // 3. STUCK SENSOR CHECK
    if (*val == st->last_value) {
        st->stuck_count++;
    } else {
        st->stuck_count = 0;
    }

    // 4. RATE OF CHANGE CHECK
    if (st->last_timestamp != 0) {
        uint32_t dt = timestamp - st->last_timestamp;
        if (dt > 0) {
            int32_t delta = *val - st->last_value;
            if (delta < 0) delta = -delta; // Absolute value
            
            // Calculate rate as "units per second" to avoid integer truncation
            int32_t rate_per_second = (delta * 1000) / (int32_t)dt; 
            if (rate_per_second > cfg->max_rate_of_change_per_sec) {
                return ERR_RATE_TOO_FAST;
            }
        }
    }

    // 5. UPDATE MUTABLE STATE
    st->last_value = *val;
    st->last_timestamp = timestamp;

    return VALID_OK;
}

// -----------------------------------------------------------------------------
// Lesson 3: The Dispatcher (The "Brain's" front door)
// -----------------------------------------------------------------------------

ValidationResult schema_validate(SensorSchema *schema, const void *data, uint32_t timestamp) {
    // Basic null checks
    if (!schema || !data || !schema->validate) return ERR_NULL_POINTER;
    
    // Trust, but verify. Ensure the function pointer matches the data type tag.
    if (schema->type == SCHEMA_TYPE_FLOAT && schema->validate != validate_float) {
        return ERR_TYPE_MISMATCH; // MISMATCH FATAL ERROR
    }
    if (schema->type == SCHEMA_TYPE_INT && schema->validate != validate_int) {
        return ERR_TYPE_MISMATCH; // MISMATCH FATAL ERROR
    }

    // 1. DISPATCH
    // This is the magic. The caller doesn't care if it's an int or float sensor.
    // They just pass `data`, and we use the function pointer assigned to this schema
    // to route it to the correct validation logic (validate_float or validate_int).
    return schema->validate(data, timestamp, schema->config, schema->state);
}
