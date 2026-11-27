#include "daikin64_r040.h"
#include <string.h>

#define D64_CARRIER_HZ 38000u
#define D64_LEADER_MARK 9800u
#define D64_LEADER_SPACE 9800u
#define D64_HEADER_MARK 4600u
#define D64_HEADER_SPACE 2500u
#define D64_BIT_MARK 350u
#define D64_ONE_SPACE 954u
#define D64_ZERO_SPACE 382u
#define D64_GAP 20300u
#define D64_MESSAGE_GAP 100000u

static ir_result_t d64_encode_internal(const void *input, ir_waveform_t *out);

const ir_encoder_t IR_ENCODER_DAIKIN64 = {
    "Daikin64 R04089036296A", IR_PROTOCOL_DAIKIN64,
    IR_STATE_ABI_VERSION, sizeof(d64_state_t), D64_MAX_DURATIONS,
    d64_encode_internal
};

static uint8_t bcd(uint8_t n) { return (uint8_t)(((n / 10u) << 4) | (n % 10u)); }
static uint8_t from_bcd(uint8_t n) { return (uint8_t)((n >> 4) * 10u + (n & 15u)); }

uint8_t d64_checksum(const uint8_t data[8]) {
    uint8_t sum = 0;
    if (!data) return 0;
    for (unsigned i = 0; i < 7; ++i)
        sum = (uint8_t)(sum + (data[i] & 0x0Fu) + (data[i] >> 4));
    sum = (uint8_t)(sum + (data[7] & 0x0Fu));
    return (uint8_t)(sum & 0x0Fu);
}

bool d64_checksum_valid(const uint8_t data[8]) {
    return data && ((data[7] >> 4) == d64_checksum(data));
}

void d64_update_checksum(d64_state_t *state) {
    if (!state) return;
    state->data[7] = (uint8_t)((state->data[7] & 0x0Fu) |
                              (d64_checksum(state->data) << 4));
}

void d64_init(d64_state_t *state) {
    static const uint8_t seed[8] = {0x16,0x22,0x17,0x00,0x10,0x10,0x16,0x04};
    if (!state) return;
    memset(state, 0, sizeof(*state));
    ir_state_header_init(&state->ir, &IR_ENCODER_DAIKIN64, sizeof(*state));
    memcpy(state->data, seed, sizeof(seed));
    state->previous_normal_fan = D64_FAN_HIGH;
    d64_update_checksum(state);
}

bool d64_load_capture(d64_state_t *state, const uint8_t payload[8]) {
    if (!state || state->ir.magic != IR_STATE_MAGIC ||
        !d64_checksum_valid(payload)) return false;
    memcpy(state->data, payload, 8);
    const uint8_t fan = (uint8_t)(state->data[1] >> 4);
    state->previous_normal_fan =
        (fan == D64_FAN_QUIET || fan == D64_FAN_TURBO) ? D64_FAN_HIGH : fan;
    return true;
}

