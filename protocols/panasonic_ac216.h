#ifndef PANASONIC_AC216_H
#define PANASONIC_AC216_H

#include "ir_transmitter.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PA216_STATE_BYTES 27u
#define PA216_MAX_DURATIONS 439u
#define PA216_STORAGE_SCHEMA 1u

typedef enum { PA216_MODE_AUTO=0x00, PA216_MODE_DRY=0x20,
               PA216_MODE_COOL=0x30 } pa216_mode_t;
typedef enum { PA216_FAN_LOW=0x03, PA216_FAN_MED=0x05,
               PA216_FAN_HIGH=0x07, PA216_FAN_AUTO=0x0A } pa216_fan_t;
typedef enum { PA216_SWING_1=0x01, PA216_SWING_2=0x02,
               PA216_SWING_3=0x03, PA216_SWING_4=0x04,
               PA216_SWING_5=0x05, PA216_SWING_AUTO=0x0F } pa216_swing_t;

typedef struct {
    ir_state_header_t ir;
    uint8_t bytes[PA216_STATE_BYTES];
} pa216_state_t;

typedef struct {
    uint8_t power;
    uint8_t temperature_c;
    uint8_t mode;
    uint8_t fan;
    uint8_t swing;
} pa216_saved_settings_t;

extern const ir_encoder_t IR_ENCODER_PANASONIC_AC216;

void pa216_init(pa216_state_t *state);
bool pa216_set_power(pa216_state_t *state, bool on);
bool pa216_set_temperature(pa216_state_t *state, uint8_t celsius);
bool pa216_set_mode(pa216_state_t *state, pa216_mode_t mode);
bool pa216_set_fan(pa216_state_t *state, pa216_fan_t fan);
bool pa216_set_swing(pa216_state_t *state, pa216_swing_t swing);
void pa216_update_checksums(pa216_state_t *state);
bool pa216_check_checksums(const pa216_state_t *state);
bool pa216_is_on(const pa216_state_t *state);
uint8_t pa216_temperature(const pa216_state_t *state);
pa216_mode_t pa216_mode(const pa216_state_t *state);
pa216_fan_t pa216_fan(const pa216_state_t *state);
pa216_swing_t pa216_swing(const pa216_state_t *state);
void pa216_get_saved_settings(const pa216_state_t *state,
                              pa216_saved_settings_t *settings);
bool pa216_apply_saved_settings(pa216_state_t *state,
                                const pa216_saved_settings_t *settings);

#ifdef __cplusplus
}
#endif
#endif
