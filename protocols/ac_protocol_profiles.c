#include "ac_protocol_profiles.h"

#include <string.h>

#include "daikin64_r040.h"
#include "daikin_arc480a33.h"
#include "general_arje6.h"
#include "panasonic_ac216.h"
#include "panasonic_ac32.h"
#include "sharp_rg10b.h"

typedef struct {
    uint32_t raw;
    uint8_t swing;
} pa32_saved_state_t;

typedef struct {
    uint8_t power;
    uint8_t temperature_c;
    uint8_t mode;
    uint8_t fan;
} sharp_saved_state_t;

typedef struct {
    uint8_t power;
    uint8_t temperature_c;
    uint8_t mode;
    uint8_t fan;
    uint8_t previous_normal_fan;
} general_arje6_saved_state_t;

static uint8_t three_speed_to_level(unsigned fan, unsigned low,
                                    unsigned medium, unsigned high,
                                    unsigned automatic)
{
    if (fan == automatic) return 0u;
    if (fan == low) return 1u;
    if (fan == medium) return 3u;
    if (fan == high) return 5u;
    return 0u;
}

/* General AR-JE6 -------------------------------------------------------- */

static void general_arje6_profile_init(void *state)
{
    general_arje6_init((general_arje6_state_t *)state);
}

static bool general_arje6_export(const void *state, void *payload)
{
    const general_arje6_state_t *arje6 =
        (const general_arje6_state_t *)state;
    general_arje6_saved_state_t *saved =
        (general_arje6_saved_state_t *)payload;
    saved->power = arje6->power ? 1u : 0u;
    saved->temperature_c = arje6->temperature_c;
    saved->mode = (uint8_t)arje6->mode;
    saved->fan = (uint8_t)arje6->fan;
    saved->previous_normal_fan = (uint8_t)arje6->previous_normal_fan;
    return true;
}

static bool general_arje6_import(void *state, const void *payload)
{
    general_arje6_state_t *arje6 = (general_arje6_state_t *)state;
    const general_arje6_saved_state_t *saved =
        (const general_arje6_saved_state_t *)payload;
    if (saved->power > 1u ||
        saved->previous_normal_fan > GENERAL_ARJE6_FAN_LOW)
        return false;

    general_arje6_init(arje6);
    if (!general_arje6_set_temperature(arje6, saved->temperature_c) ||
        !general_arje6_set_mode(
            arje6, (general_arje6_mode_t)saved->mode) ||
        !general_arje6_set_fan(
            arje6, (general_arje6_fan_t)saved->fan))
        return false;
    arje6->previous_normal_fan =
        (general_arje6_fan_t)saved->previous_normal_fan;
    arje6->power = saved->power != 0u;
    arje6->command = GENERAL_ARJE6_COMMAND_STATE;
    return true;
}

static void general_arje6_status(const void *state, ac_status_t *status)
{
    const general_arje6_state_t *arje6 =
        (const general_arje6_state_t *)state;
    status->power_known = true;
    status->power = arje6->power;
    status->temperature_c = arje6->temperature_c;
    switch (arje6->mode) {
        case GENERAL_ARJE6_MODE_AUTO: status->mode = AC_MODE_AUTO; break;
        case GENERAL_ARJE6_MODE_DRY: status->mode = AC_MODE_DRY; break;
        case GENERAL_ARJE6_MODE_FAN: status->mode = AC_MODE_FAN; break;
        default: status->mode = AC_MODE_COOL; break;
    }
    status->fan_level = three_speed_to_level(
        arje6->fan,
        GENERAL_ARJE6_FAN_LOW,
        GENERAL_ARJE6_FAN_MED,
        GENERAL_ARJE6_FAN_HIGH,
        GENERAL_ARJE6_FAN_AUTO);
    status->quiet = arje6->fan == GENERAL_ARJE6_FAN_QUIET;
    status->swing = AC_SWING_TOGGLE;
}

static bool general_arje6_power(void *state, bool on)
{
    general_arje6_set_power((general_arje6_state_t *)state, on);
    return true;
}

