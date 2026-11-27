#include "sharp_rg10b.h"
#include <string.h>

#define SHARP_CARRIER_HZ 38000u
#define SHARP_HEADER_MARK 4400u
#define SHARP_HEADER_SPACE 4400u
#define SHARP_BIT_MARK 560u
#define SHARP_ZERO_SPACE 520u
#define SHARP_ONE_SPACE 1600u
#define SHARP_STOP_MARK 560u
#define SHARP_FRAME_GAP 5200u

typedef struct { uint8_t bytes[6]; } packet_t;

static ir_result_t sharp_encode_internal(const void *input, ir_waveform_t *out);
const ir_encoder_t IR_ENCODER_SHARP_RG10B = {
    "Sharp RG10B", IR_PROTOCOL_SHARP_RG10B,
    IR_STATE_ABI_VERSION, sizeof(sharp_rg10b_state_t),
    SHARP_RG10B_MAX_DURATIONS, sharp_encode_internal
};

static const uint8_t temperature_lut[14] = {
    0x0,0x8,0xC,0x4,0x6,0xE,0xA,0x2,0x3,0xB,0x9,0x1,0x5,0xD
};
static void make_packet(uint8_t b0, uint8_t b2, uint8_t b4, packet_t *p) {
    p->bytes[0]=b0; p->bytes[1]=(uint8_t)~b0;
    p->bytes[2]=b2; p->bytes[3]=(uint8_t)~b2;
    p->bytes[4]=b4; p->bytes[5]=(uint8_t)~b4;
}
void sharp_rg10b_init(sharp_rg10b_state_t *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    ir_state_header_init(&s->ir, &IR_ENCODER_SHARP_RG10B, sizeof(*s));
    s->temperature_c=24; s->mode=SHARP_RG10B_COOL;
    s->fan=SHARP_RG10B_FAN_AUTO; s->command=SHARP_RG10B_COMMAND_STATE;
}
bool sharp_rg10b_set_temperature(sharp_rg10b_state_t *s, uint8_t t) {
    if (!s || t < SHARP_RG10B_MIN_TEMP_C || t > SHARP_RG10B_MAX_TEMP_C) return false;
    s->temperature_c=t; return true;
}
bool sharp_rg10b_set_mode(sharp_rg10b_state_t *s, sharp_rg10b_mode_t mode) {
    if (!s || mode > SHARP_RG10B_FAN_ONLY) return false;
    s->mode=mode;
    return true;
}
bool sharp_rg10b_set_fan(sharp_rg10b_state_t *s, sharp_rg10b_fan_t fan) {
    if (!s || fan > SHARP_RG10B_FAN_HIGH) return false;
    s->fan=fan;
    return true;
}
void sharp_rg10b_set_power(sharp_rg10b_state_t *s, bool on) { if (s) s->power=on; }
bool sharp_rg10b_set_command(sharp_rg10b_state_t *s, sharp_rg10b_command_t command) {
    if (!s || command > SHARP_RG10B_COMMAND_SLEEP_OFF) return false;
    if (command == SHARP_RG10B_COMMAND_SLEEP_ON && !s->power) return false;
    s->command=command; return true;
}
static bool state_packet(const sharp_rg10b_state_t *s, packet_t *p) {
    static const uint8_t fan_codes[] = {0xFD,0xF9,0xFA,0xFC};
    if (!s || s->temperature_c < 17 || s->temperature_c > 30 ||
        s->mode > SHARP_RG10B_FAN_ONLY || s->fan > SHARP_RG10B_FAN_HIGH) return false;
    if (!s->power) { make_packet(0x4D,0xDE,0x07,p); return true; }
    uint8_t b2=fan_codes[s->fan], b4=temperature_lut[s->temperature_c-17u];
    switch (s->mode) {
        case SHARP_RG10B_COOL: break;
        case SHARP_RG10B_HEAT: b4|=0x30u; break;
        case SHARP_RG10B_AUTO: b2=0xF8; b4=0x12; break;
        case SHARP_RG10B_DRY: b2=0xF8; b4=0x22; break;
        case SHARP_RG10B_FAN_ONLY: b4=0x27; break;
        default: return false;
    }
    make_packet(0x4D,b2,b4,p); return true;
}
static ir_result_t append_packet(ir_waveform_t *w, const packet_t *p,
                                 bool gap_after) {
    if (ir_waveform_push(w,SHARP_HEADER_MARK) ||
        ir_waveform_push(w,SHARP_HEADER_SPACE)) return IR_ERROR_CAPACITY;
    for (unsigned byte=0;byte<6;++byte)
        for (unsigned bit=0;bit<8;++bit)
            if (ir_waveform_push(w,SHARP_BIT_MARK) ||
                ir_waveform_push(w,(p->bytes[byte]&(1u<<bit))?
                                     SHARP_ONE_SPACE:SHARP_ZERO_SPACE))
                return IR_ERROR_CAPACITY;
    if (ir_waveform_push(w,SHARP_STOP_MARK)) return IR_ERROR_CAPACITY;
    return gap_after ? ir_waveform_push(w,SHARP_FRAME_GAP) : IR_OK;
}
static ir_result_t sharp_encode_internal(const void *input, ir_waveform_t *out) {
    const sharp_rg10b_state_t *s=(const sharp_rg10b_state_t *)input;
    packet_t frames[3]; unsigned count=2;
    if (s->command > SHARP_RG10B_COMMAND_SLEEP_OFF) return IR_ERROR_INVALID_STATE;
    switch (s->command) {
        case SHARP_RG10B_COMMAND_STATE:
        case SHARP_RG10B_COMMAND_SLEEP_OFF:
            if (!state_packet(s,&frames[0])) return IR_ERROR_INVALID_STATE;
            frames[1]=frames[0]; break;
        case SHARP_RG10B_COMMAND_SWING:
            make_packet(0x4D,0xD6,0x07,&frames[0]); frames[1]=frames[0]; break;
        case SHARP_RG10B_COMMAND_LED:
            make_packet(0xAD,0xAF,0xA5,&frames[0]); frames[1]=frames[0]; break;
        case SHARP_RG10B_COMMAND_SLEEP_ON:
            if (!s->power || !state_packet(s,&frames[1])) return IR_ERROR_INVALID_STATE;
            make_packet(0x4D,0x07,0xC0,&frames[0]); frames[2]=frames[1]; count=3; break;
        default: return IR_ERROR_INVALID_STATE;
    }
    out->carrier_hz=SHARP_CARRIER_HZ; out->duty_percent=50;
    for (unsigned i=0;i<count;++i)
        if (append_packet(out,&frames[i],i+1u<count)!=IR_OK) return IR_ERROR_CAPACITY;
    return IR_OK;
}
