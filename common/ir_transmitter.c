#include "ir_transmitter.h"

#include <stdlib.h>
#include <string.h>

#if defined(ESP_PLATFORM)
#include "esp_err.h"
#include "esp_idf_version.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "driver/gpio.h"
#if ESP_IDF_VERSION_MAJOR >= 5
#include "driver/rmt_tx.h"
#else
#include "driver/rmt.h"
#endif
#endif

#define IR_MIN_CARRIER_HZ 30000u
#define IR_MAX_CARRIER_HZ 60000u
#define IR_RMT_MAX_DURATION_US 32767u

void ir_state_header_init(ir_state_header_t *header,
                          const ir_encoder_t *encoder,
                          size_t state_size) {
    if (!header || !encoder) return;
    header->magic = IR_STATE_MAGIC;
    header->abi_version = IR_STATE_ABI_VERSION;
    header->protocol = encoder->protocol;
    header->state_size = state_size;
    header->encoder = encoder;
}

void ir_waveform_init(ir_waveform_t *waveform,
                      uint32_t *durations_us,
                      size_t capacity) {
    if (!waveform) return;
    memset(waveform, 0, sizeof(*waveform));
    waveform->durations_us = durations_us;
    waveform->capacity = capacity;
    waveform->magic = IR_WAVEFORM_MAGIC;
}

void ir_waveform_invalidate(ir_waveform_t *waveform) {
    if (!waveform) return;
    waveform->count = 0;
    waveform->carrier_hz = 0;
    waveform->duty_percent = 0;
    waveform->protocol = IR_PROTOCOL_NONE;
    waveform->valid = false;
}

ir_result_t ir_waveform_push(ir_waveform_t *waveform, uint32_t duration_us) {
    if (!waveform || waveform->magic != IR_WAVEFORM_MAGIC ||
        !waveform->durations_us || duration_us == 0) {
        return IR_ERROR_ARGUMENT;
    }
    if (waveform->count >= waveform->capacity) return IR_ERROR_CAPACITY;
    waveform->durations_us[waveform->count++] = duration_us;
    return IR_OK;
}

ir_result_t ir_encode_checked(const void *state,
                              size_t supplied_state_size,
                              ir_waveform_t *output) {
    const ir_state_header_t *header;
    const ir_encoder_t *encoder;
    ir_result_t result;
    if (!output || output->magic != IR_WAVEFORM_MAGIC ||
        !output->durations_us || !state) {
        return IR_ERROR_ARGUMENT;
    }
    ir_waveform_invalidate(output);
    header = (const ir_state_header_t *)state;
    if (header->magic != IR_STATE_MAGIC || !header->encoder)
        return IR_ERROR_UNINITIALIZED_STATE;
    if (header->abi_version != IR_STATE_ABI_VERSION)
        return IR_ERROR_ABI_MISMATCH;
    encoder = header->encoder;
    if (encoder->abi_version != IR_STATE_ABI_VERSION ||
        encoder->protocol == IR_PROTOCOL_NONE ||
        header->protocol != encoder->protocol ||
        header->state_size != encoder->state_size ||
        supplied_state_size != encoder->state_size) {
        return IR_ERROR_PROTOCOL_MISMATCH;
    }
    if (!encoder->encode || output->capacity < encoder->maximum_durations)
        return IR_ERROR_CAPACITY;
    result = encoder->encode(state, output);
    if (result != IR_OK) {
        ir_waveform_invalidate(output);
        return result;
    }
    if (output->count == 0 || output->count > output->capacity ||
        output->count > IR_MAX_TRANSMIT_DURATIONS ||
        output->carrier_hz < IR_MIN_CARRIER_HZ ||
        output->carrier_hz > IR_MAX_CARRIER_HZ ||
        output->duty_percent == 0 || output->duty_percent >= 100) {
        ir_waveform_invalidate(output);
        return IR_ERROR_INVALID_WAVEFORM;
    }
    for (size_t i = 0; i < output->count; ++i) {
        if (output->durations_us[i] == 0 ||
            output->durations_us[i] > IR_MAX_SINGLE_DURATION_US) {
            ir_waveform_invalidate(output);
            return IR_ERROR_INVALID_WAVEFORM;
        }
    }
    output->protocol = header->protocol;
    output->valid = true;
    return IR_OK;
}

