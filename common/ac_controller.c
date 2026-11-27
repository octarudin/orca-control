#include "ac_controller.h"

#include <string.h>

#include "esp_log.h"

static const char *TAG = "ac-controller";

static void *state_of(ac_controller_t *controller)
{
    return controller->state.bytes;
}

static const void *const_state_of(const ac_controller_t *controller)
{
    return controller->state.bytes;
}

static bool controller_ready(const ac_controller_t *controller)
{
    return controller && controller->initialized &&
           controller->config.profile;
}

ir_result_t ac_controller_save(ac_controller_t *controller)
{
    uint8_t payload[IR_STORAGE_MAX_PAYLOAD];
    if (!controller_ready(controller)) return IR_ERROR_UNINITIALIZED_STATE;

    const ac_protocol_profile_t *profile = controller->config.profile;
    if (!profile->storage_export || profile->storage_size == 0u ||
        profile->storage_size > sizeof(payload)) return IR_ERROR_UNSUPPORTED;

    memset(payload, 0, sizeof(payload));
    if (!profile->storage_export(const_state_of(controller), payload))
        return IR_ERROR_INVALID_STATE;

    return ir_storage_save(profile->protocol, profile->storage_schema,
                           payload, profile->storage_size);
}

ir_result_t ac_controller_load(ac_controller_t *controller)
{
    uint8_t payload[IR_STORAGE_MAX_PAYLOAD];
    if (!controller_ready(controller)) return IR_ERROR_UNINITIALIZED_STATE;

    const ac_protocol_profile_t *profile = controller->config.profile;
    if (!profile->storage_import || profile->storage_size == 0u ||
        profile->storage_size > sizeof(payload)) return IR_ERROR_UNSUPPORTED;

    const ir_result_t result = ir_storage_load(
        profile->protocol, profile->storage_schema,
        payload, profile->storage_size);
    if (result != IR_OK) return result;

    return profile->storage_import(state_of(controller), payload)
               ? IR_OK : IR_ERROR_INVALID_STATE;
}

ir_result_t ac_controller_send(ac_controller_t *controller)
{
    if (!controller_ready(controller) || !controller->started)
        return IR_ERROR_UNINITIALIZED_TRANSMITTER;

    const ac_protocol_profile_t *profile = controller->config.profile;
    ir_result_t result = ir_encode_checked(
        const_state_of(controller), profile->state_size,
        &controller->waveform);
    if (result != IR_OK) return result;

    result = ir_tx_send(&controller->transmitter, &controller->waveform);
    if (result != IR_OK) return result;

    if (profile->after_send) profile->after_send(state_of(controller));

    /* The physical send succeeded. Persistence failure must not cause a
     * one-shot command to be retried. */
    result = ac_controller_save(controller);
    if (result != IR_OK)
        ESP_LOGW(TAG, "NVS save after send: %s", ir_result_string(result));
    return IR_OK;
}

static ir_result_t set_bool_value(
    ac_controller_t *controller,
    bool on,
    bool (*setter)(void *, bool))
{
    if (!controller_ready(controller)) return IR_ERROR_UNINITIALIZED_STATE;
    if (!setter) return IR_ERROR_UNSUPPORTED;
    return setter(state_of(controller), on) ? IR_OK : IR_ERROR_INVALID_STATE;
}

ir_result_t ac_controller_set_power(ac_controller_t *controller, bool on)
{
    return set_bool_value(
        controller, on,
        controller_ready(controller)
            ? controller->config.profile->set_power : NULL);
}

ir_result_t ac_controller_toggle_power(ac_controller_t *controller)
{
    if (!controller_ready(controller)) return IR_ERROR_UNINITIALIZED_STATE;
    if (!controller->config.profile->set_power_toggle)
        return IR_ERROR_UNSUPPORTED;
    return controller->config.profile->set_power_toggle(state_of(controller))
               ? IR_OK : IR_ERROR_INVALID_STATE;
}

ir_result_t ac_controller_set_temperature(
    ac_controller_t *controller, uint8_t celsius)
{
    if (!controller_ready(controller)) return IR_ERROR_UNINITIALIZED_STATE;
    if (!controller->config.profile->set_temperature)
        return IR_ERROR_UNSUPPORTED;
    return controller->config.profile->set_temperature(
               state_of(controller), celsius)
               ? IR_OK : IR_ERROR_INVALID_STATE;
}