bool d64_set_temperature(d64_state_t *state, uint8_t temp) {
    if (!state || temp < D64_MIN_TEMP || temp > D64_MAX_TEMP) return false;
    state->data[6] = bcd(temp); d64_update_checksum(state); return true;
}
bool d64_set_mode(d64_state_t *state, d64_mode_t mode) {
    if (!state || (mode != D64_MODE_COOL && mode != D64_MODE_DRY &&
                   mode != D64_MODE_FAN && mode != D64_MODE_HEAT)) return false;
    state->data[1] = (uint8_t)((state->data[1] & 0xF0u) | (uint8_t)mode);
    d64_update_checksum(state); return true;
}
bool d64_set_fan(d64_state_t *state, d64_fan_t fan) {
    if (!state) return false;
    switch (fan) {
        case D64_FAN_AUTO: case D64_FAN_LOW: case D64_FAN_MED:
        case D64_FAN_HIGH: case D64_FAN_QUIET: case D64_FAN_TURBO: break;
        default: return false;
    }
    if (fan != D64_FAN_QUIET && fan != D64_FAN_TURBO)
        state->previous_normal_fan = (uint8_t)fan;
    state->data[1] = (uint8_t)(((uint8_t)fan << 4) | (state->data[1] & 0x0Fu));
    d64_update_checksum(state); return true;
}
static void special_fan(d64_state_t *state, bool enabled, d64_fan_t special) {
    if (!state) return;
    if (enabled) (void)d64_set_fan(state, special);
    else if ((state->data[1] >> 4) == (uint8_t)special)
        (void)d64_set_fan(state, (d64_fan_t)state->previous_normal_fan);
}
void d64_set_quiet(d64_state_t *s, bool on) { special_fan(s, on, D64_FAN_QUIET); }
void d64_set_turbo(d64_state_t *s, bool on) { special_fan(s, on, D64_FAN_TURBO); }
void d64_set_swing(d64_state_t *s, bool on) {
    if (!s) return;
    s->data[7] = (uint8_t)((s->data[7] & ~1u) | (on ? 1u : 0u));
    d64_update_checksum(s);
}
void d64_set_sleep(d64_state_t *s, bool on) {
    if (!s) return;
    s->data[7] = (uint8_t)((s->data[7] & ~2u) | (on ? 2u : 0u));
    d64_update_checksum(s);
}
void d64_set_power_toggle(d64_state_t *s, bool on) {
    if (!s) return;
    s->data[7] = (uint8_t)((s->data[7] & ~8u) | (on ? 8u : 0u));
    d64_update_checksum(s);
}
uint8_t d64_get_temperature(const d64_state_t *s) { return s ? from_bcd(s->data[6]) : 0; }
d64_mode_t d64_get_mode(const d64_state_t *s) { return (d64_mode_t)(s ? s->data[1] & 0x0Fu : 0); }
d64_fan_t d64_get_fan(const d64_state_t *s) { return (d64_fan_t)(s ? s->data[1] >> 4 : 0); }
bool d64_get_swing(const d64_state_t *s) { return s && (s->data[7] & 1u); }
bool d64_get_sleep(const d64_state_t *s) { return s && (s->data[7] & 2u); }
void d64_export(d64_state_t *s, uint8_t out[8]) {
    if (!s || !out) return;
    d64_update_checksum(s);
    memcpy(out, s->data, 8);
}

static ir_result_t push(ir_waveform_t *w, uint32_t us) {
    return ir_waveform_push(w, us);
}

static ir_result_t d64_encode_internal(const void *input, ir_waveform_t *out) {
    const d64_state_t *state = (const d64_state_t *)input;
    if (!d64_checksum_valid(state->data) || d64_get_temperature(state) < D64_MIN_TEMP ||
        d64_get_temperature(state) > D64_MAX_TEMP) return IR_ERROR_INVALID_STATE;
    out->carrier_hz = D64_CARRIER_HZ;
    out->duty_percent = 50;
    for (unsigned i = 0; i < 2; ++i)
        if (push(out, D64_LEADER_MARK) || push(out, D64_LEADER_SPACE)) return IR_ERROR_CAPACITY;
    if (push(out, D64_HEADER_MARK) || push(out, D64_HEADER_SPACE)) return IR_ERROR_CAPACITY;
    for (unsigned byte = 0; byte < 8; ++byte) {
        for (unsigned bit = 0; bit < 8; ++bit) {
            if (push(out, D64_BIT_MARK) ||
                push(out, (state->data[byte] & (1u << bit)) ? D64_ONE_SPACE : D64_ZERO_SPACE))
                return IR_ERROR_CAPACITY;
        }
    }
    if (push(out, D64_BIT_MARK) || push(out, D64_GAP) ||
        push(out, D64_HEADER_MARK) || push(out, D64_MESSAGE_GAP))
        return IR_ERROR_CAPACITY;
    return out->count == D64_MAX_DURATIONS ? IR_OK : IR_ERROR_INVALID_WAVEFORM;
}
