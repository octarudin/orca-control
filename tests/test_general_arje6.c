#include "general_arje6.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void check_state(
    uint8_t temperature,
    general_arje6_mode_t mode,
    general_arje6_fan_t fan,
    bool turn_on,
    uint8_t byte8,
    uint8_t checksum)
{
    general_arje6_state_t state;
    uint8_t actual[GENERAL_ARJE6_STATE_BYTES];
    const uint8_t expected[GENERAL_ARJE6_STATE_BYTES] = {
        0x14, 0x63, 0x00, 0x10, 0x10, 0xFC, 0x08, 0x30,
        byte8, (uint8_t)mode, (uint8_t)fan, 0x00, 0x00, 0x00, checksum
    };

    general_arje6_init(&state);
    assert(general_arje6_set_temperature(&state, temperature));
    assert(general_arje6_set_mode(&state, mode));
    assert(general_arje6_set_fan(&state, fan));
    assert(general_arje6_build_state_frame(&state, turn_on, actual));
    assert(memcmp(actual, expected, sizeof(expected)) == 0);
    assert(general_arje6_validate_state_frame(actual));
}

static void check_short(
    general_arje6_command_t command,
    uint8_t expected_code)
{
    uint8_t actual[GENERAL_ARJE6_SHORT_BYTES];
    const uint8_t expected[GENERAL_ARJE6_SHORT_BYTES] = {
        0x14, 0x63, 0x00, 0x10, 0x10, expected_code
    };
    assert(general_arje6_build_short_frame(command, actual));
    assert(memcmp(actual, expected, sizeof(expected)) == 0);
    assert(general_arje6_validate_short_frame(actual));
}

static void check_waveforms(void)
{
    general_arje6_state_t state;
    uint32_t durations[GENERAL_ARJE6_MAX_DURATIONS];
    ir_waveform_t waveform;

    general_arje6_init(&state);
    ir_waveform_init(&waveform, durations, GENERAL_ARJE6_MAX_DURATIONS);

    assert(ir_encode(&state, &waveform) == IR_OK);
    assert(waveform.count == 100u);
    assert(waveform.carrier_hz == 38000u);
    assert(durations[0] == 3324u && durations[1] == 1574u);
    assert(durations[98] == 448u && durations[99] == 8100u);

    general_arje6_set_power(&state, true);
    assert(ir_encode(&state, &waveform) == IR_OK);
    assert(waveform.count == GENERAL_ARJE6_MAX_DURATIONS);
    assert(durations[242] == 448u && durations[243] == 8100u);
}

int main(void)
{
    check_state(19u, GENERAL_ARJE6_MODE_COOL,
                GENERAL_ARJE6_FAN_HIGH, true, 0x31u, 0x9Du);
    check_state(19u, GENERAL_ARJE6_MODE_COOL,
                GENERAL_ARJE6_FAN_HIGH, false, 0x30u, 0x9Eu);
    check_state(19u, GENERAL_ARJE6_MODE_AUTO,
                GENERAL_ARJE6_FAN_HIGH, false, 0x38u, 0x97u);
    check_state(19u, GENERAL_ARJE6_MODE_DRY,
                GENERAL_ARJE6_FAN_AUTO, false, 0x30u, 0x9Eu);
    check_state(19u, GENERAL_ARJE6_MODE_FAN,
                GENERAL_ARJE6_FAN_HIGH, false, 0x30u, 0x9Cu);
    check_state(19u, GENERAL_ARJE6_MODE_COOL,
                GENERAL_ARJE6_FAN_AUTO, false, 0x30u, 0x9Fu);
    check_state(19u, GENERAL_ARJE6_MODE_COOL,
                GENERAL_ARJE6_FAN_LOW, false, 0x30u, 0x9Cu);
    check_state(19u, GENERAL_ARJE6_MODE_COOL,
                GENERAL_ARJE6_FAN_MED, false, 0x30u, 0x9Du);
    check_state(19u, GENERAL_ARJE6_MODE_COOL,
                GENERAL_ARJE6_FAN_QUIET, false, 0x30u, 0x9Bu);
    check_state(20u, GENERAL_ARJE6_MODE_COOL,
                GENERAL_ARJE6_FAN_HIGH, false, 0x40u, 0x8Eu);
    check_state(21u, GENERAL_ARJE6_MODE_COOL,
                GENERAL_ARJE6_FAN_HIGH, false, 0x50u, 0x7Eu);
    check_state(22u, GENERAL_ARJE6_MODE_COOL,
                GENERAL_ARJE6_FAN_HIGH, false, 0x60u, 0x6Eu);

    check_short(GENERAL_ARJE6_COMMAND_POWER_OFF, 0x02u);
    check_short(GENERAL_ARJE6_COMMAND_SWING_STEP, 0x6Cu);
    check_short(GENERAL_ARJE6_COMMAND_SWING_TOGGLE, 0x6Du);
    check_waveforms();

    puts("General AR-JE6 reference frames and waveforms passed");
    return 0;
}
