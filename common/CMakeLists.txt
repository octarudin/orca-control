idf_component_register(
    SRCS
        "ir_transmitter.c"
        "ac_controller.c"
        "ac_serial_console.c"
    INCLUDE_DIRS "."
    REQUIRES driver esp_driver_uart nvs_flash)