#if defined(ESP_PLATFORM)
static size_t rmt_half_count(const ir_waveform_t *waveform) {
    size_t halves = 1; /* final low level */
    for (size_t i = 0; i < waveform->count; ++i)
        halves += 1u + (waveform->durations_us[i] - 1u) /
                       IR_RMT_MAX_DURATION_US;
    return halves;
}

typedef struct { uint16_t duration; uint8_t level; } ir_half_t;

static ir_result_t expand_halves(const ir_waveform_t *waveform,
                                 ir_half_t *halves,
                                 size_t capacity,
                                 size_t *used) {
    size_t n = 0;
    for (size_t i = 0; i < waveform->count; ++i) {
        uint32_t remaining = waveform->durations_us[i];
        const uint8_t level = (uint8_t)((i & 1u) == 0u);
        if (remaining == 0) return IR_ERROR_INVALID_WAVEFORM;
        while (remaining) {
            uint32_t part = remaining > IR_RMT_MAX_DURATION_US
                          ? IR_RMT_MAX_DURATION_US : remaining;
            if (n >= capacity) return IR_ERROR_CAPACITY;
            halves[n].duration = (uint16_t)part;
            halves[n].level = level;
            ++n;
            remaining -= part;
        }
    }
    if (n >= capacity) return IR_ERROR_CAPACITY;
    halves[n].duration = 1;
    halves[n].level = 0;
    *used = n + 1;
    return IR_OK;
}
#endif

ir_result_t ir_tx_init(ir_tx_t *transmitter, int gpio, bool inverted) {
    if (!transmitter) return IR_ERROR_ARGUMENT;
    memset(transmitter, 0, sizeof(*transmitter));
#if !defined(ESP_PLATFORM)
    (void)gpio; (void)inverted;
    return IR_ERROR_UNSUPPORTED;
#else
    if (!GPIO_IS_VALID_OUTPUT_GPIO(gpio)) return IR_ERROR_GPIO;
    transmitter->magic = IR_TX_MAGIC;
    transmitter->gpio = gpio;
    transmitter->inverted = inverted;
    transmitter->legacy_channel = 0;
    transmitter->mutex_handle = xSemaphoreCreateMutex();
    if (!transmitter->mutex_handle) return IR_ERROR_NO_MEMORY;
#if ESP_IDF_VERSION_MAJOR >= 5
    rmt_channel_handle_t channel = NULL;
    rmt_encoder_handle_t encoder = NULL;
    rmt_tx_channel_config_t config = {
        .gpio_num = gpio,
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 1000000u,
        .mem_block_symbols = 64,
        .trans_queue_depth = 1,
        /* Polarity is represented by symbol levels and carrier polarity so
         * MARK/SPACE semantics remain explicit in both IDF driver versions. */
        .flags.invert_out = false,
        .flags.with_dma = false
    };
    if (rmt_new_tx_channel(&config, &channel) != ESP_OK) goto init_fail;
    rmt_copy_encoder_config_t copy_config;
    memset(&copy_config, 0, sizeof(copy_config));
    if (rmt_new_copy_encoder(&copy_config, &encoder) != ESP_OK) {
        rmt_del_channel(channel);
        goto init_fail;
    }
    if (rmt_enable(channel) != ESP_OK) {
        rmt_del_encoder(encoder);
        rmt_del_channel(channel);
        goto init_fail;
    }
    transmitter->channel_handle = channel;
    transmitter->encoder_handle = encoder;
#else
    const rmt_channel_t channel = RMT_CHANNEL_0;
    rmt_config_t config = RMT_DEFAULT_CONFIG_TX((gpio_num_t)gpio, channel);
    config.clk_div = 80; /* 1 MHz / one microsecond ticks. */
    config.tx_config.carrier_en = true;
    config.tx_config.carrier_level = RMT_CARRIER_LEVEL_HIGH;
    config.tx_config.idle_output_en = true;
    config.tx_config.idle_level = inverted ? RMT_IDLE_LEVEL_HIGH
                                           : RMT_IDLE_LEVEL_LOW;
    if (rmt_config(&config) != ESP_OK ||
        rmt_driver_install(channel, 0, 0) != ESP_OK) goto init_fail;
    transmitter->legacy_channel = (int)channel;
#endif
    transmitter->initialized = true;
    return IR_OK;
init_fail:
    vSemaphoreDelete((SemaphoreHandle_t)transmitter->mutex_handle);
    memset(transmitter, 0, sizeof(*transmitter));
    return IR_ERROR_HARDWARE;
#endif
}