static bool general_arje6_temperature(void *state, uint8_t value)
{
    return general_arje6_set_temperature(
        (general_arje6_state_t *)state, value);
}

static bool general_arje6_mode(void *state, ac_mode_t mode)
{
    general_arje6_mode_t mapped;
    switch (mode) {
        case AC_MODE_AUTO: mapped = GENERAL_ARJE6_MODE_AUTO; break;
        case AC_MODE_COOL: mapped = GENERAL_ARJE6_MODE_COOL; break;
        case AC_MODE_DRY: mapped = GENERAL_ARJE6_MODE_DRY; break;
        case AC_MODE_FAN: mapped = GENERAL_ARJE6_MODE_FAN; break;
        default: return false;
    }
    general_arje6_state_t *arje6 = (general_arje6_state_t *)state;
    if (!general_arje6_set_mode(arje6, mapped)) return false;
    if (mapped == GENERAL_ARJE6_MODE_DRY)
        return general_arje6_set_fan(arje6, GENERAL_ARJE6_FAN_AUTO);
    return true;
}

static bool general_arje6_fan(void *state, uint8_t level)
{
    general_arje6_fan_t fan;
    if (level == 0u) fan = GENERAL_ARJE6_FAN_AUTO;
    else if (level == 1u) fan = GENERAL_ARJE6_FAN_LOW;
    else if (level == 3u) fan = GENERAL_ARJE6_FAN_MED;
    else if (level == 5u) fan = GENERAL_ARJE6_FAN_HIGH;
    else return false;
    return general_arje6_set_fan((general_arje6_state_t *)state, fan);
}

static bool general_arje6_swing(void *state, uint8_t setting)
{
    general_arje6_command_t command;
    if (setting == AC_SWING_TOGGLE)
        command = GENERAL_ARJE6_COMMAND_SWING_TOGGLE;
    else if (setting == AC_SWING_STEP)
        command = GENERAL_ARJE6_COMMAND_SWING_STEP;
    else
        return false;
    return general_arje6_set_command(
        (general_arje6_state_t *)state, command);
}

static bool general_arje6_quiet(void *state, bool on)
{
    general_arje6_set_quiet((general_arje6_state_t *)state, on);
    return true;
}

static void general_arje6_after_send(void *state)
{
    (void)general_arje6_set_command(
        (general_arje6_state_t *)state,
        GENERAL_ARJE6_COMMAND_STATE);
}

const ac_protocol_profile_t AC_PROFILE_GENERAL_ARJE6 = {
    .name = "General AR-JE6",
    .protocol = IR_PROTOCOL_GENERAL_ARJE6,
    .storage_schema = GENERAL_ARJE6_STORAGE_SCHEMA,
    .state_size = sizeof(general_arje6_state_t),
    .maximum_durations = GENERAL_ARJE6_MAX_DURATIONS,
    .storage_size = sizeof(general_arje6_saved_state_t),
    .init = general_arje6_profile_init,
    .storage_export = general_arje6_export,
    .storage_import = general_arje6_import,
    .get_status = general_arje6_status,
    .set_power = general_arje6_power,
    .set_temperature = general_arje6_temperature,
    .set_mode = general_arje6_mode,
    .set_fan = general_arje6_fan,
    .set_swing = general_arje6_swing,
    .set_quiet = general_arje6_quiet,
    .mode_commands = "AUTO, COOL, DRY, FANMODE",
    .fan_commands =
        "FAN 1 (LOW), FAN 3 (MED), FAN 5 (HIGH), FANAUTO",
    .swing_commands = "SWING (toggle), SET (step vertical)",
    .after_send = general_arje6_after_send,
};

/* Daikin ARC480A33 ------------------------------------------------------- */

static void arc_init(void *state)
{
    daikin_arc_init((daikin_arc_state_t *)state);
}

static bool arc_export(const void *state, void *payload)
{
    const daikin_arc_state_t *arc = (const daikin_arc_state_t *)state;
    memcpy(payload, arc->bytes, DAIKIN_ARC_LENGTH);
    return daikin_arc_checksum_ok(arc);
}

