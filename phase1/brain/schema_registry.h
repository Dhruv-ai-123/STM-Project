#ifndef SCHEMA_REGISTRY_H
#define SCHEMA_REGISTRY_H

// =============================================================================
// Schema Registry — named sensor lookup table
//
// Architecture ref: ARCHITECTURE.md §3.4 ("no sensor-specific if statements
// scattered through the pipeline. A sensor is declared once and the same
// generic dispatch code handles all of them")
//
// This replaces the pattern of separate named SensorSchema variables.
// registry_get(schema_id) returns a pointer to the matching schema — O(N) scan,
// acceptable for N <= 16 sensors.
//
// schema_version must match the version in schema_registry.json on the host.
// A mismatch means firmware and host are out of sync (ARCHITECTURE.md §5 flaw #1).
// =============================================================================

#include "sensor_schema.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Bump this whenever sensor_frame_fixed_t layout changes.
// Must match schema_registry.json "schema_version" field on the Python host.
#define SCHEMA_VERSION 1

// IDs for each known sensor (matches schema_id field in frames)
#define SCHEMA_ID_DHT22_TEMP  0
#define SCHEMA_ID_DHT22_HUM   1
#define SCHEMA_ID_LDR         2

// Number of sensors in the registry
#define SCHEMA_REGISTRY_SIZE  3

// Initialise registry (populates configs, states, assigns schemas).
// Must be called before any schema_validate or registry_get calls.
void registry_init(void);

// Look up a schema by its ID.
// Returns pointer to the SensorSchema, or NULL if id is out of range.
SensorSchema *registry_get(uint8_t schema_id);

// Return the schema_version constant for embedding in frames/handshakes.
uint8_t registry_get_version(void);

#ifdef __cplusplus
}
#endif

#endif // SCHEMA_REGISTRY_H
