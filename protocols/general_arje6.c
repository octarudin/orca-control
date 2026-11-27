#include "general_arje6.h"

#include <string.h>

#define ARJE6_CARRIER_HZ 38000u
#define ARJE6_HEADER_MARK 3324u
#define ARJE6_HEADER_SPACE 1574u
#define ARJE6_BIT_MARK 448u
#define ARJE6_ZERO_SPACE 390u
#define ARJE6_ONE_SPACE 1182u
#define ARJE6_STOP_MARK 448u
#define ARJE6_GAP 8100u

#define ARJE6_SHORT_OFF 0x02u
#define ARJE6_SHORT_SWING_STEP 0x6Cu
#define ARJE6_SHORT_SWING_TOGGLE 0x6Du

static const uint8_t LONG_TEMPLATE[GENERAL_ARJE6_STATE_BYTES] = {
    0x14, 0x63, 0x00, 0x10, 0x10, 0xFC, 0x08, 0x30,
    0x31, 0x01, 0x01, 0x00, 0x00, 0x00, 0x9D
};

static const uint8_t SHORT_PREFIX[5] = {
    0x14, 0x63, 0x00, 0x10, 0x10
};

static ir_result_t general_arje6_encode_internal(
    const void *input,
    ir_waveform_t *out);

const ir_encoder_t IR_ENCODER_GENERAL_ARJE6 = {
    "General AR-JE6",
    IR_PROTOCOL_GENERAL_ARJE6,
    IR_STATE_ABI_VERSION,
    sizeof(general_arje6_state_t),
    GENERAL_ARJE6_MAX_DURATIONS,
    general_arje6_encode_internal
};

static bool valid_mode(general_arje6_mode_t mode)
{
    return mode >= GENERAL_ARJE6_MODE_AUTO &&
           mode <= GENERAL_ARJE6_MODE_FAN;
}

static bool valid_fan(general_arje6_fan_t fan)
{
    return fan >= GENERAL_ARJE6_FAN_AUTO &&
           fan <= GENERAL_ARJE6_FAN_QUIET;
}

static bool valid_state(const general_arje6_state_t *state)
{
    return state &&
           state->temperature_c >= GENERAL_ARJE6_MIN_TEMP_C &&
           state->temperature_c <= GENERAL_ARJE6_MAX_TEMP_C &&
           valid_mode(state->mode) && valid_fan(state->fan);
}

void general_arje6_init(general_arje6_state_t *state)
{
    if (!state) return;
    memset(state, 0, sizeof(*state));
    ir_state_header_init(
        &state->ir, &IR_ENCODER_GENERAL_ARJE6, sizeof(*state));
    state->temperature_c = 19u;
    state->mode = GENERAL_ARJE6_MODE_COOL;
    state->fan = GENERAL_ARJE6_FAN_HIGH;
    state->previous_normal_fan = GENERAL_ARJE6_FAN_HIGH;
    state->power = false;
    state->command = GENERAL_ARJE6_COMMAND_STATE;
}

bool general_arje6_set_temperature(
    general_arje6_state_t *state,
    uint8_t celsius)
{
    if (!state || celsius < GENERAL_ARJE6_MIN_TEMP_C ||
        celsius > GENERAL_ARJE6_MAX_TEMP_C) return false;
    state->temperature_c = celsius;
    return true;
}

bool general_arje6_set_mode(
    general_arje6_state_t *state,
    general_arje6_mode_t mode)
{
    if (!state || !valid_mode(mode)) return false;
    state->mode = mode;
    return true;
}

bool general_arje6_set_fan(
    general_arje6_state_t *state,
    general_arje6_fan_t fan)
{
    if (!state || !valid_fan(fan)) return false;
    if (fan != GENERAL_ARJE6_FAN_QUIET)
        state->previous_normal_fan = fan;
    state->fan = fan;
    return true;
}

