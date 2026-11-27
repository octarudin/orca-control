#include "ac_serial_console.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "driver/uart.h"
#include "esp_err.h"
#include "esp_idf_version.h"

static void console_write(ac_serial_console_t *console, const char *text)
{
    if (!console || !text) return;
    (void)uart_write_bytes(
        (uart_port_t)console->config.uart_port,
        text,
        strlen(text));
}

static void console_printf(
    ac_serial_console_t *console,
    const char *format,
    ...)
{
    char buffer[256];
    va_list arguments;
    va_start(arguments, format);
    const int length = vsnprintf(buffer, sizeof(buffer), format, arguments);
    va_end(arguments);
    if (length <= 0) return;
    buffer[sizeof(buffer) - 1u] = '\0';
    console_write(console, buffer);
}

static const char *mode_name(ac_mode_t mode)
{
    switch (mode) {
        case AC_MODE_AUTO: return "AUTO";
        case AC_MODE_COOL: return "COOL";
        case AC_MODE_DRY: return "DRY";
        case AC_MODE_FAN: return "FAN";
        case AC_MODE_HEAT: return "HEAT";
        default: return "UNKNOWN";
    }
}

static void console_print_status(ac_serial_console_t *console)
{
    ac_controller_t *controller = console->controller;
    ac_status_t status;
    if (ac_controller_get_status(controller, &status) != IR_OK) {
        console_write(console, "Status unavailable\n");
        return;
    }

    console_printf(console, "Protocol=%s Power=",
                   controller->config.profile->name);
    if (status.power_known)
        console_write(console, status.power ? "ON" : "OFF");
    else
        console_write(console, "UNKNOWN(toggle protocol)");

    console_printf(console, " Mode=%s Temp=", mode_name(status.mode));
    if (status.temperature_c == 0u)
        console_write(console, "N/A");
    else
        console_printf(console, "%uC", (unsigned)status.temperature_c);

    console_printf(console, " Fan=%s",
                   status.fan_level == 0u ? "AUTO" : "LEVEL");
    if (status.fan_level != 0u)
        console_printf(console, "-%u", (unsigned)status.fan_level);

    const ac_protocol_profile_t *profile = controller->config.profile;
    if (profile->set_swing) {
        if (status.swing == AC_SWING_AUTO)
            console_write(console, " Swing=AUTO");
        else if (status.swing == AC_SWING_STEP)
            console_write(console, " Swing=STEP");
        else if (status.swing == AC_SWING_TOGGLE)
            console_write(console, " Swing=TOGGLE");
        else
            console_printf(console, " Swing=%u", (unsigned)status.swing);
    }
    if (profile->set_powerful)
        console_printf(console, " Powerful=%s",
                       status.powerful ? "ON" : "OFF");
    if (profile->set_quiet)
        console_printf(console, " Quiet=%s", status.quiet ? "ON" : "OFF");
    if (profile->set_sleep)
        console_printf(console, " Sleep=%s", status.sleep ? "ON" : "OFF");
    console_write(console, "\n");
}

static void console_print_help(ac_serial_console_t *console)
{
    const ac_protocol_profile_t *profile =
        console->controller->config.profile;
    console_printf(console, "Commands for %s:\n", profile->name);
    console_write(console, "SEND, STATUS, HELP\n");
    if (profile->set_power) console_write(console, "ON, OFF\n");
    if (profile->set_power_toggle) console_write(console, "POWERTOGGLE\n");
    if (profile->set_temperature) console_write(console, "TEMP <celsius>\n");
    if (profile->set_mode)
        console_printf(console, "%s\n", profile->mode_commands
                           ? profile->mode_commands
                           : "AUTO, COOL, DRY, FANMODE, HEAT");
    if (profile->set_fan)
        console_printf(console, "%s\n", profile->fan_commands
                           ? profile->fan_commands
                           : "FAN 1..5, FANAUTO");
    if (profile->set_swing)
        console_printf(console, "%s\n", profile->swing_commands
                           ? profile->swing_commands
                           : "SWINGOFF, SWINGAUTO, SWING 1..5, SWING");
    if (profile->set_powerful)
        console_write(console, "POWERFULON, POWERFULOFF\n");
    if (profile->set_quiet) console_write(console, "QUIETON, QUIETOFF\n");
    if (profile->set_sleep) console_write(console, "SLEEPON, SLEEPOFF\n");
}