ir_result_t ac_controller_set_mode(
    ac_controller_t *controller, ac_mode_t mode)
{
    if (!controller_ready(controller)) return IR_ERROR_UNINITIALIZED_STATE;
    if (!controller->config.profile->set_mode) return IR_ERROR_UNSUPPORTED;
    return controller->config.profile->set_mode(state_of(controller), mode)
               ? IR_OK : IR_ERROR_INVALID_STATE;
}

ir_result_t ac_controller_set_fan(
    ac_controller_t *controller, uint8_t level)
{
    if (!controller_ready(controller)) return IR_ERROR_UNINITIALIZED_STATE;
    if (!controller->config.profile->set_fan) return IR_ERROR_UNSUPPORTED;
    return controller->config.profile->set_fan(state_of(controller), level)
               ? IR_OK : IR_ERROR_INVALID_STATE;
}

ir_result_t ac_controller_set_swing(
    ac_controller_t *controller, uint8_t setting)
{
    if (!controller_ready(controller)) return IR_ERROR_UNINITIALIZED_STATE;
    if (!controller->config.profile->set_swing) return IR_ERROR_UNSUPPORTED;
    return controller->config.profile->set_swing(
               state_of(controller), setting)
               ? IR_OK : IR_ERROR_INVALID_STATE;
}

ir_result_t ac_controller_set_powerful(
    ac_controller_t *controller, bool on)
{
    return set_bool_value(
        controller, on,
        controller_ready(controller)
            ? controller->config.profile->set_powerful : NULL);
}

ir_result_t ac_controller_set_quiet(ac_controller_t *controller, bool on)
{
    return set_bool_value(
        controller, on,
        controller_ready(controller)
            ? controller->config.profile->set_quiet : NULL);
}

ir_result_t ac_controller_set_sleep(ac_controller_t *controller, bool on)
{
    return set_bool_value(
        controller, on,
        controller_ready(controller)
            ? controller->config.profile->set_sleep : NULL);
}

ir_result_t ac_controller_get_status(
    const ac_controller_t *controller, ac_status_t *status)
{
    if (!controller_ready(controller) || !status) return IR_ERROR_ARGUMENT;
    if (!controller->config.profile->get_status) return IR_ERROR_UNSUPPORTED;
    memset(status, 0, sizeof(*status));
    controller->config.profile->get_status(
        const_state_of(controller), status);
    return IR_OK;
}

ir_result_t ac_controller_start(
    ac_controller_t *controller,
    const ac_controller_config_t *config)
{
    if (!controller || !config || !config->profile ||
        !config->profile->init || config->tx_gpio < 0 ||
        config->profile->state_size == 0u ||
        config->profile->state_size > AC_CONTROLLER_STATE_CAPACITY ||
        config->profile->maximum_durations == 0u ||
        config->profile->maximum_durations > AC_CONTROLLER_WAVEFORM_CAPACITY ||
        config->profile->storage_size > IR_STORAGE_MAX_PAYLOAD)
        return IR_ERROR_ARGUMENT;

    memset(controller, 0, sizeof(*controller));
    controller->config = *config;
    config->profile->init(state_of(controller));
    ir_waveform_init(
        &controller->waveform, controller->waveform_storage,
        config->profile->maximum_durations);
    controller->initialized = true;

    ir_result_t result = ir_storage_init();
    if (result == IR_OK) {
        result = ac_controller_load(controller);
        if (result != IR_OK) {
            ESP_LOGW(TAG, "Using %s defaults: %s",
                     config->profile->name, ir_result_string(result));
            config->profile->init(state_of(controller));
            result = ac_controller_save(controller);
        }
    }
    if (result != IR_OK)
        ESP_LOGW(TAG, "NVS unavailable: %s", ir_result_string(result));

    result = ir_tx_init(
        &controller->transmitter, config->tx_gpio, config->tx_inverted);
    if (result != IR_OK) {
        controller->initialized = false;
        return result;
    }
    controller->started = true;

    result = ir_encode_checked(
        const_state_of(controller), config->profile->state_size,
        &controller->waveform);
    if (result != IR_OK) {
        (void)ir_tx_deinit(&controller->transmitter);
        controller->started = false;
        controller->initialized = false;
        return result;
    }
    return IR_OK;
}

ir_result_t ac_controller_stop(ac_controller_t *controller)
{
    if (!controller_ready(controller)) return IR_ERROR_UNINITIALIZED_STATE;

    ir_result_t result = IR_OK;
    if (controller->started)
        result = ir_tx_deinit(&controller->transmitter);
    controller->started = false;
    controller->initialized = false;
    return result;
}
