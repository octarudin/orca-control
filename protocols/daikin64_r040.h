#ifndef DAIKIN64_R040_H
#define DAIKIN64_R040_H

#include "ir_transmitter.h"

#ifdef __cplusplus
extern "C" {
#endif

#define D64_MIN_TEMP 16u
#define D64_MAX_TEMP 30u
#define D64_PAYLOAD_BYTES 8u
#define D64_MAX_DURATIONS 138u

typedef enum {
    D64_MODE_DRY = 0x1,
    D64_MODE_COOL = 0x2,
    D64_MODE_FAN = 0x4,
    D64_MODE_HEAT = 0x8
} d64_mode_t;

typedef enum {
    D64_FAN_AUTO = 0x1,
    D64_FAN_LOW = 0x8,
    D64_FAN_MED = 0x4,
    D64_FAN_HIGH = 0x2,
    D64_FAN_QUIET = 0x9,
    D64_FAN_TURBO = 0x3
} d64_fan_t;

typedef struct {
    ir_state_header_t ir;
    uint8_t data[D64_PAYLOAD_BYTES];
    uint8_t previous_normal_fan;
} d64_state_t;

extern const ir_encoder_t IR_ENCODER_DAIKIN64;

void d64_init(d64_state_t *state);
bool d64_load_capture(d64_state_t *state, const uint8_t payload[8]);
bool d64_set_temperature(d64_state_t *state, uint8_t celsius);
bool d64_set_mode(d64_state_t *state, d64_mode_t mode);
bool d64_set_fan(d64_state_t *state, d64_fan_t fan);
void d64_set_quiet(d64_state_t *state, bool enabled);
void d64_set_turbo(d64_state_t *state, bool enabled);
void d64_set_swing(d64_state_t *state, bool enabled);
void d64_set_sleep(d64_state_t *state, bool enabled);
void d64_set_power_toggle(d64_state_t *state, bool enabled);
uint8_t d64_get_temperature(const d64_state_t *state);
d64_mode_t d64_get_mode(const d64_state_t *state);
d64_fan_t d64_get_fan(const d64_state_t *state);
bool d64_get_swing(const d64_state_t *state);
bool d64_get_sleep(const d64_state_t *state);
uint8_t d64_checksum(const uint8_t data[8]);
bool d64_checksum_valid(const uint8_t data[8]);
void d64_update_checksum(d64_state_t *state);
void d64_export(d64_state_t *state, uint8_t out[8]);

#ifdef __cplusplus
}
#endif
#endif
