/*
 * lf_wake - impulso LF a 125 kHz dall'antenna RFID del Flipper, per "svegliare"
 * i sensori TPMS che si attivano con un campo LF (quando fermi molti sensori
 * dormono e non trasmettono).
 *
 * E' una portante continua (CW) a 125 kHz, NON un comando modulato specifico di
 * un costruttore: sveglia i sensori che reagiscono alla sola presenza del campo.
 * L'antenna del Flipper e' debole: va tenuta a pochi cm dal fianco della gomma,
 * vicino alla valvola.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LF_WAKE_FREQ_HZ    125000.0f
#define LF_WAKE_BURST_MS   250U /* durata dell'impulso */
#define LF_WAKE_STEP_MS    10U  /* granularita' di controllo dell'annullamento */

/* Callback: ritorna true se l'impulso va interrotto. Puo' essere NULL. */
typedef bool (*LfWakeAbort)(void* ctx);

/* Emette un impulso di `burst_ms`. Blocca per tutta la durata (la portante e'
 * sempre spenta all'uscita, anche in caso di interruzione). Ritorna true se
 * l'impulso e' stato emesso per intero. */
bool lf_wake_pulse(uint32_t burst_ms, LfWakeAbort should_abort, void* ctx);

#ifdef __cplusplus
}
#endif
