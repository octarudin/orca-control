#ifndef AC_CONTROLLER_H
#define AC_CONTROLLER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ir_transmitter.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AC_CONTROLLER_STATE_CAPACITY 128u
#define AC_CONTROLLER_WAVEFORM_CAPACITY 512u
#define AC_SWING_OFF 0u
#define AC_SWING_POSITION_1 1u
#define AC_SWING_POSITION_2 2u
#define AC_SWING_POSITION_3 3u
#define AC_SWING_POSITION_4 4u
#define AC_SWING_POSITION_5 5u
#define AC_SWING_STEP 253u
#define AC_SWING_TOGGLE 254u
#define AC_SWING_AUTO 255u

typedef enum {
    AC_MODE_AUTO = 0,
    AC_MODE_COOL,
    AC_MODE_DRY,
    AC_MODE_FAN,
    AC_MODE_HEAT
} ac_mode_t;

typedef struct {
    bool power_known;
    bool power;
    uint8_t temperature_c;
    ac_mode_t mode;
    uint8_t fan_level; /* 0 means automatic. */
    uint8_t swing;
    bool powerful;
    bool quiet;
    bool sleep;
} ac_status_t;

typedef struct ac_protocol_profile {
    const char *name;
    ir_protocol_t protocol;
    uint16_t storage_schema;
    size_t state_size;
    size_t maximum_durations;
    size_t storage_size;

    void (*init)(void *state);
    bool (*storage_export)(const void *state, void *payload);
    bool (*storage_import)(void *state, const void *payload);
    void (*get_status)(const void *state, ac_status_t *status);

    bool (*set_power)(void *state, bool on);
    bool (*set_power_toggle)(void *state);
    bool (*set_temperature)(void *state, uint8_t celsius);
    bool (*set_mode)(void *state, ac_mode_t mode);
    bool (*set_fan)(void *state, uint8_t level);
    bool (*set_swing)(void *state, uint8_t setting);
    bool (*set_powerful)(void *state, bool on);
    bool (*set_quiet)(void *state, bool on);
    bool (*set_sleep)(void *state, bool on);

    /* Optional protocol-specific command summaries used by HELP. */
    const char *mode_commands;
    const char *fan_commands;
    const char *swing_commands;

    /* Clear one-shot flags only after a successful physical transmission. */
    void (*after_send)(void *state);
} ac_protocol_profile_t;

typedef struct {
    const ac_protocol_profile_t *profile;
    int tx_gpio;
    bool tx_inverted;
} ac_controller_config_t;

#define AC_CONTROLLER_CONFIG_DEFAULT(protocol_profile, gpio_number) \
    {                                                               \
        .profile = (protocol_profile),                               \
        .tx_gpio = (gpio_number),                                    \
        .tx_inverted = false                                         \
    }

typedef union {
    long double alignment;
    void *pointer_alignment;
    uint8_t bytes[AC_CONTROLLER_STATE_CAPACITY];
} ac_controller_state_storage_t;

typedef struct {
    ac_controller_config_t config;
    ac_controller_state_storage_t state;
    ir_tx_t transmitter;
    ir_waveform_t waveform;
    uint32_t waveform_storage[AC_CONTROLLER_WAVEFORM_CAPACITY];
    bool initialized;
    bool started;
} ac_controller_t;

ir_result_t ac_controller_start(
    ac_controller_t *controller,
    const ac_controller_config_t *config);
ir_result_t ac_controller_stop(ac_controller_t *controller);

ir_result_t ac_controller_save(ac_controller_t *controller);
ir_result_t ac_controller_load(ac_controller_t *controller);
ir_result_t ac_controller_send(ac_controller_t *controller);

ir_result_t ac_controller_set_power(ac_controller_t *controller, bool on);
ir_result_t ac_controller_toggle_power(ac_controller_t *controller);
ir_result_t ac_controller_set_temperature(
    ac_controller_t *controller,
    uint8_t celsius);
ir_result_t ac_controller_set_mode(
    ac_controller_t *controller,
    ac_mode_t mode);
ir_result_t ac_controller_set_fan(
    ac_controller_t *controller,
    uint8_t level);
ir_result_t ac_controller_set_swing(
    ac_controller_t *controller,
    uint8_t setting);
ir_result_t ac_controller_set_powerful(
    ac_controller_t *controller,
    bool on);
ir_result_t ac_controller_set_quiet(
    ac_controller_t *controller,
    bool on);
ir_result_t ac_controller_set_sleep(
    ac_controller_t *controller,
    bool on);

ir_result_t ac_controller_get_status(
    const ac_controller_t *controller,
    ac_status_t *status);

#ifdef __cplusplus
}
#endif

#endif
