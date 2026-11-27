#ifndef PANASONIC_AC32_H
#define PANASONIC_AC32_H

#include "ir_transmitter.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PA32_MAX_DURATIONS 272u
#define PA32_DEFAULT_RAW UINT32_C(0x0AF73690)

typedef enum { PA32_MODE_FAN=1, PA32_MODE_COOL=2, PA32_MODE_DRY=3,
               PA32_MODE_HEAT=4, PA32_MODE_AUTO=6 } pa32_mode_t;
typedef enum { PA32_FAN_LOW=2, PA32_FAN_MED=4,
               PA32_FAN_HIGH=6, PA32_FAN_AUTO=15 } pa32_fan_t;
typedef enum { PA32_SWING_1=1, PA32_SWING_2=2, PA32_SWING_3=3,
               PA32_SWING_4=4, PA32_SWING_5=5,
               PA32_SWING_AUTO=7 } pa32_swing_t;

typedef struct {
    ir_state_header_t ir;
    uint32_t raw;
    bool swing_command;
    pa32_swing_t swing;
} pa32_state_t;

extern const ir_encoder_t IR_ENCODER_PANASONIC_AC32;

void pa32_init(pa32_state_t *state);
bool pa32_set_temperature(pa32_state_t *state, uint8_t celsius);
bool pa32_set_mode(pa32_state_t *state, pa32_mode_t mode);
bool pa32_set_fan(pa32_state_t *state, pa32_fan_t fan);
void pa32_set_power_toggle(pa32_state_t *state, bool toggle);
bool pa32_set_swing_command(pa32_state_t *state, pa32_swing_t position);
void pa32_set_state_command(pa32_state_t *state);
uint8_t pa32_temperature(const pa32_state_t *state);
uint8_t pa32_mode(const pa32_state_t *state);
uint8_t pa32_fan(const pa32_state_t *state);
bool pa32_power_toggle(const pa32_state_t *state);

#ifdef __cplusplus
}
#endif
#endif