static void normalize_command(char *command)
{
    char *start = command;
    while (isspace((unsigned char)*start)) ++start;
    if (start != command) memmove(command, start, strlen(start) + 1u);

    size_t length = strlen(command);
    while (length > 0u && isspace((unsigned char)command[length - 1u]))
        command[--length] = '\0';
    for (size_t i = 0; i < length; ++i)
        command[i] = (char)toupper((unsigned char)command[i]);
}

static bool parse_number(
    const char *command,
    const char *prefix,
    long minimum,
    long maximum,
    long *value)
{
    const size_t prefix_length = strlen(prefix);
    if (strncmp(command, prefix, prefix_length) != 0) return false;

    const char *number = command + prefix_length;
    char *end = NULL;
    const long parsed = strtol(number, &end, 10);
    if (end == number || *end != '\0' ||
        parsed < minimum || parsed > maximum) return false;
    *value = parsed;
    return true;
}

static void report_change_result(
    ac_serial_console_t *console,
    ir_result_t result)
{
    ac_controller_t *controller = console->controller;
    if (result == IR_ERROR_UNSUPPORTED) {
        console_printf(console, "Command is not supported by %s\n",
                       controller->config.profile->name);
        return;
    }
    if (result != IR_OK) {
        console_printf(console, "Invalid state change: %s\n",
                       ir_result_string(result));
        return;
    }

    result = ac_controller_send(controller);
    if (result != IR_OK) {
        console_printf(console, "IR failed: %s\n", ir_result_string(result));
        return;
    }

    console_printf(console, "Sent %s: %u timings at %lu Hz\n",
                   controller->config.profile->name,
                   (unsigned)controller->waveform.count,
                   (unsigned long)controller->waveform.carrier_hz);
    console_print_status(console);
}

static void handle_command(ac_serial_console_t *console, char *command)
{
    ac_controller_t *controller = console->controller;
    normalize_command(command);
    if (command[0] == '\0') return;

    if (strcmp(command, "STATUS") == 0) {
        console_print_status(console);
        return;
    }
    if (strcmp(command, "HELP") == 0) {
        console_print_help(console);
        return;
    }
    if (strcmp(command, "SEND") == 0) {
        report_change_result(console, IR_OK);
        return;
    }

    ir_result_t result = IR_ERROR_ARGUMENT;
    long value = 0;
    if (strcmp(command, "ON") == 0)
        result = ac_controller_set_power(controller, true);
    else if (strcmp(command, "OFF") == 0)
        result = ac_controller_set_power(controller, false);
    else if (strcmp(command, "POWERTOGGLE") == 0)
        result = ac_controller_toggle_power(controller);
    else if (strcmp(command, "AUTO") == 0)
        result = ac_controller_set_mode(controller, AC_MODE_AUTO);
    else if (strcmp(command, "COOL") == 0)
        result = ac_controller_set_mode(controller, AC_MODE_COOL);
    else if (strcmp(command, "DRY") == 0)
        result = ac_controller_set_mode(controller, AC_MODE_DRY);
    else if (strcmp(command, "FANMODE") == 0)
        result = ac_controller_set_mode(controller, AC_MODE_FAN);
    else if (strcmp(command, "HEAT") == 0)
        result = ac_controller_set_mode(controller, AC_MODE_HEAT);
    else if (strcmp(command, "FANAUTO") == 0)
        result = ac_controller_set_fan(controller, 0u);
    else if (parse_number(command, "FAN ", 1, 5, &value))
        result = ac_controller_set_fan(controller, (uint8_t)value);
    else if (parse_number(command, "TEMP ", 0, 50, &value))
        result = ac_controller_set_temperature(controller, (uint8_t)value);
    else if (strcmp(command, "SWINGOFF") == 0)
        result = ac_controller_set_swing(controller, AC_SWING_OFF);
    else if (strcmp(command, "SWINGAUTO") == 0)
        result = ac_controller_set_swing(controller, AC_SWING_AUTO);
    else if (strcmp(command, "SWING") == 0)
        result = ac_controller_set_swing(controller, AC_SWING_TOGGLE);
    else if (strcmp(command, "SET") == 0)
        result = ac_controller_set_swing(controller, AC_SWING_STEP);
    else if (parse_number(command, "SWING ", 1, 5, &value))
        result = ac_controller_set_swing(controller, (uint8_t)value);
    else if (strcmp(command, "POWERFULON") == 0)
        result = ac_controller_set_powerful(controller, true);
    else if (strcmp(command, "POWERFULOFF") == 0)
        result = ac_controller_set_powerful(controller, false);
    else if (strcmp(command, "QUIETON") == 0)
        result = ac_controller_set_quiet(controller, true);
    else if (strcmp(command, "QUIETOFF") == 0)
        result = ac_controller_set_quiet(controller, false);
    else if (strcmp(command, "SLEEPON") == 0)
        result = ac_controller_set_sleep(controller, true);
    else if (strcmp(command, "SLEEPOFF") == 0)
        result = ac_controller_set_sleep(controller, false);
    else {
        console_write(console, "Unknown or invalid command\n");
        console_print_help(console);
        return;
    }
    report_change_result(console, result);
}

