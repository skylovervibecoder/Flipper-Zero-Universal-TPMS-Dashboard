/*
 * radio_device - vedi radio_device.h
 */
#include "radio_device.h"

#include <furi.h>
#include <furi_hal.h>
#include <lib/subghz/devices/cc1101_int/cc1101_int_interconnect.h>
#include <power/power_service/power.h>

#define RADIO_TAG      "UtdRadio"
#define RADIO_EXT_NAME "cc1101_ext" /* driver esterno del firmware */
#define OTG_SETTLE_MS  100U

static RadioMode g_mode = RadioModeAuto;
static const SubGhzDevice* g_external = NULL; /* non NULL mentre il modulo e' in uso */
static bool g_otg_ours = false; /* 5 V accesi da noi: da spegnere al rilascio */
static bool g_missing = false;
static int8_t g_last_external = -1; /* -1 = radio non ancora usata */

static void otg_set(bool enable) {
    Power* power = furi_record_open(RECORD_POWER);
    power_enable_otg(power, enable);
    furi_record_close(RECORD_POWER);
}

static void otg_on(void) {
    if(furi_hal_power_is_otg_enabled()) return; /* gia' accesi da altri: non toccarli */
    otg_set(true);
    g_otg_ours = true;
    furi_delay_ms(OTG_SETTLE_MS);
}

static void otg_off(void) {
    if(!g_otg_ours) return;
    otg_set(false);
    g_otg_ours = false;
}

static const SubGhzDevice* external_open(void) {
    otg_on();
    const SubGhzDevice* device = subghz_devices_get_by_name(RADIO_EXT_NAME);
    if(device && subghz_devices_is_connect(device)) {
        if(subghz_devices_begin(device)) return device;
        subghz_devices_end(device); /* begin fallito: il driver va comunque liberato */
    }
    otg_off();
    return NULL;
}

void radio_device_init(void) {
    subghz_devices_init();
}

void radio_device_deinit(void) {
    radio_device_release(g_external);
    subghz_devices_deinit();
}

void radio_device_set_mode(RadioMode mode) {
    g_mode = (mode < RadioModeCount) ? mode : RadioModeAuto;
    g_last_external = -1;
}

RadioMode radio_device_get_mode(void) {
    return g_mode;
}

const char* radio_device_label(void) {
    if(g_mode == RadioModeInternal) return "INT";
    if(g_mode == RadioModeExternal) return "EXT";
    if(g_last_external < 0) return "AUTO";
    return g_last_external ? "AUTO (EXT)" : "AUTO (INT)";
}

bool radio_device_missing(void) {
    return g_missing;
}

const SubGhzDevice* radio_device_acquire(void) {
    g_missing = false;
    if(g_mode != RadioModeInternal) {
        g_external = external_open();
        if(g_external) {
            g_last_external = 1;
            return g_external;
        }
        FURI_LOG_I(RADIO_TAG, "external CC1101 not found");
        if(g_mode == RadioModeExternal) {
            g_missing = true;
            return NULL;
        }
    }
    g_last_external = 0;
    return subghz_devices_get_by_name(SUBGHZ_DEVICE_CC1101_INT_NAME);
}

void radio_device_release(const SubGhzDevice* device) {
    if(!device || device != g_external) return; /* l'interno non va chiuso */
    subghz_devices_end(device);
    g_external = NULL;
    otg_off();
}
