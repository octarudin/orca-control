#ifndef AC_SERIAL_CONSOLE_H
#define AC_SERIAL_CONSOLE_H

#include <stdbool.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "ac_controller.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AC_SERIAL_COMMAND_CAPACITY 64u

typedef struct {
    int uart_port;
    int baud_rate;
    int tx_pin;
    int rx_pin;
    uint32_t task_stack;
    unsigned task_priority;
} ac_serial_console_config_t;

#define AC_SERIAL_CONSOLE_CONFIG_DEFAULT() \
    {                                      \
        .uart_port = 0,                    \
        .baud_rate = 115200,               \
        .tx_pin = -1,                      \
        .rx_pin = -1,                      \
        .task_stack = 4096,                \
        .task_priority = 5                 \
    }

typedef struct {
    ac_controller_t *controller;
    ac_serial_console_config_t config;
    TaskHandle_t task_handle;
    SemaphoreHandle_t stopped;
    volatile bool stop_requested;
    bool started;
} ac_serial_console_t;

ir_result_t ac_serial_console_start(
    ac_serial_console_t *console,
    ac_controller_t *controller,
    const ac_serial_console_config_t *config);
ir_result_t ac_serial_console_stop(ac_serial_console_t *console);

#ifdef __cplusplus
}
#endif

#endif
