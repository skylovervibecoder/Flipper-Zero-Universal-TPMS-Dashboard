/* Test host-side di native_codec: equivalenza con il codec originale v0.3.0beta,
 * round-trip codifica/decodifica, CRC, overflow. Build: make -C tests */
#include <stdio.h>
#include <stdlib.h>
#include "../native_codec.h"
#include "ref_original.h"

static int g_fail = 0;
#define CHECK(c, ...) do { if(!(c)) { g_fail++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while(0)

static void test_conversions(void) {
    for(uint16_t r = 0; r < 1024; r++) CHECK(native_raw_to_kpa(r) == raw_to_kpa(r), "raw_to_kpa %u", r);
    for(uint16_t k = 0; k < 800; k++) CHECK(native_kpa_to_raw(k) == kpa_to_raw(k), "kpa_to_raw %u", k);
    /* round trip: kPa -> raw -> kPa deve tornare entro 1 kPa */
    for(uint16_t k = 0; k <= 760; k++) {
        int d = (int)native_raw_to_kpa(native_kpa_to_raw(k)) - (int)k;
        CHECK(d >= -1 && d <= 1, "roundtrip kPa %u -> %d", k, d);
    }
}

static void test_crc(void) {
    uint8_t buf[8];
    srand(1);
    for(int n = 0; n < 2000; n++) {
        for(int i = 0; i < 8; i++) buf[i] = (uint8_t)rand();
        CHECK(native_crc8(buf, 8) == crc8_07(buf, 8), "crc mismatch");
    }
    uint8_t z[8] = {0};
    CHECK(native_crc8(z, 8) == 0, "crc di zeri != 0");
}

static void test_frame_and_pulses(void) {
    srand(2);
    static NativePulse np[NATIVE_MAX_PULSES(REPEATS)];
    for(int n = 0; n < 3000; n++) {
        NativeFrameParams p;
        p.id[0] = (uint8_t)rand(); p.id[1] = (uint8_t)rand(); p.id[2] = (uint8_t)rand();
        p.flags6 = (uint8_t)(rand() & 0x3F);
        p.b6 = (uint8_t)rand(); p.b7 = (uint8_t)rand();
        p.kpa = (uint16_t)(rand() % 770);
        p.temp = (int8_t)((rand() % 120) - 30);

        uint8_t a[9], b[9];
        native_build_frame(&p, a);
        ref_build_frame(p.flags6, p.b6, p.b7, p.kpa, p.temp, p.id, b);
        CHECK(memcmp(a, b, 9) == 0, "frame diverso");
        CHECK(native_frame_crc_ok(a), "crc frame");

        bool ov = true;
        size_t cnt = native_build_pulses(a, REPEATS, np, NATIVE_MAX_PULSES(REPEATS), &ov);
        ref_build_pulses(b);
        CHECK(!ov, "overflow inatteso");
        CHECK(cnt == g_n_pulses, "n impulsi %zu vs %zu", cnt, g_n_pulses);
        for(size_t i = 0; i < cnt && i < g_n_pulses; i++) {
            if(np[i].level != g_pulses[i].level || np[i].duration_us != g_pulses[i].dur) {
                CHECK(0, "impulso %zu diverso", i); break;
            }
        }
    }
}

/* codifica -> impulsi -> decoder nativo e di riferimento: stesso frame */
static void test_roundtrip_decode(void) {
    srand(3);
    static NativePulse np[NATIVE_MAX_PULSES(REPEATS)];
    for(int n = 0; n < 500; n++) {
        NativeFrameParams p = {.id = {(uint8_t)rand(), (uint8_t)rand(), (uint8_t)rand()},
            .flags6 = (uint8_t)(rand() & 0x3F), .b6 = (uint8_t)rand(), .b7 = (uint8_t)rand(),
            .kpa = (uint16_t)(150 + rand() % 400), .temp = (int8_t)(rand() % 80)};
        uint8_t f[9];
        native_build_frame(&p, f);
        size_t cnt = native_build_pulses(f, REPEATS, np, NATIVE_MAX_PULSES(REPEATS), NULL);

        NativeDecoder d; native_dec_reset(&d);
        Decoder rd; dec_reset(&rd);
        int got = 0, rgot = 0;
        for(size_t i = 0; i < cnt; i++) {
            if(native_dec_pulse(&d, np[i].level, np[i].duration_us)) {
                got++;
                CHECK(memcmp(d.frame, f, 9) == 0, "frame decodificato diverso");
                uint16_t kpa; int16_t t;
                native_frame_fields(d.frame, &kpa, &t);
                CHECK(abs((int)kpa - (int)p.kpa) <= 1, "kpa %u vs %u", kpa, p.kpa);
                CHECK(t == p.temp, "temp");
            }
            if(dec_pulse(&rd, np[i].level, np[i].duration_us)) rgot++;
        }
        CHECK(got == REPEATS, "frame decodificati %d != %u", got, REPEATS);
        CHECK(got == rgot, "decoder diverso dall'originale (%d vs %d)", got, rgot);
    }
}

