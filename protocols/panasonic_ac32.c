#include "panasonic_ac32.h"
#include <string.h>

#define PA32_CARRIER_HZ 37000u
#define PA32_HEADER_MARK 3543u
#define PA32_HEADER_SPACE 3450u
#define PA32_DATA_MARK 920u
#define PA32_ZERO_SPACE 828u
#define PA32_ONE_SPACE 2575u
#define PA32_GAP 13946u

static ir_result_t pa32_encode_internal(const void *input, ir_waveform_t *out);
const ir_encoder_t IR_ENCODER_PANASONIC_AC32 = {
    "Panasonic AC32 A75C2656", IR_PROTOCOL_PANASONIC_AC32,
    IR_STATE_ABI_VERSION, sizeof(pa32_state_t), PA32_MAX_DURATIONS,
    pa32_encode_internal
};

static uint32_t modify(uint32_t raw, unsigned shift, uint32_t mask, uint32_t value) {
    return (raw & ~(mask << shift)) | ((value & mask) << shift);
}
void pa32_init(pa32_state_t *state) {
    if (!state) return;
    memset(state, 0, sizeof(*state));
    ir_state_header_init(&state->ir, &IR_ENCODER_PANASONIC_AC32, sizeof(*state));
    state->raw = PA32_DEFAULT_RAW;
    state->swing = PA32_SWING_AUTO;
}
bool pa32_set_temperature(pa32_state_t *s, uint8_t t) {
    if (!s || t < 16 || t > 30) return false;
    s->raw = modify(s->raw, 16, 0xFu, (uint32_t)(t - 15)); return true;
}
bool pa32_set_mode(pa32_state_t *s, pa32_mode_t mode) {
    if (!s || !(mode == PA32_MODE_FAN || mode == PA32_MODE_COOL ||
                mode == PA32_MODE_DRY || mode == PA32_MODE_HEAT ||
                mode == PA32_MODE_AUTO)) return false;
    s->raw = modify(s->raw, 24, 7u, (uint32_t)mode); return true;
}
bool pa32_set_fan(pa32_state_t *s, pa32_fan_t fan) {
    if (!s || !(fan == PA32_FAN_LOW || fan == PA32_FAN_MED ||
                fan == PA32_FAN_HIGH || fan == PA32_FAN_AUTO)) return false;
    s->raw = modify(s->raw, 20, 0xFu, (uint32_t)fan); return true;
}
void pa32_set_power_toggle(pa32_state_t *s, bool toggle) {
    if (s) s->raw = modify(s->raw, 27, 1u, toggle ? 0u : 1u);
}
bool pa32_set_swing_command(pa32_state_t *s, pa32_swing_t position) {
    if (!s || !((position >= PA32_SWING_1 && position <= PA32_SWING_5) ||
                position == PA32_SWING_AUTO)) return false;
    s->swing = position; s->swing_command = true; return true;
}
void pa32_set_state_command(pa32_state_t *s) { if (s) s->swing_command = false; }
uint8_t pa32_temperature(const pa32_state_t *s) { return s ? (uint8_t)(((s->raw >> 16) & 0xFu) + 15) : 0; }
uint8_t pa32_mode(const pa32_state_t *s) { return s ? (uint8_t)((s->raw >> 24) & 7u) : 0; }
uint8_t pa32_fan(const pa32_state_t *s) { return s ? (uint8_t)((s->raw >> 20) & 15u) : 0; }
bool pa32_power_toggle(const pa32_state_t *s) { return s && (((s->raw >> 27) & 1u) == 0); }

static ir_result_t block(ir_waveform_t *w, uint16_t section) {
    const uint8_t bytes[4] = {(uint8_t)section, (uint8_t)section,
                              (uint8_t)(section >> 8), (uint8_t)(section >> 8)};
    if (ir_waveform_push(w, PA32_HEADER_MARK) ||
        ir_waveform_push(w, PA32_HEADER_SPACE)) return IR_ERROR_CAPACITY;
    for (unsigned byte = 0; byte < 4; ++byte)
        for (unsigned bit = 0; bit < 8; ++bit)
            if (ir_waveform_push(w, PA32_DATA_MARK) ||
                ir_waveform_push(w, (bytes[byte] & (1u << bit)) ?
                                      PA32_ONE_SPACE : PA32_ZERO_SPACE))
                return IR_ERROR_CAPACITY;
    return IR_OK;
}
static ir_result_t footer(ir_waveform_t *w) {
    if (ir_waveform_push(w, PA32_HEADER_MARK) ||
        ir_waveform_push(w, PA32_HEADER_SPACE) ||
        ir_waveform_push(w, PA32_DATA_MARK) ||
        ir_waveform_push(w, PA32_GAP)) return IR_ERROR_CAPACITY;
    return IR_OK;
}
static uint16_t swing_code(pa32_swing_t pos) {
    return pos == PA32_SWING_AUTO ? 0x3080u : (uint16_t)(0x32A0u | (uint16_t)pos);
}
static ir_result_t pa32_encode_internal(const void *input, ir_waveform_t *out) {
    const pa32_state_t *state = (const pa32_state_t *)input;
    const uint8_t mode = pa32_mode(state), fan = pa32_fan(state), temp = pa32_temperature(state);
    if (!(mode == PA32_MODE_FAN || mode == PA32_MODE_COOL || mode == PA32_MODE_DRY ||
          mode == PA32_MODE_HEAT || mode == PA32_MODE_AUTO) ||
        !(fan == PA32_FAN_LOW || fan == PA32_FAN_MED || fan == PA32_FAN_HIGH || fan == PA32_FAN_AUTO) ||
        temp < 16 || temp > 30) return IR_ERROR_INVALID_STATE;
    out->carrier_hz = PA32_CARRIER_HZ; out->duty_percent = 50;
    if (state->swing_command) {
        if (!((state->swing >= PA32_SWING_1 && state->swing <= PA32_SWING_5) ||
              state->swing == PA32_SWING_AUTO)) return IR_ERROR_INVALID_STATE;
        const uint16_t raw = swing_code(state->swing);
        for (unsigned repeat = 0; repeat < 3; ++repeat)
            if (block(out, raw) != IR_OK) return IR_ERROR_CAPACITY;
        return footer(out);
    }
    const uint16_t sections[2] = {(uint16_t)(state->raw >> 16), (uint16_t)state->raw};
    for (unsigned section = 0; section < 2; ++section) {
        for (unsigned repeat = 0; repeat < 2; ++repeat)
            if (block(out, sections[section]) != IR_OK) return IR_ERROR_CAPACITY;
        if (footer(out) != IR_OK) return IR_ERROR_CAPACITY;
    }
    return out->count == PA32_MAX_DURATIONS ? IR_OK : IR_ERROR_INVALID_WAVEFORM;
}
