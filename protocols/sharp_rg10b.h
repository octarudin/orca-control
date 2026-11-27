#ifndef SHARP_RG10B_H
#define SHARP_RG10B_H

#include "ir_transmitter.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SHARP_RG10B_MAX_DURATIONS 299u
#define SHARP_RG10B_MIN_TEMP_C 17u
#define SHARP_RG10B_MAX_TEMP_C 30u

typedef enum { SHARP_RG10B_COOL=0, SHARP_RG10B_DRY,
               SHARP_RG10B_AUTO, SHARP_RG10B_HEAT,
               SHARP_RG10B_FAN_ONLY } sharp_rg10b_mode_t;
typedef enum { SHARP_RG10B_FAN_AUTO=0, SHARP_RG10B_FAN_LOW,
               SHARP_RG10B_FAN_MED,
               SHARP_RG10B_FAN_HIGH } sharp_rg10b_fan_t;
typedef enum { SHARP_RG10B_COMMAND_STATE=0,
               SHARP_RG10B_COMMAND_SWING,
               SHARP_RG10B_COMMAND_LED,
               SHARP_RG10B_COMMAND_SLEEP_ON,
               SHARP_RG10B_COMMAND_SLEEP_OFF } sharp_rg10b_command_t;

typedef struct {
    ir_state_header_t ir;
    bool power;
    uint8_t temperature_c;
    sharp_rg10b_mode_t mode;
    sharp_rg10b_fan_t fan;
    sharp_rg10b_command_t command;
} sharp_rg10b_state_t;

extern const ir_encoder_t IR_ENCODER_SHARP_RG10B;

void sharp_rg10b_init(sharp_rg10b_state_t *state);
bool sharp_rg10b_set_temperature(sharp_rg10b_state_t *state, uint8_t celsius);
bool sharp_rg10b_set_mode(sharp_rg10b_state_t *state, sharp_rg10b_mode_t mode);
bool sharp_rg10b_set_fan(sharp_rg10b_state_t *state, sharp_rg10b_fan_t fan);
void sharp_rg10b_set_power(sharp_rg10b_state_t *state, bool on);
bool sharp_rg10b_set_command(sharp_rg10b_state_t *state,
                             sharp_rg10b_command_t command);

#ifdef __cplusplus
}
#endif
#endif
