#include "daikin_arc480a33.h"
#include <string.h>

#define ARC_CARRIER_HZ 38000u
#define ARC_HEADER_MARK 3492u
#define ARC_HEADER_SPACE 1718u
#define ARC_BIT_MARK 433u
#define ARC_ZERO_SPACE 433u
#define ARC_ONE_SPACE 1529u
#define ARC_GAP 25182u

static ir_result_t arc_encode_internal(const void *input, ir_waveform_t *out);

const ir_encoder_t IR_ENCODER_DAIKIN152 = {
    "Daikin152 ARC480A33", IR_PROTOCOL_DAIKIN152,
    IR_STATE_ABI_VERSION, sizeof(daikin_arc_state_t),
    DAIKIN_ARC_MAX_DURATIONS, arc_encode_internal
};

void daikin_arc_update_checksum(daikin_arc_state_t *state) {
    uint8_t sum = 0;
    if (!state) return;
    for (unsigned i = 0; i < 18; ++i) sum = (uint8_t)(sum + state->bytes[i]);
    state->bytes[18] = sum;
}
bool daikin_arc_checksum_ok(const daikin_arc_state_t *state) {
    uint8_t sum = 0;
    if (!state) return false;
    for (unsigned i = 0; i < 18; ++i) sum = (uint8_t)(sum + state->bytes[i]);
    return sum == state->bytes[18];
}
void daikin_arc_init(daikin_arc_state_t *state) {
    static const uint8_t initial[19] = {
        0x11,0xDA,0x27,0,0,0x31,0x30,0,0x40,0,0,0,0,0,0,0xC5,0,0x08,0
    };
    if (!state) return;
    memset(state, 0, sizeof(*state));
    ir_state_header_init(&state->ir, &IR_ENCODER_DAIKIN152, sizeof(*state));
    memcpy(state->bytes, initial, sizeof(initial));
    daikin_arc_update_checksum(state);
}
bool daikin_arc_set_power(daikin_arc_state_t *s, bool on) {
    if (!s) return false;
    s->bytes[5] = (uint8_t)((s->bytes[5] & ~1u) | (on ? 1u : 0u));
    if (on) s->bytes[16] &= (uint8_t)~0x40u; else s->bytes[16] |= 0x40u;
    daikin_arc_update_checksum(s); return true;
}
bool daikin_arc_set_mode(daikin_arc_state_t *s, daikin_arc_mode_t mode) {
    if (!s || (mode != DAIKIN_ARC_MODE_DRY && mode != DAIKIN_ARC_MODE_COOL &&
               mode != DAIKIN_ARC_MODE_FAN)) return false;
    s->bytes[5] = (uint8_t)((s->bytes[5] & ~0x70u) | ((uint8_t)mode << 4));
    if (mode == DAIKIN_ARC_MODE_DRY) s->bytes[6] = 0xC0;
    else if (s->bytes[6] == 0xC0) s->bytes[6] = 0x30;
    daikin_arc_update_checksum(s); return true;
}
bool daikin_arc_set_temperature(daikin_arc_state_t *s, uint8_t celsius) {
    if (!s || celsius < 16 || celsius > 30) return false;
    s->bytes[6] = (uint8_t)(celsius * 2u); daikin_arc_update_checksum(s); return true;
}
bool daikin_arc_set_fan(daikin_arc_state_t *s, daikin_arc_fan_t fan) {
    if (!s || !((fan >= DAIKIN_ARC_FAN_1 && fan <= DAIKIN_ARC_FAN_5) ||
                fan == DAIKIN_ARC_FAN_AUTO)) return false;
    s->bytes[8] = (uint8_t)(((uint8_t)fan << 4) | (s->bytes[8] & 0x0Fu));
    daikin_arc_update_checksum(s); return true;
}
void daikin_arc_set_swing(daikin_arc_state_t *s, bool on) {
    if (!s) return;
    s->bytes[8] = (uint8_t)((s->bytes[8] & 0xF0u) | (on ? 0x0Fu : 0u));
    daikin_arc_update_checksum(s);
}
void daikin_arc_set_powerful(daikin_arc_state_t *s, bool on) {
    if (!s) return;
    s->bytes[13] = (uint8_t)((s->bytes[13] & ~1u) | (on ? 1u : 0u));
    daikin_arc_update_checksum(s);
}
bool daikin_arc_load_raw(daikin_arc_state_t *s, const uint8_t data[19]) {
    if (!s || !data || data[0] != 0x11 || data[1] != 0xDA || data[2] != 0x27)
        return false;
    uint8_t sum = 0;
    for (unsigned i = 0; i < 18; ++i) sum = (uint8_t)(sum + data[i]);
    if (sum != data[18]) return false;
    memcpy(s->bytes, data, 19); return true;
}

static ir_result_t add(ir_waveform_t *w, uint32_t duration) {
    return ir_waveform_push(w, duration);
}
static ir_result_t arc_encode_internal(const void *input, ir_waveform_t *out) {
    const daikin_arc_state_t *state = (const daikin_arc_state_t *)input;
    if (state->bytes[0] != 0x11 || state->bytes[1] != 0xDA ||
        state->bytes[2] != 0x27 || !daikin_arc_checksum_ok(state))
        return IR_ERROR_INVALID_STATE;
    out->carrier_hz = ARC_CARRIER_HZ;
    out->duty_percent = 50;
    /* Five zero leader bits, no header, followed by a footer. */
    for (unsigned bit = 0; bit < 5; ++bit)
        if (add(out, ARC_BIT_MARK) || add(out, ARC_ZERO_SPACE)) return IR_ERROR_CAPACITY;
    if (add(out, ARC_BIT_MARK) || add(out, ARC_GAP) ||
        add(out, ARC_HEADER_MARK) || add(out, ARC_HEADER_SPACE))
        return IR_ERROR_CAPACITY;
    for (unsigned byte = 0; byte < DAIKIN_ARC_LENGTH; ++byte) {
        for (unsigned bit = 0; bit < 8; ++bit) {
            if (add(out, ARC_BIT_MARK) ||
                add(out, (state->bytes[byte] & (1u << bit)) ? ARC_ONE_SPACE : ARC_ZERO_SPACE))
                return IR_ERROR_CAPACITY;
        }
    }
    if (add(out, ARC_BIT_MARK) || add(out, ARC_GAP)) return IR_ERROR_CAPACITY;
    return out->count == DAIKIN_ARC_MAX_DURATIONS ? IR_OK : IR_ERROR_INVALID_WAVEFORM;
}
