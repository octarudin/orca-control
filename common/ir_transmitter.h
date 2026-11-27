#ifndef ESP32_IR_TRANSMITTER_H
#define ESP32_IR_TRANSMITTER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define IR_STATE_MAGIC UINT32_C(0x49525354)
#define IR_STATE_ABI_VERSION 1u
#define IR_WAVEFORM_MAGIC UINT32_C(0x49525746)
#define IR_TX_MAGIC UINT32_C(0x49525458)
#define IR_STORAGE_MAGIC UINT32_C(0x49525356)
#define IR_STORAGE_NAMESPACE "ac_ir"
#define IR_STORAGE_KEY "state"
#define IR_STORAGE_MAX_PAYLOAD 256u
#define IR_MAX_TRANSMIT_DURATIONS 4096u
#define IR_MAX_SINGLE_DURATION_US 1000000u

typedef enum {
    IR_PROTOCOL_NONE = 0,
    IR_PROTOCOL_DAIKIN64 = 1,
    IR_PROTOCOL_DAIKIN152 = 2,
    IR_PROTOCOL_PANASONIC_AC32 = 3,
    IR_PROTOCOL_PANASONIC_AC216 = 4,
    IR_PROTOCOL_SHARP_RG10B = 5,
    IR_PROTOCOL_GENERAL_ARJE6 = 6
} ir_protocol_t;

typedef enum {
    IR_OK = 0,
    IR_ERROR_ARGUMENT = -1,
    IR_ERROR_UNINITIALIZED_STATE = -2,
    IR_ERROR_ABI_MISMATCH = -3,
    IR_ERROR_PROTOCOL_MISMATCH = -4,
    IR_ERROR_INVALID_STATE = -5,
    IR_ERROR_CAPACITY = -6,
    IR_ERROR_INVALID_WAVEFORM = -7,
    IR_ERROR_UNINITIALIZED_TRANSMITTER = -8,
    IR_ERROR_BUSY = -9,
    IR_ERROR_GPIO = -10,
    IR_ERROR_NO_MEMORY = -11,
    IR_ERROR_HARDWARE = -12,
    IR_ERROR_UNSUPPORTED = -13,
    IR_ERROR_STORAGE_NOT_FOUND = -14,
    IR_ERROR_STORAGE_VERSION = -15,
    IR_ERROR_STORAGE_SIZE = -16,
    IR_ERROR_STORAGE_CRC = -17,
    IR_ERROR_STORAGE = -18
} ir_result_t;

struct ir_encoder;

typedef struct {
    uint32_t magic;
    uint16_t abi_version;
    uint16_t protocol;
    size_t state_size;
    const struct ir_encoder *encoder;
} ir_state_header_t;

typedef struct {
    uint32_t *durations_us;
    size_t capacity;
    size_t count;
    uint32_t carrier_hz;
    uint8_t duty_percent;
    uint16_t protocol;
    uint32_t magic;
    bool valid;
} ir_waveform_t;

typedef ir_result_t (*ir_encode_callback_t)(const void *state,
                                             ir_waveform_t *output);

typedef struct ir_encoder {
    const char *name;
    uint16_t protocol;
    uint16_t abi_version;
    size_t state_size;
    size_t maximum_durations;
    ir_encode_callback_t encode;
} ir_encoder_t;

/* Hardware handles are intentionally opaque so this header is usable from
 * both Arduino and ESP-IDF applications without including driver headers. */
typedef struct {
    uint32_t magic;
    int gpio;
    bool initialized;
    bool inverted;
    bool busy;
    void *channel_handle;
    void *encoder_handle;
    void *mutex_handle;
    int legacy_channel;
} ir_tx_t;

typedef struct {
    uint32_t magic;
    uint16_t schema_version;
    uint16_t protocol;
    uint32_t payload_size;
    uint32_t sequence;
    uint32_t crc32;
} ir_storage_header_t;

void ir_state_header_init(ir_state_header_t *header,
                          const ir_encoder_t *encoder,
                          size_t state_size);

void ir_waveform_init(ir_waveform_t *waveform,
                      uint32_t *durations_us,
                      size_t capacity);
void ir_waveform_invalidate(ir_waveform_t *waveform);
ir_result_t ir_waveform_push(ir_waveform_t *waveform, uint32_t duration_us);

ir_result_t ir_encode_checked(const void *state,
                              size_t supplied_state_size,
                              ir_waveform_t *output);

/* Captures sizeof(*state) so a wrong object size is rejected at runtime. */
#define ir_encode(state, output) \
    ir_encode_checked((state), sizeof(*(state)), (output))

ir_result_t ir_tx_init(ir_tx_t *transmitter, int gpio, bool inverted);
ir_result_t ir_tx_send(ir_tx_t *transmitter,
                       const ir_waveform_t *waveform);
ir_result_t ir_tx_deinit(ir_tx_t *transmitter);
bool ir_tx_busy(const ir_tx_t *transmitter);

/* Exactly one logical record: namespace "ac_ir", key "state". A save
 * replaces the active protocol record. Runtime state structs and pointers
 * must never be passed as payload; store a small protocol-specific DTO. */
ir_result_t ir_storage_init(void);
ir_result_t ir_storage_save(ir_protocol_t protocol,
                            uint16_t schema_version,
                            const void *payload,
                            size_t payload_size);
ir_result_t ir_storage_load(ir_protocol_t expected_protocol,
                            uint16_t expected_schema_version,
                            void *payload,
                            size_t payload_size);
ir_result_t ir_storage_erase(void);

const char *ir_result_string(ir_result_t result);

#ifdef __cplusplus
}
#endif
#endif
