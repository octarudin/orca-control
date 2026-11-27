#ifndef GENERAL_ARJE6_H
#define GENERAL_ARJE6_H

#include "ir_transmitter.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GENERAL_ARJE6_STATE_BYTES 15u
#define GENERAL_ARJE6_SHORT_BYTES 6u
#define GENERAL_ARJE6_MIN_TEMP_C 16u
#define GENERAL_ARJE6_MAX_TEMP_C 30u
#define GENERAL_ARJE6_MAX_DURATIONS 244u
#define GENERAL_ARJE6_STORAGE_SCHEMA 1u

typedef enum {
    GENERAL_ARJE6_MODE_AUTO = 0,
    GENERAL_ARJE6_MODE_COOL = 1,
    GENERAL_ARJE6_MODE_DRY = 2,
    GENERAL_ARJE6_MODE_FAN = 3
} general_arje6_mode_t;

typedef enum {
    GENERAL_ARJE6_FAN_AUTO = 0,
    GENERAL_ARJE6_FAN_HIGH = 1,
    GENERAL_ARJE6_FAN_MED = 2,
    GENERAL_ARJE6_FAN_LOW = 3,
    GENERAL_ARJE6_FAN_QUIET = 4
} general_arje6_fan_t;

typedef enum {
    GENERAL_ARJE6_COMMAND_STATE = 0,
    GENERAL_ARJE6_COMMAND_POWER_ON,
    GENERAL_ARJE6_COMMAND_POWER_OFF,
    GENERAL_ARJE6_COMMAND_SWING_STEP,
    GENERAL_ARJE6_COMMAND_SWING_TOGGLE
} general_arje6_command_t;

typedef struct {
    ir_state_header_t ir;
    uint8_t temperature_c;
    general_arje6_mode_t mode;
    general_arje6_fan_t fan;
    general_arje6_fan_t previous_normal_fan;
    bool power;
    general_arje6_command_t command;
} general_arje6_state_t;

extern const ir_encoder_t IR_ENCODER_GENERAL_ARJE6;

void general_arje6_init(general_arje6_state_t *state);
bool general_arje6_set_temperature(
    general_arje6_state_t *state,
    uint8_t celsius);
bool general_arje6_set_mode(
    general_arje6_state_t *state,
    general_arje6_mode_t mode);
bool general_arje6_set_fan(
    general_arje6_state_t *state,
    general_arje6_fan_t fan);
void general_arje6_set_power(general_arje6_state_t *state, bool on);
void general_arje6_set_quiet(general_arje6_state_t *state, bool on);
bool general_arje6_set_command(
    general_arje6_state_t *state,
    general_arje6_command_t command);

uint8_t general_arje6_checksum(
    const uint8_t frame[GENERAL_ARJE6_STATE_BYTES]);
bool general_arje6_build_state_frame(
    const general_arje6_state_t *state,
    bool turn_on_command,
    uint8_t out[GENERAL_ARJE6_STATE_BYTES]);
bool general_arje6_build_short_frame(
    general_arje6_command_t command,
    uint8_t out[GENERAL_ARJE6_SHORT_BYTES]);
bool general_arje6_validate_state_frame(
    const uint8_t frame[GENERAL_ARJE6_STATE_BYTES]);
bool general_arje6_validate_short_frame(
    const uint8_t frame[GENERAL_ARJE6_SHORT_BYTES]);

#ifdef __cplusplus
}
#endif

#endif
