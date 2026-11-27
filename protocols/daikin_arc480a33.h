#ifndef DAIKIN_ARC480A33_H
#define DAIKIN_ARC480A33_H

#include "ir_transmitter.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DAIKIN_ARC_LENGTH 19u
#define DAIKIN_ARC_MAX_DURATIONS 320u

typedef enum { DAIKIN_ARC_MODE_DRY=2, DAIKIN_ARC_MODE_COOL=3,
               DAIKIN_ARC_MODE_FAN=6 } daikin_arc_mode_t;
typedef enum { DAIKIN_ARC_FAN_1=3, DAIKIN_ARC_FAN_2=4,
               DAIKIN_ARC_FAN_3=5, DAIKIN_ARC_FAN_4=6,
               DAIKIN_ARC_FAN_5=7,
               DAIKIN_ARC_FAN_AUTO=10 } daikin_arc_fan_t;

typedef struct {
    ir_state_header_t ir;
    uint8_t bytes[DAIKIN_ARC_LENGTH];
} daikin_arc_state_t;

extern const ir_encoder_t IR_ENCODER_DAIKIN152;

void daikin_arc_init(daikin_arc_state_t *state);
void daikin_arc_update_checksum(daikin_arc_state_t *state);
bool daikin_arc_checksum_ok(const daikin_arc_state_t *state);
bool daikin_arc_set_power(daikin_arc_state_t *state, bool on);
bool daikin_arc_set_mode(daikin_arc_state_t *state, daikin_arc_mode_t mode);
bool daikin_arc_set_temperature(daikin_arc_state_t *state, uint8_t celsius);
bool daikin_arc_set_fan(daikin_arc_state_t *state, daikin_arc_fan_t fan);
void daikin_arc_set_swing(daikin_arc_state_t *state, bool on);
void daikin_arc_set_powerful(daikin_arc_state_t *state, bool on);
bool daikin_arc_load_raw(daikin_arc_state_t *state,
                         const uint8_t data[DAIKIN_ARC_LENGTH]);

#ifdef __cplusplus
}
#endif
#endif
