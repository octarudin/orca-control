#include "panasonic_ac216.h"
#include <string.h>

#define S2 8u
#define MODE_BYTE (S2 + 5u)
#define TEMP_BYTE (S2 + 6u)
#define FAN_SWING_BYTE (S2 + 8u)
#define PA216_CARRIER_HZ 37000u
#define PA216_HEADER_MARK 3456u
#define PA216_HEADER_SPACE 1728u
#define PA216_BIT_MARK 432u
#define PA216_ZERO_SPACE 432u
#define PA216_ONE_SPACE 1296u
#define PA216_STOP_MARK 432u
#define PA216_SECTION_GAP 76200u

static ir_result_t pa216_encode_internal(const void *input, ir_waveform_t *out);
const ir_encoder_t IR_ENCODER_PANASONIC_AC216 = {
    "Panasonic AC216 A75C3623", IR_PROTOCOL_PANASONIC_AC216,
    IR_STATE_ABI_VERSION, sizeof(pa216_state_t), PA216_MAX_DURATIONS,
    pa216_encode_internal
};

static uint8_t sum8(const uint8_t *data, size_t length) {
    uint8_t sum = 0;
    for (size_t i = 0; i < length; ++i) sum = (uint8_t)(sum + data[i]);
    return sum;
}
void pa216_update_checksums(pa216_state_t *state) {
    if (!state) return;
    state->bytes[7] = sum8(state->bytes, 7);
    state->bytes[26] = sum8(state->bytes + 8, 18);
}
bool pa216_check_checksums(const pa216_state_t *state) {
    return state && state->bytes[7] == sum8(state->bytes, 7) &&
           state->bytes[26] == sum8(state->bytes + 8, 18);
}
void pa216_init(pa216_state_t *state) {
    static const uint8_t captured[27] = {
        0x02,0x20,0xE0,0x04,0,0,0,0x06,
        0x02,0x20,0xE0,0x04,0,0x39,0x2E,0x80,0x7F,0,
        0,0x0E,0xE0,0,0,0x81,0,0,0xDB
    };
    if (!state) return;
    memset(state, 0, sizeof(*state));
    ir_state_header_init(&state->ir, &IR_ENCODER_PANASONIC_AC216, sizeof(*state));
    memcpy(state->bytes, captured, sizeof(captured));
    state->bytes[MODE_BYTE] &= (uint8_t)~1u;
    pa216_update_checksums(state);
}
bool pa216_set_power(pa216_state_t *s, bool on) {
    if (!s) return false;
    s->bytes[MODE_BYTE] = (uint8_t)((s->bytes[MODE_BYTE] & ~1u) | (on ? 1u : 0u));
    pa216_update_checksums(s); return true;
}
bool pa216_set_temperature(pa216_state_t *s, uint8_t celsius) {
    if (!s || celsius < 16 || celsius > 30) return false;
    s->bytes[TEMP_BYTE] = (uint8_t)(celsius * 2u); pa216_update_checksums(s); return true;
}
bool pa216_set_mode(pa216_state_t *s, pa216_mode_t mode) {
    if (!s || (mode != PA216_MODE_AUTO && mode != PA216_MODE_DRY &&
               mode != PA216_MODE_COOL)) return false;
    s->bytes[MODE_BYTE] = (uint8_t)((s->bytes[MODE_BYTE] & 0x0Fu) | (uint8_t)mode);
    if (mode == PA216_MODE_DRY) {
        s->bytes[TEMP_BYTE] = 0x32; s->bytes[FAN_SWING_BYTE] = 0xAF;
    } else if (mode == PA216_MODE_AUTO) {
        s->bytes[TEMP_BYTE] = 0xE0; s->bytes[FAN_SWING_BYTE] = 0xAF;
    } else if (s->bytes[TEMP_BYTE] == 0xE0) s->bytes[TEMP_BYTE] = 0x2E;
    pa216_update_checksums(s); return true;
}
bool pa216_set_fan(pa216_state_t *s, pa216_fan_t fan) {
    if (!s || (fan != PA216_FAN_LOW && fan != PA216_FAN_MED &&
               fan != PA216_FAN_HIGH && fan != PA216_FAN_AUTO)) return false;
    s->bytes[FAN_SWING_BYTE] =
        (uint8_t)(((uint8_t)fan << 4) | (s->bytes[FAN_SWING_BYTE] & 0x0Fu));
    pa216_update_checksums(s); return true;
}
bool pa216_set_swing(pa216_state_t *s, pa216_swing_t swing) {
    if (!s || ((swing < PA216_SWING_1 || swing > PA216_SWING_5) &&
               swing != PA216_SWING_AUTO)) return false;
    s->bytes[FAN_SWING_BYTE] =
        (uint8_t)((s->bytes[FAN_SWING_BYTE] & 0xF0u) | (uint8_t)swing);
    pa216_update_checksums(s); return true;
}
bool pa216_is_on(const pa216_state_t *s) { return s && (s->bytes[MODE_BYTE] & 1u); }
uint8_t pa216_temperature(const pa216_state_t *s) {
    return s ? (s->bytes[TEMP_BYTE] == 0xE0 ? 0 : s->bytes[TEMP_BYTE] / 2u) : 0;
}
pa216_mode_t pa216_mode(const pa216_state_t *s) {
    return s ? (pa216_mode_t)(s->bytes[MODE_BYTE] & 0xF0u) : PA216_MODE_AUTO;
}
pa216_fan_t pa216_fan(const pa216_state_t *s) {
    return s ? (pa216_fan_t)(s->bytes[FAN_SWING_BYTE] >> 4) : PA216_FAN_AUTO;
}
pa216_swing_t pa216_swing(const pa216_state_t *s) {
    return s ? (pa216_swing_t)(s->bytes[FAN_SWING_BYTE] & 0x0Fu) : PA216_SWING_AUTO;
}
void pa216_get_saved_settings(const pa216_state_t *s, pa216_saved_settings_t *v) {
    if (!s || !v) return;
    v->power = pa216_is_on(s); v->temperature_c = pa216_temperature(s);
    v->mode = (uint8_t)pa216_mode(s); v->fan = (uint8_t)pa216_fan(s);
    v->swing = (uint8_t)pa216_swing(s);
}
bool pa216_apply_saved_settings(pa216_state_t *s, const pa216_saved_settings_t *v) {
    if (!s || !v || v->power > 1u ||
        (v->mode != PA216_MODE_AUTO && v->mode != PA216_MODE_DRY && v->mode != PA216_MODE_COOL) ||
        (v->fan != PA216_FAN_LOW && v->fan != PA216_FAN_MED &&
         v->fan != PA216_FAN_HIGH && v->fan != PA216_FAN_AUTO) ||
        ((v->swing < PA216_SWING_1 || v->swing > PA216_SWING_5) &&
         v->swing != PA216_SWING_AUTO)) return false;
    if (!pa216_set_mode(s, (pa216_mode_t)v->mode)) return false;
    if (v->mode == PA216_MODE_COOL &&
        (v->temperature_c < 16 || v->temperature_c > 30 ||
         !pa216_set_temperature(s, v->temperature_c))) return false;
    return pa216_set_fan(s, (pa216_fan_t)v->fan) &&
           pa216_set_swing(s, (pa216_swing_t)v->swing) &&
           pa216_set_power(s, v->power != 0);
}