static bool arc_import(void *state, const void *payload)
{
    return daikin_arc_load_raw(
        (daikin_arc_state_t *)state,
        (const uint8_t *)payload);
}

static void arc_status(const void *state, ac_status_t *status)
{
    const daikin_arc_state_t *arc = (const daikin_arc_state_t *)state;
    status->power_known = true;
    status->power = (arc->bytes[5] & 0x01u) != 0u;
    status->temperature_c = arc->bytes[6] == 0xC0u
                                ? 0u
                                : arc->bytes[6] / 2u;
    switch ((arc->bytes[5] >> 4) & 0x07u) {
        case DAIKIN_ARC_MODE_DRY: status->mode = AC_MODE_DRY; break;
        case DAIKIN_ARC_MODE_FAN: status->mode = AC_MODE_FAN; break;
        default: status->mode = AC_MODE_COOL; break;
    }
    const uint8_t fan = arc->bytes[8] >> 4;
    status->fan_level = fan == DAIKIN_ARC_FAN_AUTO
                            ? 0u
                            : (fan >= DAIKIN_ARC_FAN_1 &&
                               fan <= DAIKIN_ARC_FAN_5
                                   ? (uint8_t)(fan - 2u)
                                   : 0u);
    status->swing = (arc->bytes[8] & 0x0Fu) == 0x0Fu
                        ? AC_SWING_AUTO
                        : AC_SWING_OFF;
    status->powerful = (arc->bytes[13] & 0x01u) != 0u;
}

static bool arc_power(void *state, bool on)
{
    return daikin_arc_set_power((daikin_arc_state_t *)state, on);
}

static bool arc_temperature(void *state, uint8_t temperature)
{
    return daikin_arc_set_temperature(
        (daikin_arc_state_t *)state,
        temperature);
}

static bool arc_mode(void *state, ac_mode_t mode)
{
    daikin_arc_mode_t mapped;
    switch (mode) {
        case AC_MODE_COOL: mapped = DAIKIN_ARC_MODE_COOL; break;
        case AC_MODE_DRY: mapped = DAIKIN_ARC_MODE_DRY; break;
        case AC_MODE_FAN: mapped = DAIKIN_ARC_MODE_FAN; break;
        default: return false;
    }
    return daikin_arc_set_mode((daikin_arc_state_t *)state, mapped);
}

static bool arc_fan(void *state, uint8_t level)
{
    if (level > 5u) return false;
    const daikin_arc_fan_t fan = level == 0u
                                     ? DAIKIN_ARC_FAN_AUTO
                                     : (daikin_arc_fan_t)(level + 2u);
    return daikin_arc_set_fan((daikin_arc_state_t *)state, fan);
}

static bool arc_swing(void *state, uint8_t setting)
{
    daikin_arc_state_t *arc = (daikin_arc_state_t *)state;
    if (!arc) return false;
    if (setting != AC_SWING_TOGGLE) return false;
    const bool enabled = (arc->bytes[8] & 0x0Fu) == 0x0Fu;
    daikin_arc_set_swing(arc, !enabled);
    return true;
}

static bool arc_powerful(void *state, bool on)
{
    daikin_arc_set_powerful((daikin_arc_state_t *)state, on);
    return true;
}

const ac_protocol_profile_t AC_PROFILE_DAIKIN_ARC480A33 = {
    .name = "Daikin ARC480A33",
    .protocol = IR_PROTOCOL_DAIKIN152,
    .storage_schema = 1u,
    .state_size = sizeof(daikin_arc_state_t),
    .maximum_durations = DAIKIN_ARC_MAX_DURATIONS,
    .storage_size = DAIKIN_ARC_LENGTH,
    .init = arc_init,
    .storage_export = arc_export,
    .storage_import = arc_import,
    .get_status = arc_status,
    .set_power = arc_power,
    .set_temperature = arc_temperature,
    .set_mode = arc_mode,
    .set_fan = arc_fan,
    .set_swing = arc_swing,
    .set_powerful = arc_powerful,
    .mode_commands = "COOL, DRY, FANMODE",
    .swing_commands = "SWING",
};

/* Daikin64 R040 ---------------------------------------------------------- */