ir_result_t ir_tx_send(ir_tx_t *transmitter,
                       const ir_waveform_t *waveform) {
#if !defined(ESP_PLATFORM)
    (void)transmitter; (void)waveform;
    return IR_ERROR_UNSUPPORTED;
#else
    ir_result_t result = IR_OK;
    ir_half_t *halves = NULL;
    size_t half_capacity, half_used = 0, symbol_count;
    if (!transmitter || transmitter->magic != IR_TX_MAGIC ||
        !transmitter->initialized) return IR_ERROR_UNINITIALIZED_TRANSMITTER;
    if (!waveform || waveform->magic != IR_WAVEFORM_MAGIC ||
        !waveform->valid || waveform->protocol == IR_PROTOCOL_NONE ||
        !waveform->durations_us || waveform->count == 0 ||
        waveform->count > waveform->capacity ||
        waveform->count > IR_MAX_TRANSMIT_DURATIONS ||
        waveform->carrier_hz < IR_MIN_CARRIER_HZ ||
        waveform->carrier_hz > IR_MAX_CARRIER_HZ ||
        waveform->duty_percent == 0 || waveform->duty_percent >= 100)
        return IR_ERROR_INVALID_WAVEFORM;
    for (size_t i = 0; i < waveform->count; ++i)
        if (waveform->durations_us[i] == 0 ||
            waveform->durations_us[i] > IR_MAX_SINGLE_DURATION_US)
            return IR_ERROR_INVALID_WAVEFORM;
    if (xSemaphoreTake((SemaphoreHandle_t)transmitter->mutex_handle,
                       portMAX_DELAY) != pdTRUE) return IR_ERROR_BUSY;
    transmitter->busy = true;
    half_capacity = rmt_half_count(waveform);
    halves = (ir_half_t *)calloc(half_capacity, sizeof(*halves));
    if (!halves) { result = IR_ERROR_NO_MEMORY; goto send_done; }
    result = expand_halves(waveform, halves, half_capacity, &half_used);
    if (result != IR_OK) goto send_done;
    symbol_count = (half_used + 1u) / 2u;
#if ESP_IDF_VERSION_MAJOR >= 5
    rmt_symbol_word_t *symbols =
        (rmt_symbol_word_t *)calloc(symbol_count, sizeof(*symbols));
    if (!symbols) { result = IR_ERROR_NO_MEMORY; goto send_done; }
    for (size_t i = 0; i < symbol_count; ++i) {
        const size_t a = i * 2u;
        const size_t b = a + 1u < half_used ? a + 1u : half_used - 1u;
        symbols[i].duration0 = halves[a].duration;
        symbols[i].level0 = transmitter->inverted ? !halves[a].level : halves[a].level;
        symbols[i].duration1 = halves[b].duration;
        symbols[i].level1 = transmitter->inverted ? !halves[b].level : halves[b].level;
    }
    rmt_carrier_config_t carrier = {
        .frequency_hz = waveform->carrier_hz,
        .duty_cycle = (float)waveform->duty_percent / 100.0f,
        .flags.polarity_active_low = transmitter->inverted,
        .flags.always_on = false
    };
    rmt_transmit_config_t tx_config = {
        .loop_count = 0,
        .flags.eot_level = transmitter->inverted
    };
    if (rmt_apply_carrier((rmt_channel_handle_t)transmitter->channel_handle,
                          &carrier) != ESP_OK ||
        rmt_transmit((rmt_channel_handle_t)transmitter->channel_handle,
                     (rmt_encoder_handle_t)transmitter->encoder_handle,
                     symbols, symbol_count * sizeof(*symbols),
                     &tx_config) != ESP_OK ||
        rmt_tx_wait_all_done((rmt_channel_handle_t)transmitter->channel_handle,
                             -1) != ESP_OK) result = IR_ERROR_HARDWARE;
    free(symbols);
#else
    rmt_item32_t *items =
        (rmt_item32_t *)calloc(symbol_count, sizeof(*items));
    if (!items) { result = IR_ERROR_NO_MEMORY; goto send_done; }
    for (size_t i = 0; i < symbol_count; ++i) {
        const size_t a = i * 2u;
        const size_t b = a + 1u < half_used ? a + 1u : half_used - 1u;
        items[i].duration0 = halves[a].duration;
        items[i].level0 = transmitter->inverted ? !halves[a].level : halves[a].level;
        items[i].duration1 = halves[b].duration;
        items[i].level1 = transmitter->inverted ? !halves[b].level : halves[b].level;
    }
    const rmt_channel_t channel = (rmt_channel_t)transmitter->legacy_channel;
    if (rmt_set_tx_carrier(channel, true, waveform->carrier_hz,
                           waveform->duty_percent,
                           transmitter->inverted ? RMT_CARRIER_LEVEL_LOW
                                                 : RMT_CARRIER_LEVEL_HIGH) != ESP_OK ||
        rmt_write_items(channel, items, symbol_count, true) != ESP_OK)
        result = IR_ERROR_HARDWARE;
    free(items);
#endif
send_done:
    free(halves);
    transmitter->busy = false;
    xSemaphoreGive((SemaphoreHandle_t)transmitter->mutex_handle);
    return result;
#endif
}

