/* native_codec - vedi native_codec.h */
#include "native_codec.h"

#include <string.h>

#define SYNC_NORMAL   0x556UL /* simboli ...0101 0101 0110 (fine preambolo) */
#define SYNC_INVERTED 0xAA9UL /* stessa cosa a polarita' invertita */

uint8_t native_crc8(const uint8_t* data, size_t len) {
    uint8_t c = 0;
    for(size_t i = 0; i < len; i++) {
        c ^= data[i];
        for(int b = 0; b < 8; b++) {
            c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x07) : (uint8_t)(c << 1);
        }
    }
    return c;
}

uint16_t native_raw_to_kpa(uint16_t raw) {
    return (uint16_t)(((uint32_t)raw * 3U + 2U) / 4U);
}

uint16_t native_kpa_to_raw(uint16_t kpa) {
    return (uint16_t)(((uint32_t)kpa * 4U + 1U) / 3U);
}

void native_build_frame(const NativeFrameParams* p, uint8_t out[NATIVE_FRAME_LEN]) {
    uint16_t raw = native_kpa_to_raw(p->kpa);
    out[0] = (uint8_t)((p->flags6 << 2) | ((raw >> 8) & 3));
    out[1] = (uint8_t)(raw & 0xFF);
    out[2] = (uint8_t)(p->temp + 30);
    memcpy(&out[3], p->id, 3);
    out[6] = p->b6;
    out[7] = p->b7;
    out[8] = native_crc8(out, 8);
}

bool native_frame_crc_ok(const uint8_t f[NATIVE_FRAME_LEN]) {
    return native_crc8(f, 8U) == f[8];
}

void native_frame_fields(const uint8_t f[NATIVE_FRAME_LEN], uint16_t* kpa, int16_t* temp) {
    uint16_t raw = (uint16_t)((((uint16_t)f[0] & 3U) << 8) | f[1]);
    if(kpa) *kpa = native_raw_to_kpa(raw);
    if(temp) *temp = (int16_t)((int)f[2] - 30);
}

int native_frame_correct_1bit(uint8_t f[NATIVE_FRAME_LEN]) {
    if(native_frame_crc_ok(f)) return -1; /* niente da correggere */
    for(unsigned bit = 0; bit < NATIVE_FRAME_LEN * 8U; bit++) {
        const uint8_t mask = (uint8_t)(0x80U >> (bit & 7U));
        f[bit >> 3] ^= mask;
        if(native_frame_crc_ok(f)) return (int)bit;
        f[bit >> 3] ^= mask;
    }
    return -1;
}

int native_frame_recover(
    uint8_t f[NATIVE_FRAME_LEN],
    const NativeKnown* known,
    size_t n_known,
    size_t* which) {
    uint8_t t[NATIVE_FRAME_LEN];
    memcpy(t, f, NATIVE_FRAME_LEN);
    int bit = native_frame_correct_1bit(t);
    if(bit < 0) return -1;

    for(size_t k = 0; k < n_known; k++) {
        if(memcmp(t + 3, known[k].id, 3) != 0) continue;
        if(!known[k].has_prev) return -1; /* la prima lettura di una ruota deve essere pulita */
        uint16_t kpa;
        int16_t temp;
        native_frame_fields(t, &kpa, &temp);
        int dk = (int)kpa - (int)known[k].prev_kpa;
        int dt = (int)temp - (int)known[k].prev_temp;
        if(dk < 0) dk = -dk;
        if(dt < 0) dt = -dt;
        if(dk > (int)NATIVE_RECOVER_MAX_DKPA || dt > NATIVE_RECOVER_MAX_DTEMP) return -1;
        memcpy(f, t, NATIVE_FRAME_LEN);
        if(which) *which = k;
        return bit;
    }
    return -1;
}

/* ---- TX ------------------------------------------------------------------- */

typedef struct {
    NativePulse* out;
    size_t cap;
    size_t n;
    bool overflow;
} PulseWriter;