static ir_result_t append_section(ir_waveform_t *w, const uint8_t *bytes,
                                  size_t length) {
    if (ir_waveform_push(w, PA216_HEADER_MARK) ||
        ir_waveform_push(w, PA216_HEADER_SPACE)) return IR_ERROR_CAPACITY;
    for (size_t byte = 0; byte < length; ++byte)
        for (unsigned bit = 0; bit < 8; ++bit)
            if (ir_waveform_push(w, PA216_BIT_MARK) ||
                ir_waveform_push(w, (bytes[byte] & (1u << bit)) ?
                                      PA216_ONE_SPACE : PA216_ZERO_SPACE))
                return IR_ERROR_CAPACITY;
    return ir_waveform_push(w, PA216_STOP_MARK);
}
static ir_result_t pa216_encode_internal(const void *input, ir_waveform_t *out) {
    const pa216_state_t *state = (const pa216_state_t *)input;
    if (!pa216_check_checksums(state)) return IR_ERROR_INVALID_STATE;
    out->carrier_hz = PA216_CARRIER_HZ; out->duty_percent = 50;
    if (append_section(out, state->bytes, 8) != IR_OK ||
        ir_waveform_push(out, PA216_SECTION_GAP) != IR_OK ||
        append_section(out, state->bytes + 8, 19) != IR_OK)
        return IR_ERROR_CAPACITY;
    return out->count == PA216_MAX_DURATIONS ? IR_OK : IR_ERROR_INVALID_WAVEFORM;
}
