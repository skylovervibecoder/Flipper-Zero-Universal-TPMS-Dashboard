/* safe_file - vedi safe_file.h */
#include "safe_file.h"

#include <stdio.h>
#include <string.h>

static bool path_join(char* out, size_t n, const char* base, const char* suffix) {
    int r = snprintf(out, n, "%s%s", base, suffix);
    return r > 0 && (size_t)r < n;
}

bool safefile_begin(SafeFile* sf, Storage* st, const char* path) {
    memset(sf, 0, sizeof(*sf));
    sf->st = st;
    if(!path_join(sf->path, sizeof(sf->path), path, "") ||
       !path_join(sf->tmp, sizeof(sf->tmp), path, ".tmp") ||
       !path_join(sf->bak, sizeof(sf->bak), path, ".bak")) {
        return false;
    }
    sf->ff = flipper_format_file_alloc(st);
    if(!flipper_format_file_open_always(sf->ff, sf->tmp)) {
        flipper_format_free(sf->ff);
        sf->ff = NULL;
        return false;
    }
    return true;
}

bool safefile_commit(SafeFile* sf, bool write_ok) {
    if(!sf->ff) return false;
    bool ok = flipper_format_file_close(sf->ff) && write_ok;
    flipper_format_free(sf->ff);
    sf->ff = NULL;

    if(!ok) {
        storage_simply_remove(sf->st, sf->tmp);
        return false;
    }

    /* 1) il vecchio file (se c'e') diventa .bak */
    bool had_old = storage_common_exists(sf->st, sf->path);
    if(had_old) {
        storage_simply_remove(sf->st, sf->bak);
        if(storage_common_rename(sf->st, sf->path, sf->bak) != FSE_OK) {
            storage_simply_remove(sf->st, sf->tmp);
            return false; /* vecchio file ancora al suo posto */
        }
    }
    /* 2) il nuovo prende il suo posto */
    if(storage_common_rename(sf->st, sf->tmp, sf->path) != FSE_OK) {
        if(had_old) storage_common_rename(sf->st, sf->bak, sf->path); /* ripristino */
        storage_simply_remove(sf->st, sf->tmp);
        return false;
    }
    /* 3) pulizia */
    if(had_old) storage_simply_remove(sf->st, sf->bak);
    return true;
}

void safefile_remove(Storage* st, const char* path) {
    char tmp[SAFEFILE_PATH_MAX];
    char bak[SAFEFILE_PATH_MAX];
    storage_simply_remove(st, path);
    if(path_join(tmp, sizeof(tmp), path, ".tmp")) storage_simply_remove(st, tmp);
    if(path_join(bak, sizeof(bak), path, ".bak")) storage_simply_remove(st, bak);
}

/*
 * Stati possibili dopo un'interruzione (tmp = nuovo completo/parziale, bak = vecchio):
 *   - scrittura del .tmp in corso      : niente .bak            -> cancello il .tmp
 *   - vecchio spostato in .bak         : .bak + .tmp, no file   -> .tmp diventa il file
 *   - .tmp gia' al suo posto           : file + .bak            -> cancello il .bak
 *   - rename fallito a meta'           : .bak, no file, no .tmp -> .bak torna file
 */
void safefile_recover_dir(Storage* st, const char* dir) {
    File* d = storage_file_alloc(st);
    if(!storage_dir_open(d, dir)) {
        storage_file_free(d);
        return;
    }

    /* raccolgo i nomi prima di modificare la cartella (max 16 residui) */
    enum { MAXR = 16 };
    char names[MAXR][SAFEFILE_PATH_MAX];
    uint8_t n = 0;
    FileInfo info;
    char name[64];
    while(n < MAXR && storage_dir_read(d, &info, name, sizeof(name))) {
        size_t l = strlen(name);
        if(file_info_is_dir(&info) || l <= 4U) continue;
        if(strcmp(name + l - 4U, ".tmp") != 0 && strcmp(name + l - 4U, ".bak") != 0) continue;
        if(snprintf(names[n], sizeof(names[n]), "%s/%s", dir, name) <= 0) continue;
        n++;
    }
    storage_dir_close(d);
    storage_file_free(d);

    for(uint8_t i = 0; i < n; i++) {
        char* p = names[i];
        size_t l = strlen(p);
        char base[SAFEFILE_PATH_MAX];
        memcpy(base, p, l - 4U);
        base[l - 4U] = 0;
        char tmp[SAFEFILE_PATH_MAX];
        char bak[SAFEFILE_PATH_MAX];
        if(!path_join(tmp, sizeof(tmp), base, ".tmp") || !path_join(bak, sizeof(bak), base, ".bak"))
            continue;

        bool has_base = storage_common_exists(st, base);
        bool has_tmp = storage_common_exists(st, tmp);
        bool has_bak = storage_common_exists(st, bak);

        if(has_bak && !has_base) {
            /* interrotto durante la sostituzione: preferisco il nuovo (completo), se c'e' */
            if(has_tmp) {
                if(storage_common_rename(st, tmp, base) == FSE_OK) {
                    storage_simply_remove(st, bak);
                } else {
                    storage_common_rename(st, bak, base);
                }
            } else {
                storage_common_rename(st, bak, base);
            }
        } else if(has_bak) {
            storage_simply_remove(st, bak); /* il nuovo file e' gia' al suo posto */
        }
        if(storage_common_exists(st, tmp)) storage_simply_remove(st, tmp);
    }
}