void general_arje6_set_power(general_arje6_state_t *state, bool on)
{
    if (!state) return;
    state->power = on;
    state->command = on ? GENERAL_ARJE6_COMMAND_POWER_ON
                        : GENERAL_ARJE6_COMMAND_POWER_OFF;
}

void general_arje6_set_quiet(general_arje6_state_t *state, bool on)
{
    if (!state) return;
    if (on) {
        (void)general_arje6_set_fan(state, GENERAL_ARJE6_FAN_QUIET);
    } else if (state->fan == GENERAL_ARJE6_FAN_QUIET) {
        (void)general_arje6_set_fan(state, state->previous_normal_fan);
    }
}

bool general_arje6_set_command(
    general_arje6_state_t *state,
    general_arje6_command_t command)
{
    if (!state || command < GENERAL_ARJE6_COMMAND_STATE ||
        command > GENERAL_ARJE6_COMMAND_SWING_TOGGLE) return false;
    state->command = command;
    return true;
}

uint8_t general_arje6_checksum(
    const uint8_t frame[GENERAL_ARJE6_STATE_BYTES])
{
    uint8_t total = 0u;
    if (!frame) return 0u;
    for (size_t i = 0u; i + 1u < GENERAL_ARJE6_STATE_BYTES; ++i)
        total = (uint8_t)(total + frame[i]);
    return (uint8_t)(0x9Bu - total);
}

bool general_arje6_build_state_frame(
    const general_arje6_state_t *state,
    bool turn_on_command,
    uint8_t out[GENERAL_ARJE6_STATE_BYTES])
{
    uint8_t frame[GENERAL_ARJE6_STATE_BYTES];
    if (!valid_state(state) || !out) return false;

    memcpy(frame, LONG_TEMPLATE, sizeof(frame));
    frame[8] = (uint8_t)(
        ((state->temperature_c - GENERAL_ARJE6_MIN_TEMP_C) << 4) |
        (state->mode == GENERAL_ARJE6_MODE_AUTO ? 0x08u : 0x00u) |
        (turn_on_command ? 0x01u : 0x00u));
    frame[9] = (uint8_t)state->mode;
    frame[10] = (uint8_t)state->fan;
    frame[14] = general_arje6_checksum(frame);
    memcpy(out, frame, sizeof(frame));
    return true;
}

static bool short_code(
    general_arje6_command_t command,
    uint8_t *code)
{
    if (!code) return false;
    switch (command) {
        case GENERAL_ARJE6_COMMAND_POWER_OFF:
            *code = ARJE6_SHORT_OFF;
            return true;
        case GENERAL_ARJE6_COMMAND_SWING_STEP:
            *code = ARJE6_SHORT_SWING_STEP;
            return true;
        case GENERAL_ARJE6_COMMAND_SWING_TOGGLE:
            *code = ARJE6_SHORT_SWING_TOGGLE;
            return true;
        default:
            return false;
    }
}

bool general_arje6_build_short_frame(
    general_arje6_command_t command,
    uint8_t out[GENERAL_ARJE6_SHORT_BYTES])
{
    uint8_t code = 0u;
    if (!out || !short_code(command, &code)) return false;
    memcpy(out, SHORT_PREFIX, sizeof(SHORT_PREFIX));
    out[5] = code;
    return true;
}

bool general_arje6_validate_state_frame(
    const uint8_t frame[GENERAL_ARJE6_STATE_BYTES])
{
    if (!frame || memcmp(frame, LONG_TEMPLATE, 8u) != 0 ||
        (frame[8] >> 4) >
            (GENERAL_ARJE6_MAX_TEMP_C - GENERAL_ARJE6_MIN_TEMP_C) ||
        (frame[8] & 0x06u) != 0u ||
        ((frame[8] & 0x08u) != 0u &&
         frame[9] != GENERAL_ARJE6_MODE_AUTO) ||
        frame[9] > GENERAL_ARJE6_MODE_FAN ||
        frame[10] > GENERAL_ARJE6_FAN_QUIET ||
        frame[11] != 0u || frame[12] != 0u || frame[13] != 0u)
        return false;
    return frame[14] == general_arje6_checksum(frame);
}