static void d64_profile_init(void *state) { d64_init((d64_state_t *)state); }

static bool d64_export_profile(const void *state, void *payload)
{
    const d64_state_t *d64 = (const d64_state_t *)state;
    memcpy(payload, d64->data, D64_PAYLOAD_BYTES);
    return d64_checksum_valid(d64->data);
}

static bool d64_import_profile(void *state, const void *payload)
{
    return d64_load_capture((d64_state_t *)state, (const uint8_t *)payload);
}

static void d64_status_profile(const void *state, ac_status_t *status)
{
    const d64_state_t *d64 = (const d64_state_t *)state;
    status->power_known = false;
    status->temperature_c = d64_get_temperature(d64);
    switch (d64_get_mode(d64)) {
        case D64_MODE_DRY: status->mode = AC_MODE_DRY; break;
        case D64_MODE_FAN: status->mode = AC_MODE_FAN; break;
        case D64_MODE_HEAT: status->mode = AC_MODE_HEAT; break;
        default: status->mode = AC_MODE_COOL; break;
    }
    const d64_fan_t fan = d64_get_fan(d64);
    status->fan_level = three_speed_to_level(
        fan,
        D64_FAN_LOW,
        D64_FAN_MED,
        D64_FAN_HIGH,
        D64_FAN_AUTO);
    status->swing = d64_get_swing(d64) ? AC_SWING_AUTO : AC_SWING_OFF;
    status->powerful = fan == D64_FAN_TURBO;
    status->quiet = fan == D64_FAN_QUIET;
    status->sleep = d64_get_sleep(d64);
}

static bool d64_toggle_profile(void *state)
{
    d64_set_power_toggle((d64_state_t *)state, true);
    return true;
}

static bool d64_temperature_profile(void *state, uint8_t value)
{
    return d64_set_temperature((d64_state_t *)state, value);
}

static bool d64_mode_profile(void *state, ac_mode_t mode)
{
    d64_mode_t mapped;
    switch (mode) {
        case AC_MODE_COOL: mapped = D64_MODE_COOL; break;
        case AC_MODE_DRY: mapped = D64_MODE_DRY; break;
        case AC_MODE_FAN: mapped = D64_MODE_FAN; break;
        case AC_MODE_HEAT: mapped = D64_MODE_HEAT; break;
        default: return false;
    }
    return d64_set_mode((d64_state_t *)state, mapped);
}

static bool d64_fan_profile(void *state, uint8_t level)
{
    d64_fan_t fan;
    if (level == 0u) fan = D64_FAN_AUTO;
    else if (level <= 1u) fan = D64_FAN_LOW;
    else if (level <= 3u) fan = D64_FAN_MED;
    else if (level <= 5u) fan = D64_FAN_HIGH;
    else return false;
    return d64_set_fan((d64_state_t *)state, fan);
}

static bool d64_swing_profile(void *state, uint8_t setting)
{
    if (setting != AC_SWING_OFF && setting != AC_SWING_AUTO) return false;
    d64_set_swing((d64_state_t *)state, setting == AC_SWING_AUTO);
    return true;
}

static bool d64_powerful_profile(void *state, bool on)
{
    d64_set_turbo((d64_state_t *)state, on);
    return true;
}

static bool d64_quiet_profile(void *state, bool on)
{
    d64_set_quiet((d64_state_t *)state, on);
    return true;
}

static bool d64_sleep_profile(void *state, bool on)
{
    d64_set_sleep((d64_state_t *)state, on);
    return true;
}

static void d64_after_send(void *state)
{
    d64_set_power_toggle((d64_state_t *)state, false);
}

const ac_protocol_profile_t AC_PROFILE_DAIKIN64_R040 = {
    .name = "Daikin64 R04089036296A",
    .protocol = IR_PROTOCOL_DAIKIN64,
    .storage_schema = 1u,
    .state_size = sizeof(d64_state_t),
    .maximum_durations = D64_MAX_DURATIONS,
    .storage_size = D64_PAYLOAD_BYTES,
    .init = d64_profile_init,
    .storage_export = d64_export_profile,
    .storage_import = d64_import_profile,
    .get_status = d64_status_profile,
    .set_power_toggle = d64_toggle_profile,
    .set_temperature = d64_temperature_profile,
    .set_mode = d64_mode_profile,
    .set_fan = d64_fan_profile,
    .set_swing = d64_swing_profile,
    .set_powerful = d64_powerful_profile,
    .set_quiet = d64_quiet_profile,
    .set_sleep = d64_sleep_profile,
    .after_send = d64_after_send,
};

