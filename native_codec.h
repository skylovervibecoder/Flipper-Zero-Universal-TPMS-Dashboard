/*
 * native_codec - codec nativo Nissan/Renault (FSK, Manchester, 433.92 MHz).
 *
 * Modulo PURO: nessuna dipendenza da furi/HAL, quindi si compila e si testa
 * anche sul PC (vedi tests/). Estratto da universal_tpms_dashboard.c senza
 * cambiare il comportamento.
 *
 * Formato frame (9 byte, Manchester: 1 = "10", 0 = "01", MSB first):
 *   [0] bit7..2 = flag , bit1..0 = pressione bit 9..8
 *   [1] pressione bit 7..0          kPa = valore * 0.75
 *   [2] temperatura + 30            (C)
 *   [3..5] ID sensore (3 byte)
 *   [6] byte stato 1   [7] byte stato 2
 *   [8] CRC8 (poly 0x07, init 0x00) sui byte 0..7
 * Preambolo: "01" x15 + "10", simboli da 50 us.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NATIVE_FRAME_LEN 9U
#define NATIVE_TE_US     50U    /* durata di un simbolo (mezzo bit) */
#define NATIVE_GAP_US    10000U /* pausa dopo ogni ripetizione */

/* Impulsi per ripetizione nel caso peggiore (nessuna fusione di livelli uguali):
 * preambolo 15*2 + 2 simboli, dati 72 bit * 2 simboli, + 1 pausa. */
#define NATIVE_PULSES_PER_REPEAT (15U * 2U + 2U + NATIVE_FRAME_LEN * 8U * 2U + 1U)
#define NATIVE_MAX_PULSES(repeats) ((size_t)(repeats) * NATIVE_PULSES_PER_REPEAT)

typedef struct {
    bool level;
    uint32_t duration_us;
} NativePulse;

/* Dati di una ruota per costruire un frame. */
typedef struct {
    uint8_t id[3];
    uint8_t flags6; /* raw[0] >> 2 */
    uint8_t b6;
    uint8_t b7;
    uint16_t kpa;
    int8_t temp; /* gradi C */
} NativeFrameParams;

uint8_t native_crc8(const uint8_t* data, size_t len);

/* codice grezzo <-> kPa (1 unita' = 0.75 kPa) */
uint16_t native_raw_to_kpa(uint16_t raw);
uint16_t native_kpa_to_raw(uint16_t kpa);

void native_build_frame(const NativeFrameParams* p, uint8_t out[NATIVE_FRAME_LEN]);
bool native_frame_crc_ok(const uint8_t f[NATIVE_FRAME_LEN]);

/* ---- recupero di frame con 1 bit sbagliato ---------------------------------
 * Il CRC8 0x07 su 72 bit ha distanza di Hamming 4: un errore su 1 bit si
 * corregge in modo univoco, uno su 2 bit non si confonde mai con quello.
 * Con un numero DISPARI di bit sbagliati (3, 5, ...) puo' invece "correggere"
 * nel frame sbagliato (misurato sul PC: ~1% dei frame con 3 bit errati mostrerebbe
 * valori diversi). Per questo native_frame_recover accetta il risultato solo se e'
 * coerente con una ruota gia' nota: ID uguale e pressione/temperatura entro
 * MAX_DKPA / MAX_DTEMP dall'ultima lettura buona. Cosi' l'errore residuo e' limitato
 * (pochi kPa) e la lettura successiva pulita lo sostituisce. */
#define NATIVE_RECOVER_MAX_DKPA  8U /* ~1.2 psi */
#define NATIVE_RECOVER_MAX_DTEMP 2

typedef struct {
    uint8_t id[3];
    bool has_prev; /* c'e' una lettura valida precedente */
    uint16_t prev_kpa;
    int16_t prev_temp;
} NativeKnown;

/* Se il CRC e' errato prova a invertire ogni bit; ritorna l'indice del bit
 * corretto (0..71, MSB first) lasciando f corretto, oppure -1. */
int native_frame_correct_1bit(uint8_t f[NATIVE_FRAME_LEN]);

/* Come sopra ma accetta solo se coerente con una delle ruote note. f viene
 * modificato solo in caso di successo; *which = indice della ruota. */
int native_frame_recover(
    uint8_t f[NATIVE_FRAME_LEN],
    const NativeKnown* known,
    size_t n_known,
    size_t* which);

/* Campi di un frame con CRC gia' verificato. */
void native_frame_fields(const uint8_t f[NATIVE_FRAME_LEN], uint16_t* kpa, int16_t* temp);

/* Costruisce gli impulsi di `repeats` ripetizioni del frame. Ritorna il numero
 * di impulsi scritti; *overflow (se non NULL) diventa true se `cap` non basta
 * (in quel caso l'output e' incompleto e NON va trasmesso). */
size_t native_build_pulses(
    const uint8_t frame[NATIVE_FRAME_LEN],
    uint8_t repeats,
    NativePulse* out,
    size_t cap,
    bool* overflow);

/* ---- decoder (RX) -------------------------------------------------------- */
typedef struct {
    uint32_t reg; /* registro a scorrimento degli ultimi simboli */
    bool in_data;
    bool invert;
    uint8_t half;  /* 0 = attendo 1o simbolo della coppia, 1 = attendo il 2o */
    uint8_t first; /* 1o simbolo della coppia */
    uint8_t nbits;
    uint8_t frame[NATIVE_FRAME_LEN];
} NativeDecoder;

void native_dec_reset(NativeDecoder* d);

/* Un impulso (livello + durata in us). Ritorna true a frame completo (72 bit,
 * in d->frame): il CRC va controllato dal chiamante. */
bool native_dec_pulse(NativeDecoder* d, bool level, uint32_t dur_us);

#ifdef __cplusplus
}
#endif