ir_result_t ir_tx_deinit(ir_tx_t *transmitter) {
    if (!transmitter) return IR_ERROR_ARGUMENT;
#if !defined(ESP_PLATFORM)
    memset(transmitter, 0, sizeof(*transmitter));
    return IR_ERROR_UNSUPPORTED;
#else
    if (transmitter->magic != IR_TX_MAGIC || !transmitter->initialized)
        return IR_ERROR_UNINITIALIZED_TRANSMITTER;
    if (transmitter->busy) return IR_ERROR_BUSY;
#if ESP_IDF_VERSION_MAJOR >= 5
    rmt_disable((rmt_channel_handle_t)transmitter->channel_handle);
    rmt_del_encoder((rmt_encoder_handle_t)transmitter->encoder_handle);
    rmt_del_channel((rmt_channel_handle_t)transmitter->channel_handle);
#else
    rmt_driver_uninstall((rmt_channel_t)transmitter->legacy_channel);
#endif
    vSemaphoreDelete((SemaphoreHandle_t)transmitter->mutex_handle);
    memset(transmitter, 0, sizeof(*transmitter));
    return IR_OK;
#endif
}

bool ir_tx_busy(const ir_tx_t *transmitter) {
    return transmitter && transmitter->magic == IR_TX_MAGIC &&
           transmitter->initialized && transmitter->busy;
}

#if defined(ESP_PLATFORM)
static uint32_t crc32_bytes(const uint8_t *data, size_t length) {
    uint32_t crc = UINT32_C(0xFFFFFFFF);
    for (size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ (UINT32_C(0xEDB88320) &
                  (uint32_t)-(int32_t)(crc & 1u));
    }
    return ~crc;
}

static uint32_t storage_record_crc(uint8_t *record, size_t size) {
    ir_storage_header_t *header = (ir_storage_header_t *)record;
    const uint32_t saved = header->crc32;
    uint32_t crc;
    header->crc32 = 0;
    crc = crc32_bytes(record, size);
    header->crc32 = saved;
    return crc;
}
#endif