/* Panasonic AC216 -------------------------------------------------------- */

static void pa216_profile_init(void *state) { pa216_init((pa216_state_t *)state); }

static bool pa216_export_profile(const void *state, void *payload)
{
    pa216_get_saved_settings(
        (const pa216_state_t *)state,
        (pa216_saved_settings_t *)payload);
    return pa216_check_checksums((const pa216_state_t *)state);
}

static bool pa216_import_profile(void *state, const void *payload)
{
    return pa216_apply_saved_settings(
        (pa216_state_t *)state,
        (const pa216_saved_settings_t *)payload);
}

static void pa216_status_profile(const void *state, ac_status_t *status)
{
    const pa216_state_t *pa = (const pa216_state_t *)state;
    status->power_known = true;
    status->power = pa216_is_on(pa);
    status->temperature_c = pa216_temperature(pa);
    switch (pa216_mode(pa)) {
        case PA216_MODE_AUTO: status->mode = AC_MODE_AUTO; break;
        case PA216_MODE_DRY: status->mode = AC_MODE_DRY; break;
        default: status->mode = AC_MODE_COOL; break;
    }
    status->fan_level = three_speed_to_level(
        pa216_fan(pa),
        PA216_FAN_LOW,
        PA216_FAN_MED,
        PA216_FAN_HIGH,
        PA216_FAN_AUTO);
    status->swing = pa216_swing(pa) == PA216_SWING_AUTO
                        ? AC_SWING_AUTO
                        : (uint8_t)pa216_swing(pa);
}

static bool pa216_power_profile(void *state, bool on)
{
    return pa216_set_power((pa216_state_t *)state, on);
}

static bool pa216_temperature_profile(void *state, uint8_t value)
{
    return pa216_set_temperature((pa216_state_t *)state, value);
}

static bool pa216_mode_profile(void *state, ac_mode_t mode)
{
    pa216_mode_t mapped;
    switch (mode) {
        case AC_MODE_AUTO: mapped = PA216_MODE_AUTO; break;
        case AC_MODE_COOL: mapped = PA216_MODE_COOL; break;
        case AC_MODE_DRY: mapped = PA216_MODE_DRY; break;
        default: return false;
    }
    return pa216_set_mode((pa216_state_t *)state, mapped);
}

static bool pa216_fan_profile(void *state, uint8_t level)
{
    pa216_fan_t fan;
    if (level == 0u) fan = PA216_FAN_AUTO;
    else if (level == 1u) fan = PA216_FAN_LOW;
    else if (level == 3u) fan = PA216_FAN_MED;
    else if (level == 5u) fan = PA216_FAN_HIGH;
    else return false;
    return pa216_set_fan((pa216_state_t *)state, fan);
}

static bool pa216_swing_profile(void *state, uint8_t setting)
{
    if (setting == AC_SWING_AUTO) {
        return pa216_set_swing(
            (pa216_state_t *)state,
            PA216_SWING_AUTO);
    }
    if (setting < AC_SWING_POSITION_1 || setting > AC_SWING_POSITION_5) {
        return false;
    }
    return pa216_set_swing(
        (pa216_state_t *)state,
        (pa216_swing_t)setting);
}

