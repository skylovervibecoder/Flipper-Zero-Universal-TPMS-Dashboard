/* Test host-side di safe_file: sostituzione normale, errore di scrittura e
 * "spegnimento" simulato prima di OGNI operazione su disco, seguito dal recupero. */
#include <dirent.h>
#include <setjmp.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdio.h>
#include "../safe_file.h"

extern int g_ops_left, g_ops_done;
extern jmp_buf g_crash;
void stub_ff_puts(FlipperFormat* f, const char* s);

static int g_fail = 0;
#define CHECK(c, ...) do { if(!(c)) { g_fail++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while(0)

static char g_dir[128], g_base[160];

static void wipe(void) {
    char cmd[300];
    snprintf(cmd, sizeof(cmd), "rm -rf %s && mkdir -p %s", g_dir, g_dir);
    if(system(cmd) != 0) abort();
}
static void put(const char* path, const char* c) { FILE* f = fopen(path, "w"); fputs(c, f); fclose(f); }
static bool get(const char* path, char* out, size_t n) {
    FILE* f = fopen(path, "r"); if(!f) return false;
    size_t r = fread(out, 1, n - 1, f); out[r] = 0; fclose(f); return true;
}
static int count_files(void) {
    int n = 0; DIR* d = opendir(g_dir); struct dirent* e;
    while((e = readdir(d))) if(e->d_name[0] != '.') n++;
    closedir(d); return n;
}

static bool save(Storage* st, const char* content, bool write_ok) {
    SafeFile sf;
    if(!safefile_begin(&sf, st, g_base)) return false;
    stub_ff_puts(safefile_ff(&sf), content);
    return safefile_commit(&sf, write_ok);
}

static void test_normal(Storage* st) {
    char buf[32];
    wipe();
    CHECK(save(st, "new", true), "primo salvataggio");
    CHECK(get(g_base, buf, sizeof buf) && !strcmp(buf, "new"), "contenuto 1");
    CHECK(count_files() == 1, "residui dopo salvataggio: %d", count_files());
    CHECK(save(st, "new2", true), "sovrascrittura");
    CHECK(get(g_base, buf, sizeof buf) && !strcmp(buf, "new2"), "contenuto 2");
    CHECK(count_files() == 1, "residui dopo sovrascrittura: %d", count_files());
}

static void test_write_error(Storage* st) {
    char buf[32];
    wipe(); put(g_base, "old");
    CHECK(!save(st, "garbage", false), "errore di scrittura deve ritornare false");
    CHECK(get(g_base, buf, sizeof buf) && !strcmp(buf, "old"), "il vecchio file deve restare");
    CHECK(count_files() == 1, "il .tmp va rimosso");
}

static void test_crash(Storage* st, bool had_old) {
    volatile int max_ops = 0;
    for(volatile int k = 0; k < 40; k++) {
        wipe();
        if(had_old) put(g_base, "old");
        g_ops_done = 0; g_ops_left = k;
        bool crashed = false;
        if(setjmp(g_crash) == 0) save(st, "new", true); else crashed = true;
        g_ops_left = -1;
        if(!crashed) { max_ops = g_ops_done; }

        safefile_recover_dir(st, g_dir);
        safefile_recover_dir(st, g_dir); /* idempotente */

        char buf[32] = "";
        bool exists = get(g_base, buf, sizeof buf);
        if(had_old) {
            CHECK(exists, "[old, crash@%d] il file e' sparito!", k);
            CHECK(!strcmp(buf, "old") || !strcmp(buf, "new"), "[old, crash@%d] contenuto '%s'", k, buf);
        } else if(exists) {
            CHECK(!strcmp(buf, "new"), "[nuovo, crash@%d] contenuto parziale '%s'", k, buf);
        }
        if(!crashed) CHECK(exists && !strcmp(buf, "new"), "[crash@%d] senza crash deve valere 'new'", k);
        CHECK(count_files() == (exists ? 1 : 0), "[%s, crash@%d] residui .tmp/.bak: %d file", had_old ? "old" : "nuovo", k, count_files());
        if(!crashed) break;
    }
    printf("  scenario %s: provati %d punti di spegnimento\n", had_old ? "con file esistente" : "primo salvataggio", max_ops + 1);
}

int main(void) {
    snprintf(g_dir, sizeof g_dir, "/tmp/safefile_test_%d", (int)getpid());
    snprintf(g_base, sizeof g_base, "%s/car.car", g_dir);
    Storage* st = (Storage*)1; /* l'stub non lo usa */
    test_normal(st);
    test_write_error(st);
    test_crash(st, true);
    test_crash(st, false);
    wipe(); rmdir(g_dir);
    if(g_fail) { printf("%d FALLITI\n", g_fail); return 1; }
    printf("safe_file: tutti i test OK\n");
    return 0;
}
