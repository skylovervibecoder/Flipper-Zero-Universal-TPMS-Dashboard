/* Implementazione POSIX delle poche API Storage/FlipperFormat usate da safe_file.c,
 * con iniezione di "spegnimenti" (longjmp) prima di ogni operazione che modifica il disco. */
#include <dirent.h>
#include <setjmp.h>
#include <sys/stat.h>
#include <unistd.h>
#include "flipper_stub.h"

struct Storage { int dummy; };
struct File { DIR* d; };
struct FlipperFormat { FILE* fp; };

int g_ops_left = -1; /* -1 = nessun crash; n = crash prima della (n+1)-esima operazione */
jmp_buf g_crash;
int g_ops_done = 0;

static void maybe_crash(void) {
    g_ops_done++;
    if(g_ops_left == 0) longjmp(g_crash, 1);
    if(g_ops_left > 0) g_ops_left--;
}

bool file_info_is_dir(const FileInfo* i) { return i->flags & 1; }
File* storage_file_alloc(Storage* s) { (void)s; return calloc(1, sizeof(File)); }
void storage_file_free(File* f) { free(f); }
bool storage_dir_open(File* f, const char* p) { f->d = opendir(p); return f->d != NULL; }
bool storage_dir_close(File* f) { if(f->d) closedir(f->d); f->d = NULL; return true; }
bool storage_dir_read(File* f, FileInfo* i, char* name, uint16_t n) {
    struct dirent* e;
    while((e = readdir(f->d))) {
        if(!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        i->flags = (e->d_type == DT_DIR) ? 1 : 0;
        snprintf(name, n, "%s", e->d_name);
        return true;
    }
    return false;
}
bool storage_common_exists(Storage* s, const char* p) { (void)s; struct stat st; return stat(p, &st) == 0; }
FS_Error storage_common_rename(Storage* s, const char* a, const char* b) {
    (void)s; maybe_crash();
    if(storage_common_exists(s, b)) return FSE_NOT_EXIST + 1; /* FatFS: rename su file esistente fallisce */
    return rename(a, b) == 0 ? FSE_OK : FSE_NOT_EXIST;
}
FS_Error storage_simply_remove(Storage* s, const char* p) {
    (void)s; maybe_crash();
    unlink(p);
    return FSE_OK;
}
FlipperFormat* flipper_format_file_alloc(Storage* s) { (void)s; return calloc(1, sizeof(FlipperFormat)); }
void flipper_format_free(FlipperFormat* f) { free(f); }
bool flipper_format_file_open_always(FlipperFormat* f, const char* p) {
    maybe_crash();
    f->fp = fopen(p, "w"); /* tronca: un crash dopo questo lascia un .tmp vuoto/parziale */
    return f->fp != NULL;
}
bool flipper_format_file_close(FlipperFormat* f) {
    maybe_crash();
    bool ok = f->fp && fclose(f->fp) == 0;
    f->fp = NULL;
    return ok;
}
/* helper del test */
void stub_ff_puts(FlipperFormat* f, const char* s) { fputs(s, f->fp); }