const ac_protocol_profile_t AC_PROFILE_PANASONIC_AC216 = {
    .name = "Panasonic AC216 A75C3623",
    .protocol = IR_PROTOCOL_PANASONIC_AC216,
    .storage_schema = PA216_STORAGE_SCHEMA,
    .state_size = sizeof(pa216_state_t),
    .maximum_durations = PA216_MAX_DURATIONS,
    .storage_size = sizeof(pa216_saved_settings_t),
    .init = pa216_profile_init,
    .storage_export = pa216_export_profile,
    .storage_import = pa216_import_profile,
    .get_status = pa216_status_profile,
    .set_power = pa216_power_profile,
    .set_temperature = pa216_temperature_profile,
    .set_mode = pa216_mode_profile,
    .set_fan = pa216_fan_profile,
    .set_swing = pa216_swing_profile,
    .mode_commands = "AUTO, COOL, DRY",
    .fan_commands = "FAN 1 (LOW), FAN 3 (MED), FAN 5 (HIGH), FANAUTO",
    .swing_commands = "SWINGAUTO, SWING 1..5",
};

/* Panasonic AC32 --------------------------------------------------------- */

static void pa32_profile_init(void *state) { pa32_init((pa32_state_t *)state); }

static bool pa32_export_profile(const void *state, void *payload)
{
    const pa32_state_t *pa = (const pa32_state_t *)state;
    pa32_saved_state_t *saved = (pa32_saved_state_t *)payload;
    saved->raw = pa->raw;
    saved->swing = (uint8_t)pa->swing;
    return true;
}

static bool pa32_import_profile(void *state, const void *payload)
{
    pa32_state_t *pa = (pa32_state_t *)state;
    const pa32_saved_state_t *saved = (const pa32_saved_state_t *)payload;
    pa->raw = saved->raw;
    pa->swing = (pa32_swing_t)saved->swing;
    pa->swing_command = false;
    pa32_set_power_toggle(pa, false);
    const uint8_t mode = pa32_mode(pa);
    const uint8_t fan = pa32_fan(pa);
    return pa32_temperature(pa) >= 16u && pa32_temperature(pa) <= 30u &&
           (mode == PA32_MODE_FAN || mode == PA32_MODE_COOL ||
            mode == PA32_MODE_DRY || mode == PA32_MODE_HEAT ||
            mode == PA32_MODE_AUTO) &&
           (fan == PA32_FAN_LOW || fan == PA32_FAN_MED ||
            fan == PA32_FAN_HIGH || fan == PA32_FAN_AUTO) &&
           (pa32_swing_t)saved->swing >= PA32_SWING_1 &&
           ((pa32_swing_t)saved->swing <= PA32_SWING_5 ||
            (pa32_swing_t)saved->swing == PA32_SWING_AUTO);
}

static void pa32_status_profile(const void *state, ac_status_t *status)
{
    const pa32_state_t *pa = (const pa32_state_t *)state;
    status->power_known = false;
    status->temperature_c = pa32_temperature(pa);
    switch ((pa32_mode_t)pa32_mode(pa)) {
        case PA32_MODE_AUTO: status->mode = AC_MODE_AUTO; break;
        case PA32_MODE_DRY: status->mode = AC_MODE_DRY; break;
        case PA32_MODE_FAN: status->mode = AC_MODE_FAN; break;
        case PA32_MODE_HEAT: status->mode = AC_MODE_HEAT; break;
        default: status->mode = AC_MODE_COOL; break;
    }
    status->fan_level = three_speed_to_level(
        pa32_fan(pa),
        PA32_FAN_LOW,
        PA32_FAN_MED,
        PA32_FAN_HIGH,
        PA32_FAN_AUTO);
    status->swing = pa->swing == PA32_SWING_AUTO
                        ? AC_SWING_AUTO
                        : (uint8_t)pa->swing;
}

static bool pa32_toggle_profile(void *state)
{
    pa32_set_power_toggle((pa32_state_t *)state, true);
    return true;
}

static bool pa32_temperature_profile(void *state, uint8_t value)
{
    return pa32_set_temperature((pa32_state_t *)state, value);
}

static bool pa32_mode_profile(void *state, ac_mode_t mode)
{
    pa32_mode_t mapped;
    switch (mode) {
        case AC_MODE_AUTO: mapped = PA32_MODE_AUTO; break;
        case AC_MODE_COOL: mapped = PA32_MODE_COOL; break;
        case AC_MODE_DRY: mapped = PA32_MODE_DRY; break;
        case AC_MODE_FAN: mapped = PA32_MODE_FAN; break;
        case AC_MODE_HEAT: mapped = PA32_MODE_HEAT; break;
        default: return false;
    }
    return pa32_set_mode((pa32_state_t *)state, mapped);
}