static void test_overflow_flag(void) {
    uint8_t f[9] = {0x12, 0x34, 0x56, 1, 2, 3, 4, 5, 0};
    f[8] = native_crc8(f, 8);
    NativePulse small[10];
    bool ov = false;
    size_t n = native_build_pulses(f, REPEATS, small, 10, &ov);
    CHECK(ov, "overflow non segnalato");
    CHECK(n == 10, "n=%zu", n);
    /* caso peggiore teorico: il buffer calcolato basta sempre (frame 0x55.. = nessuna fusione) */
    uint8_t alt[9]; memset(alt, 0x55, 9);
    static NativePulse big[NATIVE_MAX_PULSES(REPEATS)];
    ov = true;
    native_build_pulses(alt, REPEATS, big, NATIVE_MAX_PULSES(REPEATS), &ov);
    CHECK(!ov, "NATIVE_MAX_PULSES insufficiente");
}

static void test_decoder_noise(void) {
    NativeDecoder d; native_dec_reset(&d);
    srand(4);
    int frames = 0;
    for(int i = 0; i < 200000; i++) {
        if(native_dec_pulse(&d, rand() & 1, (uint32_t)(rand() % 2000))) frames++;
    }
    CHECK(frames < 5, "troppi falsi frame dal rumore: %d", frames);
}

/* ---- recupero di 1 bit --------------------------------------------------- */
static void flip(uint8_t* f, unsigned bit) { f[bit >> 3] ^= (uint8_t)(0x80U >> (bit & 7U)); }

