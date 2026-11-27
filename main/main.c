#include "esp_log.h"

#include "ac_controller.h"
#include "ac_protocol_profiles.h"
#include "ac_serial_console.h"

#define IR_GPIO 4

static const char *TAG = "app";
static ac_controller_t ac;
static ac_serial_console_t console;

void app_main(void)
{
    const ac_controller_config_t config =
        AC_CONTROLLER_CONFIG_DEFAULT(
            &AC_PROFILE_GENERAL_ARJE6,
            IR_GPIO);

    ir_result_t result = ac_controller_start(&ac, &config);

    if (result != IR_OK) {
        ESP_LOGE(
            TAG,
            "AC controller failed: %s",
            ir_result_string(result));
        return;
    }

    const ac_serial_console_config_t console_config =
        AC_SERIAL_CONSOLE_CONFIG_DEFAULT();
    result = ac_serial_console_start(&console, &ac, &console_config);
    if (result != IR_OK) {
        ESP_LOGE(
            TAG,
            "Serial console failed: %s",
            ir_result_string(result));
        (void)ac_controller_stop(&ac);
    }
}