static bool pa32_fan_profile(void *state, uint8_t level)
{
    pa32_fan_t fan;
    if (level == 0u) fan = PA32_FAN_AUTO;
    else if (level <= 1u) fan = PA32_FAN_LOW;
    else if (level <= 3u) fan = PA32_FAN_MED;
    else if (level <= 5u) fan = PA32_FAN_HIGH;
    else return false;
    return pa32_set_fan((pa32_state_t *)state, fan);
}

static bool pa32_swing_profile(void *state, uint8_t setting)
{
    if (setting == AC_SWING_AUTO) {
        return pa32_set_swing_command(
            (pa32_state_t *)state,
            PA32_SWING_AUTO);
    }
    if (setting < AC_SWING_POSITION_1 || setting > AC_SWING_POSITION_5) {
        return false;
    }
    return pa32_set_swing_command(
        (pa32_state_t *)state,
        (pa32_swing_t)setting);
}

static void pa32_after_send(void *state)
{
    pa32_state_t *pa = (pa32_state_t *)state;
    pa32_set_state_command(pa);
    pa32_set_power_toggle(pa, false);
}

const ac_protocol_profile_t AC_PROFILE_PANASONIC_AC32 = {
    .name = "Panasonic AC32 A75C2656",
    .protocol = IR_PROTOCOL_PANASONIC_AC32,
    .storage_schema = 1u,
    .state_size = sizeof(pa32_state_t),
    .maximum_durations = PA32_MAX_DURATIONS,
    .storage_size = sizeof(pa32_saved_state_t),
    .init = pa32_profile_init,
    .storage_export = pa32_export_profile,
    .storage_import = pa32_import_profile,
    .get_status = pa32_status_profile,
    .set_power_toggle = pa32_toggle_profile,
    .set_temperature = pa32_temperature_profile,
    .set_mode = pa32_mode_profile,
    .set_fan = pa32_fan_profile,
    .set_swing = pa32_swing_profile,
    .after_send = pa32_after_send,
};

/* Sharp RG10B ------------------------------------------------------------ */

static void sharp_profile_init(void *state)
{
    sharp_rg10b_init((sharp_rg10b_state_t *)state);
}

static bool sharp_export_profile(const void *state, void *payload)
{
    const sharp_rg10b_state_t *sharp = (const sharp_rg10b_state_t *)state;
    sharp_saved_state_t *saved = (sharp_saved_state_t *)payload;
    saved->power = sharp->power ? 1u : 0u;
    saved->temperature_c = sharp->temperature_c;
    saved->mode = (uint8_t)sharp->mode;
    saved->fan = (uint8_t)sharp->fan;
    return true;
}

static bool sharp_import_profile(void *state, const void *payload)
{
    sharp_rg10b_state_t *sharp = (sharp_rg10b_state_t *)state;
    const sharp_saved_state_t *saved = (const sharp_saved_state_t *)payload;
    if (saved->power > 1u ||
        !sharp_rg10b_set_temperature(sharp, saved->temperature_c) ||
        !sharp_rg10b_set_mode(sharp, (sharp_rg10b_mode_t)saved->mode) ||
        !sharp_rg10b_set_fan(sharp, (sharp_rg10b_fan_t)saved->fan)) {
        return false;
    }
    sharp_rg10b_set_power(sharp, saved->power != 0u);
    return sharp_rg10b_set_command(sharp, SHARP_RG10B_COMMAND_STATE);
}

