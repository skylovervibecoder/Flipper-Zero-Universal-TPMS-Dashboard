/* Copia VERBATIM del codec originale (v0.3.0beta), usata come riferimento nei test. */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#define FRAME_LEN 9U
#define TE_US 50U
#define GAP_US 10000U
#define SYNC_NORMAL 0x556UL
#define SYNC_INVERTED 0xAA9UL
#define MAX_PULSES 900U
#define REPEATS 4U
static __attribute__((unused)) uint8_t crc8_07(const uint8_t* d, size_t n) {
    uint8_t c = 0;
    for(size_t i = 0; i < n; i++) {
        c ^= d[i];
        for(int b = 0; b < 8; b++) {
            c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x07) : (uint8_t)(c << 1);
        }
    }
    return c;
}

/* codice grezzo -> kPa (1 unita' = 0.75 kPa) */
static __attribute__((unused)) uint16_t raw_to_kpa(uint16_t raw) {
    return (uint16_t)(((uint32_t)raw * 3U + 2U) / 4U);
}

/* kPa -> codice grezzo */
static __attribute__((unused)) uint16_t kpa_to_raw(uint16_t kpa) {
    return (uint16_t)(((uint32_t)kpa * 4U + 1U) / 3U);
}

typedef struct {
    uint32_t reg; /* registro a scorrimento degli ultimi simboli */
    bool in_data;
    bool invert;
    uint8_t half;  /* 0 = attendo 1o simbolo della coppia, 1 = attendo il 2o */
    uint8_t first; /* 1o simbolo della coppia */
    uint8_t nbits;
    uint8_t frame[FRAME_LEN];
} Decoder;

static __attribute__((unused)) void dec_reset(Decoder* d) {
    d->reg = 0;
    d->in_data = false;
    d->half = 0;
    d->nbits = 0;
}

/* Un simbolo (mezzo bit da 50 us). Ritorna true a frame completo (72 bit). */
static __attribute__((unused)) bool dec_symbol(Decoder* d, uint8_t sym) {
    if(!d->in_data) {
        d->reg = (d->reg << 1U) | sym;
        uint32_t tail = d->reg & 0xFFFU;
        if(tail == SYNC_NORMAL || tail == SYNC_INVERTED) {
            d->invert = (tail == SYNC_INVERTED);
            d->in_data = true;
            d->half = 0;
            d->nbits = 0;
            memset(d->frame, 0, FRAME_LEN);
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
        dec_reset(d);
        return false;
    }

    uint8_t bit = (uint8_t)(d->first ^ (d->invert ? 1U : 0U)); /* "10" = 1 */
    if(bit) d->frame[d->nbits >> 3] |= (uint8_t)(0x80U >> (d->nbits & 7U));
    d->nbits++;

    if(d->nbits >= FRAME_LEN * 8U) {
        d->in_data = false;
        d->reg = 0;
        return true;
    }
    return false;
}

/* Un impulso (livello + durata in us). Ritorna true a frame completo. */
static __attribute__((unused)) bool dec_pulse(Decoder* d, bool level, uint32_t dur_us) {
    uint32_t n = (dur_us + TE_US / 2U) / TE_US; /* durata in simboli */
    if(n == 0U) { /* glitch */
        dec_reset(d);
        return false;
    }
    /* Un impulso lungo (es. la pausa dopo il frame) contiene al piu' 2 simboli
     * ancora validi: li passo al decoder, poi azzero. */
    uint32_t k = (n > 2U) ? 2U : n;
    bool done = false;
    for(uint32_t i = 0; i < k && !done; i++) {
        done = dec_symbol(d, level ? 1U : 0U);
    }
    if(n > 2U && !done) dec_reset(d);
    return done;
}

/* ------------------------------------------------------------------------ */
/* END DECODER                                                                */
/* ------------------------------------------------------------------------ */

/* ------------------------------------------------------------------------ */
/* Stato dell'app                                                             */

/* ---- TX originale (LevelDuration sostituito da una struct equivalente) ---- */
typedef struct { bool level; uint32_t dur; } RefLd;
static RefLd g_pulses[MAX_PULSES];
static size_t g_n_pulses = 0;
static void push_sym(bool level, uint32_t dur) {
    if(g_n_pulses > 0 && g_pulses[g_n_pulses - 1].level == level) {
        g_pulses[g_n_pulses - 1].dur += dur;
    } else if(g_n_pulses < MAX_PULSES) {
        g_pulses[g_n_pulses].level = level; g_pulses[g_n_pulses].dur = dur; g_n_pulses++;
    }
}
static void ref_build_frame(uint8_t flags6, uint8_t b6, uint8_t b7, uint16_t kpa, int8_t temp, const uint8_t* id, uint8_t* d) {
    uint16_t p = kpa_to_raw(kpa);
    d[0] = (uint8_t)((flags6 << 2) | ((p >> 8) & 3));
    d[1] = (uint8_t)(p & 0xFF);
    d[2] = (uint8_t)(temp + 30);
    memcpy(&d[3], id, 3);
    d[6] = b6;
    d[7] = b7;
    d[8] = crc8_07(d, 8);
}
static void ref_build_pulses(const uint8_t* d) {
    g_n_pulses = 0;
    for(uint32_t r = 0; r < REPEATS; r++) {
        for(int i = 0; i < 15; i++) { push_sym(false, TE_US); push_sym(true, TE_US); }
        push_sym(true, TE_US);
        push_sym(false, TE_US);
        for(size_t i = 0; i < FRAME_LEN; i++) {
            for(int b = 7; b >= 0; b--) {
                if((d[i] >> b) & 1) { push_sym(true, TE_US); push_sym(false, TE_US); }
                else { push_sym(false, TE_US); push_sym(true, TE_US); }
            }
        }
        push_sym(false, GAP_US);
    }
}