/* Aggiunge un simbolo; livelli uguali consecutivi si fondono in un solo impulso. */
static void push_sym(PulseWriter* w, bool level, uint32_t dur) {
    if(w->n > 0U && w->out[w->n - 1U].level == level) {
        w->out[w->n - 1U].duration_us += dur;
    } else if(w->n < w->cap) {
        w->out[w->n].level = level;
        w->out[w->n].duration_us = dur;
        w->n++;
    } else {
        w->overflow = true;
    }
}

size_t native_build_pulses(
    const uint8_t frame[NATIVE_FRAME_LEN],
    uint8_t repeats,
    NativePulse* out,
    size_t cap,
    bool* overflow) {
    PulseWriter w = {.out = out, .cap = cap, .n = 0, .overflow = false};

    for(uint32_t r = 0; r < repeats; r++) {
        /* preambolo: "01" x15 + "10" */
        for(int i = 0; i < 15; i++) {
            push_sym(&w, false, NATIVE_TE_US);
            push_sym(&w, true, NATIVE_TE_US);
        }
        push_sym(&w, true, NATIVE_TE_US);
        push_sym(&w, false, NATIVE_TE_US);
        /* dati Manchester: 1 = "10", 0 = "01" */
        for(size_t i = 0; i < NATIVE_FRAME_LEN; i++) {
            for(int b = 7; b >= 0; b--) {
                if((frame[i] >> b) & 1) {
                    push_sym(&w, true, NATIVE_TE_US);
                    push_sym(&w, false, NATIVE_TE_US);
                } else {
                    push_sym(&w, false, NATIVE_TE_US);
                    push_sym(&w, true, NATIVE_TE_US);
                }
            }
        }
        push_sym(&w, false, NATIVE_GAP_US);
    }
    if(overflow) *overflow = w.overflow;
    return w.n;
}

/* ---- RX ------------------------------------------------------------------- */

void native_dec_reset(NativeDecoder* d) {
    d->reg = 0;
    d->in_data = false;
    d->half = 0;
    d->nbits = 0;
}

/* Un simbolo (mezzo bit da 50 us). Ritorna true a frame completo (72 bit). */
static bool dec_symbol(NativeDecoder* d, uint8_t sym) {
    if(!d->in_data) {
        d->reg = (d->reg << 1U) | sym;
        uint32_t tail = d->reg & 0xFFFU;
        if(tail == SYNC_NORMAL || tail == SYNC_INVERTED) {
            d->invert = (tail == SYNC_INVERTED);
            d->in_data = true;
            d->half = 0;
            d->nbits = 0;
            memset(d->frame, 0, NATIVE_FRAME_LEN);
        }
        return false;
    }

    if(d->half == 0U) {
        d->first = sym;
        d->half = 1;
        return false;
    }

    d->half = 0;
    if(d->first == sym) { /* Manchester non valido: torna a cercare il preambolo */
        native_dec_reset(d);
        return false;
    }

    uint8_t bit = (uint8_t)(d->first ^ (d->invert ? 1U : 0U)); /* "10" = 1 */
    if(bit) d->frame[d->nbits >> 3] |= (uint8_t)(0x80U >> (d->nbits & 7U));
    d->nbits++;

    if(d->nbits >= NATIVE_FRAME_LEN * 8U) {
        d->in_data = false;
        d->reg = 0;
        return true;
    }
    return false;
}

bool native_dec_pulse(NativeDecoder* d, bool level, uint32_t dur_us) {
    uint32_t n = (dur_us + NATIVE_TE_US / 2U) / NATIVE_TE_US; /* durata in simboli */
    if(n == 0U) { /* glitch */
        native_dec_reset(d);
        return false;
    }
    /* Un impulso lungo (es. la pausa dopo il frame) contiene al piu' 2 simboli
     * ancora validi: li passo al decoder, poi azzero. */
    uint32_t k = (n > 2U) ? 2U : n;
    bool done = false;
    for(uint32_t i = 0; i < k && !done; i++) {
        done = dec_symbol(d, level ? 1U : 0U);
    }
    if(n > 2U && !done) native_dec_reset(d);
    return done;
}