static void sharp_status_profile(const void *state, ac_status_t *status)
{
    const sharp_rg10b_state_t *sharp = (const sharp_rg10b_state_t *)state;
    status->power_known = true;
    status->power = sharp->power;
    status->temperature_c = sharp->temperature_c;
    switch (sharp->mode) {
        case SHARP_RG10B_AUTO: status->mode = AC_MODE_AUTO; break;
        case SHARP_RG10B_DRY: status->mode = AC_MODE_DRY; break;
        case SHARP_RG10B_FAN_ONLY: status->mode = AC_MODE_FAN; break;
        case SHARP_RG10B_HEAT: status->mode = AC_MODE_HEAT; break;
        default: status->mode = AC_MODE_COOL; break;
    }
    status->fan_level = three_speed_to_level(
        sharp->fan,
        SHARP_RG10B_FAN_LOW,
        SHARP_RG10B_FAN_MED,
        SHARP_RG10B_FAN_HIGH,
        SHARP_RG10B_FAN_AUTO);
    status->swing = AC_SWING_TOGGLE;
}

static bool sharp_power_profile(void *state, bool on)
{
    sharp_rg10b_set_power((sharp_rg10b_state_t *)state, on);
    return true;
}

static bool sharp_temperature_profile(void *state, uint8_t value)
{
    return sharp_rg10b_set_temperature(
        (sharp_rg10b_state_t *)state,
        value);
}

static bool sharp_mode_profile(void *state, ac_mode_t mode)
{
    sharp_rg10b_mode_t mapped;
    switch (mode) {
        case AC_MODE_AUTO: mapped = SHARP_RG10B_AUTO; break;
        case AC_MODE_COOL: mapped = SHARP_RG10B_COOL; break;
        case AC_MODE_DRY: mapped = SHARP_RG10B_DRY; break;
        case AC_MODE_FAN: mapped = SHARP_RG10B_FAN_ONLY; break;
        case AC_MODE_HEAT: mapped = SHARP_RG10B_HEAT; break;
        default: return false;
    }
    return sharp_rg10b_set_mode((sharp_rg10b_state_t *)state, mapped);
}

static bool sharp_fan_profile(void *state, uint8_t level)
{
    sharp_rg10b_fan_t fan;
    if (level == 0u) fan = SHARP_RG10B_FAN_AUTO;
    else if (level == 1u) fan = SHARP_RG10B_FAN_LOW;
    else if (level == 3u) fan = SHARP_RG10B_FAN_MED;
    else if (level == 5u) fan = SHARP_RG10B_FAN_HIGH;
    else return false;
    return sharp_rg10b_set_fan((sharp_rg10b_state_t *)state, fan);
}

static bool sharp_swing_profile(void *state, uint8_t setting)
{
    if (setting != AC_SWING_TOGGLE) return false;
    return sharp_rg10b_set_command(
        (sharp_rg10b_state_t *)state,
        SHARP_RG10B_COMMAND_SWING);
}

static bool sharp_sleep_profile(void *state, bool on)
{
    return sharp_rg10b_set_command(
        (sharp_rg10b_state_t *)state,
        on ? SHARP_RG10B_COMMAND_SLEEP_ON
           : SHARP_RG10B_COMMAND_SLEEP_OFF);
}

static void sharp_after_send(void *state)
{
    (void)sharp_rg10b_set_command(
        (sharp_rg10b_state_t *)state,
        SHARP_RG10B_COMMAND_STATE);
}

const ac_protocol_profile_t AC_PROFILE_SHARP_RG10B = {
    .name = "Sharp RG10B",
    .protocol = IR_PROTOCOL_SHARP_RG10B,
    .storage_schema = 1u,
    .state_size = sizeof(sharp_rg10b_state_t),
    .maximum_durations = SHARP_RG10B_MAX_DURATIONS,
    .storage_size = sizeof(sharp_saved_state_t),
    .init = sharp_profile_init,
    .storage_export = sharp_export_profile,
    .storage_import = sharp_import_profile,
    .get_status = sharp_status_profile,
    .set_power = sharp_power_profile,
    .set_temperature = sharp_temperature_profile,
    .set_mode = sharp_mode_profile,
    .set_fan = sharp_fan_profile,
    .set_swing = sharp_swing_profile,
    .set_sleep = sharp_sleep_profile,
    .fan_commands = "FAN 1 (LOW), FAN 3 (MED), FAN 5 (HIGH), FANAUTO",
    .swing_commands = "SWING",
    .after_send = sharp_after_send,
};