ir_result_t ir_storage_init(void) {
#if !defined(ESP_PLATFORM)
    return IR_ERROR_UNSUPPORTED;
#else
    const esp_err_t err = nvs_flash_init();
    return err == ESP_OK ? IR_OK : IR_ERROR_STORAGE;
#endif
}

ir_result_t ir_storage_save(ir_protocol_t protocol,
                            uint16_t schema_version,
                            const void *payload,
                            size_t payload_size) {
#if !defined(ESP_PLATFORM)
    (void)protocol; (void)schema_version; (void)payload; (void)payload_size;
    return IR_ERROR_UNSUPPORTED;
#else
    nvs_handle_t handle;
    uint8_t *record;
    size_t record_size;
    uint32_t sequence = 1;
    esp_err_t err;
    if (protocol == IR_PROTOCOL_NONE || schema_version == 0 || !payload ||
        payload_size == 0 || payload_size > IR_STORAGE_MAX_PAYLOAD)
        return IR_ERROR_ARGUMENT;
    if (nvs_open(IR_STORAGE_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK)
        return IR_ERROR_STORAGE;
    size_t old_size = 0;
    if (nvs_get_blob(handle, IR_STORAGE_KEY, NULL, &old_size) == ESP_OK &&
        old_size >= sizeof(ir_storage_header_t)) {
        ir_storage_header_t old_header;
        size_t header_size = sizeof(old_header);
        /* A full blob read is required by NVS; use a temporary if it is sane. */
        if (old_size <= sizeof(ir_storage_header_t) + IR_STORAGE_MAX_PAYLOAD) {
            uint8_t *old = (uint8_t *)malloc(old_size);
            if (old && nvs_get_blob(handle, IR_STORAGE_KEY, old, &old_size) == ESP_OK) {
                memcpy(&old_header, old, header_size);
                if (old_header.magic == IR_STORAGE_MAGIC)
                    sequence = old_header.sequence + 1u;
            }
            free(old);
        }
    }
    record_size = sizeof(ir_storage_header_t) + payload_size;
    record = (uint8_t *)calloc(1, record_size);
    if (!record) { nvs_close(handle); return IR_ERROR_NO_MEMORY; }
    ir_storage_header_t *header = (ir_storage_header_t *)record;
    header->magic = IR_STORAGE_MAGIC;
    header->schema_version = schema_version;
    header->protocol = (uint16_t)protocol;
    header->payload_size = (uint32_t)payload_size;
    header->sequence = sequence;
    memcpy(record + sizeof(*header), payload, payload_size);
    header->crc32 = storage_record_crc(record, record_size);
    err = nvs_set_blob(handle, IR_STORAGE_KEY, record, record_size);
    if (err == ESP_OK) err = nvs_commit(handle);
    free(record);
    nvs_close(handle);
    return err == ESP_OK ? IR_OK : IR_ERROR_STORAGE;
#endif
}

ir_result_t ir_storage_load(ir_protocol_t expected_protocol,
                            uint16_t expected_schema_version,
                            void *payload,
                            size_t payload_size) {
#if !defined(ESP_PLATFORM)
    (void)expected_protocol; (void)expected_schema_version;
    (void)payload; (void)payload_size;
    return IR_ERROR_UNSUPPORTED;
#else
    nvs_handle_t handle;
    uint8_t *record;
    size_t record_size = 0;
    esp_err_t err;
    ir_result_t result = IR_OK;
    if (expected_protocol == IR_PROTOCOL_NONE || expected_schema_version == 0 ||
        !payload || payload_size == 0 || payload_size > IR_STORAGE_MAX_PAYLOAD)
        return IR_ERROR_ARGUMENT;
    err = nvs_open(IR_STORAGE_NAMESPACE, NVS_READONLY, &handle);
    if (err == ESP_ERR_NVS_NOT_FOUND) return IR_ERROR_STORAGE_NOT_FOUND;
    if (err != ESP_OK) return IR_ERROR_STORAGE;
    err = nvs_get_blob(handle, IR_STORAGE_KEY, NULL, &record_size);
    if (err == ESP_ERR_NVS_NOT_FOUND) { nvs_close(handle); return IR_ERROR_STORAGE_NOT_FOUND; }
    if (err != ESP_OK || record_size < sizeof(ir_storage_header_t) ||
        record_size > sizeof(ir_storage_header_t) + IR_STORAGE_MAX_PAYLOAD) {
        nvs_close(handle); return IR_ERROR_STORAGE_SIZE;
    }
    record = (uint8_t *)malloc(record_size);
    if (!record) { nvs_close(handle); return IR_ERROR_NO_MEMORY; }
    err = nvs_get_blob(handle, IR_STORAGE_KEY, record, &record_size);
    nvs_close(handle);
    if (err != ESP_OK) { free(record); return IR_ERROR_STORAGE; }
    const ir_storage_header_t *header = (const ir_storage_header_t *)record;
    if (header->magic != IR_STORAGE_MAGIC) result = IR_ERROR_STORAGE_CRC;
    else if (header->protocol != (uint16_t)expected_protocol)
        result = IR_ERROR_PROTOCOL_MISMATCH;
    else if (header->schema_version != expected_schema_version)
        result = IR_ERROR_STORAGE_VERSION;
    else if (header->payload_size != payload_size ||
             record_size != sizeof(*header) + payload_size)
        result = IR_ERROR_STORAGE_SIZE;
    else if (storage_record_crc(record, record_size) != header->crc32)
        result = IR_ERROR_STORAGE_CRC;
    else memcpy(payload, record + sizeof(*header), payload_size);
    free(record);
    return result;
#endif
}

ir_result_t ir_storage_erase(void) {
#if !defined(ESP_PLATFORM)
    return IR_ERROR_UNSUPPORTED;
#else
    nvs_handle_t handle;
    esp_err_t err = nvs_open(IR_STORAGE_NAMESPACE, NVS_READWRITE, &handle);
    if (err == ESP_ERR_NVS_NOT_FOUND) return IR_OK;
    if (err != ESP_OK) return IR_ERROR_STORAGE;
    err = nvs_erase_key(handle, IR_STORAGE_KEY);
    if (err == ESP_ERR_NVS_NOT_FOUND) err = ESP_OK;
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
    return err == ESP_OK ? IR_OK : IR_ERROR_STORAGE;
#endif
}

const char *ir_result_string(ir_result_t result) {
    switch (result) {
        case IR_OK: return "ok";
        case IR_ERROR_ARGUMENT: return "invalid argument";
        case IR_ERROR_UNINITIALIZED_STATE: return "uninitialized state";
        case IR_ERROR_ABI_MISMATCH: return "state ABI mismatch";
        case IR_ERROR_PROTOCOL_MISMATCH: return "protocol mismatch";
        case IR_ERROR_INVALID_STATE: return "invalid protocol state";
        case IR_ERROR_CAPACITY: return "insufficient waveform capacity";
        case IR_ERROR_INVALID_WAVEFORM: return "invalid waveform";
        case IR_ERROR_UNINITIALIZED_TRANSMITTER: return "uninitialized transmitter";
        case IR_ERROR_BUSY: return "transmitter busy";
        case IR_ERROR_GPIO: return "invalid output GPIO";
        case IR_ERROR_NO_MEMORY: return "out of memory";
        case IR_ERROR_HARDWARE: return "hardware driver error";
        case IR_ERROR_UNSUPPORTED: return "unsupported platform";
        case IR_ERROR_STORAGE_NOT_FOUND: return "stored state not found";
        case IR_ERROR_STORAGE_VERSION: return "storage schema mismatch";
        case IR_ERROR_STORAGE_SIZE: return "storage size mismatch";
        case IR_ERROR_STORAGE_CRC: return "storage CRC mismatch";
        case IR_ERROR_STORAGE: return "NVS error";
        default: return "unknown error";
    }
}
