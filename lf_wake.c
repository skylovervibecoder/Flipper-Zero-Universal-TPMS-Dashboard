/* lf_wake - vedi lf_wake.h */
#include "lf_wake.h"

#include <furi.h>
#include <furi_hal.h>

bool lf_wake_pulse(uint32_t burst_ms, LfWakeAbort should_abort, void* ctx) {
    /* il lettore RFID e il CC1101 usano timer e pin diversi: l'RX sub-GHz puo'
     * restare attivo durante l'impulso */
    /* nelle versioni recenti dell'SDK e' tim_read_start a configurare il pin della portante */
    furi_hal_rfid_tim_read_start(LF_WAKE_FREQ_HZ, 0.5f);

    bool complete = true;
    uint32_t elapsed = 0;
    while(elapsed < burst_ms) {
        if(should_abort && should_abort(ctx)) {
            complete = false;
            break;
        }
        furi_delay_ms(LF_WAKE_STEP_MS);
        elapsed += LF_WAKE_STEP_MS;
    }

    furi_hal_rfid_tim_read_stop();
    furi_hal_rfid_pins_reset();
    return complete;
}
