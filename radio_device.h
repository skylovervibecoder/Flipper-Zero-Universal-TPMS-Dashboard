/*
 * radio_device - scelta del CC1101: interno o modulo esterno sui GPIO.
 *
 * La radio si prende con radio_device_acquire() subito prima di RX/TX e si
 * restituisce con radio_device_release(): i 5 V del modulo esterno restano
 * accesi solo nel frattempo.
 */
#pragma once

#include <lib/subghz/devices/devices.h>

typedef enum {
    RadioModeAuto, /* esterno se risponde, altrimenti interno */
    RadioModeInternal,
    RadioModeExternal, /* solo esterno: se manca e' un errore */
    RadioModeCount,
} RadioMode;

void radio_device_init(void);
void radio_device_deinit(void);

void radio_device_set_mode(RadioMode mode);
RadioMode radio_device_get_mode(void);
/* "AUTO", "INT", "EXT"; in AUTO indica anche l'ultima radio usata */
const char* radio_device_label(void);

/* NULL solo in EXT quando il modulo non risponde. */
const SubGhzDevice* radio_device_acquire(void);
void radio_device_release(const SubGhzDevice* device);
/* true se l'ultimo acquire e' fallito perche' manca il modulo esterno */
bool radio_device_missing(void);