bool general_arje6_validate_short_frame(
    const uint8_t frame[GENERAL_ARJE6_SHORT_BYTES])
{
    if (!frame || memcmp(frame, SHORT_PREFIX, sizeof(SHORT_PREFIX)) != 0)
        return false;
    return frame[5] == ARJE6_SHORT_OFF ||
           frame[5] == ARJE6_SHORT_SWING_STEP ||
           frame[5] == ARJE6_SHORT_SWING_TOGGLE;
}

static ir_result_t append_frame(
    ir_waveform_t *waveform,
    const uint8_t *bytes,
    size_t length)
{
    if (ir_waveform_push(waveform, ARJE6_HEADER_MARK) != IR_OK ||
        ir_waveform_push(waveform, ARJE6_HEADER_SPACE) != IR_OK)
        return IR_ERROR_CAPACITY;

    for (size_t byte = 0u; byte < length; ++byte) {
        for (unsigned bit = 0u; bit < 8u; ++bit) {
            if (ir_waveform_push(waveform, ARJE6_BIT_MARK) != IR_OK ||
                ir_waveform_push(
                    waveform,
                    (bytes[byte] & (1u << bit)) != 0u
                        ? ARJE6_ONE_SPACE : ARJE6_ZERO_SPACE) != IR_OK)
                return IR_ERROR_CAPACITY;
        }
    }

    if (ir_waveform_push(waveform, ARJE6_STOP_MARK) != IR_OK ||
        ir_waveform_push(waveform, ARJE6_GAP) != IR_OK)
        return IR_ERROR_CAPACITY;
    return IR_OK;
}

static ir_result_t general_arje6_encode_internal(
    const void *input,
    ir_waveform_t *out)
{
    const general_arje6_state_t *state =
        (const general_arje6_state_t *)input;
    uint8_t frame[GENERAL_ARJE6_STATE_BYTES];
    size_t length = GENERAL_ARJE6_STATE_BYTES;

    if (!valid_state(state) ||
        state->command < GENERAL_ARJE6_COMMAND_STATE ||
        state->command > GENERAL_ARJE6_COMMAND_SWING_TOGGLE)
        return IR_ERROR_INVALID_STATE;

    switch (state->command) {
        case GENERAL_ARJE6_COMMAND_STATE:
            if (state->power) {
                if (!general_arje6_build_state_frame(state, false, frame))
                    return IR_ERROR_INVALID_STATE;
            } else {
                length = GENERAL_ARJE6_SHORT_BYTES;
                if (!general_arje6_build_short_frame(
                        GENERAL_ARJE6_COMMAND_POWER_OFF, frame))
                    return IR_ERROR_INVALID_STATE;
            }
            break;
        case GENERAL_ARJE6_COMMAND_POWER_ON:
            if (!state->power ||
                !general_arje6_build_state_frame(state, true, frame))
                return IR_ERROR_INVALID_STATE;
            break;
        case GENERAL_ARJE6_COMMAND_POWER_OFF:
        case GENERAL_ARJE6_COMMAND_SWING_STEP:
        case GENERAL_ARJE6_COMMAND_SWING_TOGGLE:
            length = GENERAL_ARJE6_SHORT_BYTES;
            if (!general_arje6_build_short_frame(state->command, frame))
                return IR_ERROR_INVALID_STATE;
            break;
        default:
            return IR_ERROR_INVALID_STATE;
    }

    out->carrier_hz = ARJE6_CARRIER_HZ;
    out->duty_percent = 50u;
    if (append_frame(out, frame, length) != IR_OK)
        return IR_ERROR_CAPACITY;

    const size_t expected = 2u + length * 16u + 2u;
    return out->count == expected ? IR_OK : IR_ERROR_INVALID_WAVEFORM;
}
