/*
 * safe_file - scrittura "quasi atomica" dei file FlipperFormat.
 *
 * Il file vero non viene mai troncato: si scrive su "<path>.tmp"; a scrittura
 * riuscita il vecchio file diventa "<path>.bak", il .tmp prende il suo posto e
 * il .bak viene cancellato. Se la batteria muore o l'app crasha in un punto
 * qualsiasi, safefile_recover_dir() (da chiamare all'avvio) ripristina uno
 * stato coerente: o il file vecchio, o quello nuovo completo.
 */
#pragma once

#include <stdbool.h>
#include <storage/storage.h>
#include <flipper_format/flipper_format.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SAFEFILE_PATH_MAX 128U

typedef struct {
    Storage* st;
    FlipperFormat* ff;
    char path[SAFEFILE_PATH_MAX];
    char tmp[SAFEFILE_PATH_MAX];
    char bak[SAFEFILE_PATH_MAX];
} SafeFile;

/* Apre "<path>.tmp" in scrittura. false = errore (nulla da chiudere). */
bool safefile_begin(SafeFile* sf, Storage* st, const char* path);

/* Il FlipperFormat su cui scrivere. */
static inline FlipperFormat* safefile_ff(SafeFile* sf) {
    return sf->ff;
}

/* Chiude il file. Se write_ok e la chiusura riesce, sostituisce il file finale;
 * altrimenti scarta il .tmp e lascia intatto il vecchio file. Ritorna true solo
 * se il nuovo file e' al suo posto. */
bool safefile_commit(SafeFile* sf, bool write_ok);

/* Rimuove il file e gli eventuali .tmp/.bak residui. */
void safefile_remove(Storage* st, const char* path);

/* All'avvio, su una cartella: chiude le sostituzioni interrotte. */
void safefile_recover_dir(Storage* st, const char* dir);

#ifdef __cplusplus
}
#endif