static esp_err_t serial_init(const ac_serial_console_config_t *config)
{
    const uart_port_t port = (uart_port_t)config->uart_port;
    const uart_config_t uart_config = {
        .baud_rate = config->baud_rate,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
#if ESP_IDF_VERSION_MAJOR >= 5
        .source_clk = UART_SCLK_DEFAULT,
#else
        .source_clk = UART_SCLK_APB,
#endif
    };

    esp_err_t result = uart_param_config(port, &uart_config);
    if (result != ESP_OK) return result;
    result = uart_set_pin(port, config->tx_pin, config->rx_pin,
                          UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (result != ESP_OK) return result;
    if (!uart_is_driver_installed(port))
        result = uart_driver_install(port, 256, 0, 0, NULL, 0);
    return result;
}

static void serial_task(void *argument)
{
    ac_serial_console_t *console = (ac_serial_console_t *)argument;
    char command[AC_SERIAL_COMMAND_CAPACITY];
    size_t length = 0u;
    bool overflow = false;

    while (!console->stop_requested) {
        uint8_t byte = 0u;
        const int received = uart_read_bytes(
            (uart_port_t)console->config.uart_port,
            &byte, 1, pdMS_TO_TICKS(100));
        if (console->stop_requested) break;
        if (received <= 0) continue;

        if (byte == '\r' || byte == '\n') {
            if (overflow) {
                console_printf(console,
                               "Command too long (maximum %u characters)\n",
                               (unsigned)(sizeof(command) - 1u));
            } else if (length > 0u) {
                command[length] = '\0';
                handle_command(console, command);
            }
            length = 0u;
            overflow = false;
        } else if (byte == '\b' || byte == 0x7Fu) {
            if (!overflow && length > 0u) --length;
        } else if (isprint((unsigned char)byte)) {
            if (length < sizeof(command) - 1u)
                command[length++] = (char)byte;
            else
                overflow = true;
        }
    }

    console->task_handle = NULL;
    console->started = false;
    xSemaphoreGive(console->stopped);
    vTaskDelete(NULL);
}

ir_result_t ac_serial_console_start(
    ac_serial_console_t *console,
    ac_controller_t *controller,
    const ac_serial_console_config_t *config)
{
    ac_status_t status;
    if (!console || !controller || !config || config->uart_port < 0 ||
        config->uart_port >= UART_NUM_MAX || config->baud_rate <= 0 ||
        config->task_stack == 0u ||
        ac_controller_get_status(controller, &status) != IR_OK)
        return IR_ERROR_ARGUMENT;

    memset(console, 0, sizeof(*console));
    console->controller = controller;
    console->config = *config;
    console->stopped = xSemaphoreCreateBinary();
    if (!console->stopped) return IR_ERROR_NO_MEMORY;

    if (serial_init(config) != ESP_OK) {
        vSemaphoreDelete(console->stopped);
        console->stopped = NULL;
        return IR_ERROR_HARDWARE;
    }

    console->started = true;
    const BaseType_t task_result = xTaskCreate(
        serial_task, "ac_serial", config->task_stack, console,
        (UBaseType_t)config->task_priority, &console->task_handle);
    if (task_result != pdPASS) {
        console->started = false;
        vSemaphoreDelete(console->stopped);
        console->stopped = NULL;
        return IR_ERROR_NO_MEMORY;
    }

    console_printf(console, "%s ready: %u timings at %lu Hz\n",
                   controller->config.profile->name,
                   (unsigned)controller->waveform.count,
                   (unsigned long)controller->waveform.carrier_hz);
    console_write(console, "No IR sent during boot.\n");
    console_print_help(console);
    console_print_status(console);
    return IR_OK;
}

ir_result_t ac_serial_console_stop(ac_serial_console_t *console)
{
    if (!console || !console->started || !console->task_handle ||
        !console->stopped) return IR_ERROR_UNINITIALIZED_STATE;

    console->stop_requested = true;
    if (xSemaphoreTake(console->stopped, portMAX_DELAY) != pdTRUE)
        return IR_ERROR_HARDWARE;

    vSemaphoreDelete(console->stopped);
    console->stopped = NULL;
    console->controller = NULL;
    return IR_OK;
}