static void test_recover(void) {
    srand(5);
    /* a) ogni singolo bit, in ogni posizione, si corregge esattamente */
    for(int n = 0; n < 300; n++) {
        NativeFrameParams p = {.id = {(uint8_t)rand(), (uint8_t)rand(), (uint8_t)rand()},
            .flags6 = (uint8_t)(rand() & 0x3F), .b6 = (uint8_t)rand(), .b7 = (uint8_t)rand(),
            .kpa = (uint16_t)(100 + rand() % 400), .temp = (int8_t)(rand() % 80)};
        uint8_t good[9]; native_build_frame(&p, good);
        for(unsigned b = 0; b < 72; b++) {
            uint8_t f[9]; memcpy(f, good, 9); flip(f, b);
            int r = native_frame_correct_1bit(f);
            CHECK(r == (int)b && memcmp(f, good, 9) == 0, "1 bit @%u non corretto (r=%d)", b, r);
        }
        /* b) due bit: il CRC li rileva sempre e NON li scambia per un bit solo */
        for(unsigned b1 = 0; b1 < 72; b1++) for(unsigned b2 = b1 + 1; b2 < 72; b2++) {
            uint8_t f[9]; memcpy(f, good, 9); flip(f, b1); flip(f, b2);
            CHECK(native_frame_correct_1bit(f) == -1, "2 bit (%u,%u) scambiati per 1", b1, b2);
        }
    }

    /* c) Monte Carlo con la guardia (ID noto + pressione/temp vicine alla lettura precedente) */
    static const unsigned weights[] = {1, 2, 3, 4, 5, 6, 8};
    printf("  recupero: bit errati | frame | recuperati giusti | accettati sbagliati | errore max mostrato\n");
    for(size_t wi = 0; wi < sizeof(weights) / sizeof(weights[0]); wi++) {
        unsigned w = weights[wi];
        long total = 0, good_n = 0, wrong_n = 0, wrong_shown = 0;
        int max_err = 0;
        for(int n = 0; n < 200000; n++) {
            NativeFrameParams p = {.id = {0xA1, (uint8_t)(rand() % 4), 0x77},
                .flags6 = 0x14, .b6 = 0x40, .b7 = 0x01,
                .kpa = (uint16_t)(180 + rand() % 120), .temp = (int8_t)(5 + rand() % 40)};
            NativeKnown known[4];
            for(int k = 0; k < 4; k++) {
                known[k] = (NativeKnown){.id = {0xA1, (uint8_t)k, 0x77}, .has_prev = true,
                    .prev_kpa = (uint16_t)(p.kpa + (rand() % 7) - 3), .prev_temp = (int16_t)(p.temp + (rand() % 3) - 1)};
            }
            uint8_t good[9], f[9]; native_build_frame(&p, good); memcpy(f, good, 9);
            unsigned done = 0; uint8_t used[9] = {0};
            while(done < w) { unsigned b = (unsigned)rand() % 72; if(used[b >> 3] & (0x80U >> (b & 7U))) continue; used[b >> 3] |= (uint8_t)(0x80U >> (b & 7U)); flip(f, b); done++; }
            total++;
            size_t which = 0;
            if(native_frame_recover(f, known, 4, &which) >= 0) {
                if(memcmp(f, good, 9) == 0) good_n++;
                else {
                    wrong_n++;
                    uint16_t kg, kt; int16_t tg, tt;
                    native_frame_fields(good, &kg, &tg); native_frame_fields(f, &kt, &tt);
                    int e = abs((int)kt - (int)kg);
                    if(e > max_err) max_err = e;
                    if(e > 1 || tt != tg) wrong_shown++;
                }
            }
        }
        printf("  %17u | %7ld | %17ld | %7ld (%.3f%%) | %d kPa (%ld con valori diversi)\n", w, total, good_n, wrong_n,
               100.0 * (double)wrong_n / (double)total, max_err, wrong_shown);
        if(w == 1) CHECK(good_n == total, "1 bit: tutti devono essere recuperati");
        if(w % 2 == 0) CHECK(good_n == 0 && wrong_n == 0, "peso pari %u: non deve mai essere accettato", w);
        if(w % 2 == 1 && w >= 3) {
            CHECK(wrong_n * 100 < total * 5, "peso %u: oltre il 5%% di frame sbagliati accettati", w);
            CHECK(max_err <= (int)NATIVE_RECOVER_MAX_DKPA * 2, "peso %u: errore mostrato troppo grande (%d)", w, max_err);
        }
    }

    /* d) la prima lettura (nessuna precedente) non si recupera mai; ID estraneo nemmeno */
    NativeFrameParams p = {.id = {1, 2, 3}, .kpa = 230, .temp = 20};
    uint8_t g[9], f[9]; native_build_frame(&p, g); memcpy(f, g, 9); flip(f, 10);
    NativeKnown nk = {.id = {1, 2, 3}, .has_prev = false};
    CHECK(native_frame_recover(f, &nk, 1, NULL) == -1, "senza lettura precedente non si recupera");
    nk.has_prev = true; nk.prev_kpa = 230; nk.prev_temp = 20; nk.id[0] = 9;
    CHECK(native_frame_recover(f, &nk, 1, NULL) == -1, "ID estraneo non si recupera");
    nk.id[0] = 1; nk.prev_kpa = 100; /* troppo lontana */
    CHECK(native_frame_recover(f, &nk, 1, NULL) == -1, "pressione incoerente non si recupera");
    nk.prev_kpa = 230;
    CHECK(native_frame_recover(f, &nk, 1, NULL) == 10 && memcmp(f, g, 9) == 0, "caso valido");
}

int main(void) {
    test_conversions(); test_crc(); test_frame_and_pulses();
    test_roundtrip_decode(); test_overflow_flag(); test_decoder_noise(); test_recover();
    if(g_fail) { printf("%d FALLITI\n", g_fail); return 1; }
    printf("native_codec: tutti i test OK\n");
    return 0;
}
