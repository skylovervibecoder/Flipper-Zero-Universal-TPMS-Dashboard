/* Stub minimale delle API Flipper per un controllo sintattico su PC. Le firme
 * seguono l'SDK reale; non e' un'emulazione. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define UNUSED(x) (void)(x)
#define EXT_PATH(x) "/ext/" x
#define furi_check(x) do { if(!(x)) abort(); } while(0)
#define FURI_LOG_E(tag, ...) printf(__VA_ARGS__)
#define FURI_LOG_I(tag, ...) printf(__VA_ARGS__)
#define FuriWaitForever 0xFFFFFFFFU
typedef enum { FuriStatusOk = 0, FuriStatusError = -1 } FuriStatus;
typedef struct FuriMutex FuriMutex;
typedef enum { FuriMutexTypeNormal, FuriMutexTypeRecursive } FuriMutexType;
FuriMutex* furi_mutex_alloc(FuriMutexType t);
void furi_mutex_free(FuriMutex* m);
FuriStatus furi_mutex_acquire(FuriMutex* m, uint32_t timeout);
FuriStatus furi_mutex_release(FuriMutex* m);
uint32_t furi_get_tick(void);
uint32_t furi_ms_to_ticks(uint32_t ms);
void furi_delay_ms(uint32_t ms);
typedef struct FuriMessageQueue FuriMessageQueue;
FuriMessageQueue* furi_message_queue_alloc(uint32_t n, uint32_t sz);
void furi_message_queue_free(FuriMessageQueue* q);
FuriStatus furi_message_queue_get(FuriMessageQueue* q, void* msg, uint32_t timeout);
FuriStatus furi_message_queue_put(FuriMessageQueue* q, const void* msg, uint32_t timeout);
typedef struct FuriStreamBuffer FuriStreamBuffer;
FuriStreamBuffer* furi_stream_buffer_alloc(size_t size, size_t trigger);
void furi_stream_buffer_free(FuriStreamBuffer* b);
size_t furi_stream_buffer_receive(FuriStreamBuffer* b, void* d, size_t n, uint32_t t);
size_t furi_stream_buffer_send(FuriStreamBuffer* b, const void* d, size_t n, uint32_t t);
bool furi_stream_buffer_reset(FuriStreamBuffer* b);
typedef struct FuriThread FuriThread;
typedef enum { FuriThreadStateStopped, FuriThreadStateRunning } FuriThreadState;
typedef int32_t (*FuriThreadCallback)(void*);
FuriThread* furi_thread_alloc_ex(const char* name, uint32_t stack, FuriThreadCallback cb, void* ctx);
void furi_thread_free(FuriThread* t);
void furi_thread_start(FuriThread* t);
FuriStatus furi_thread_join(FuriThread* t);
FuriThreadState furi_thread_get_state(FuriThread* t);
void* furi_record_open(const char* name);
void furi_record_close(const char* name);
#define RECORD_GUI "gui"
#define RECORD_NOTIFICATION "notification"
#define RECORD_STORAGE "storage"
typedef struct FuriString FuriString;
FuriString* furi_string_alloc(void);
void furi_string_free(FuriString* s);
const char* furi_string_get_cstr(const FuriString* s);
int furi_string_cmp_str(const FuriString* s, const char* c);

/* furi_hal */
typedef struct { int dummy; } GpioPin;
extern const GpioPin gpio_cc1101_g0;
typedef enum { GpioModeInput, GpioModeOutputPushPull } GpioMode;
typedef enum { GpioPullNo } GpioPull;
typedef enum { GpioSpeedLow } GpioSpeed;
void furi_hal_gpio_init(const GpioPin* p, GpioMode m, GpioPull pu, GpioSpeed s);
void furi_hal_gpio_write(const GpioPin* p, bool v);
void furi_hal_subghz_reset(void);
void furi_hal_subghz_idle(void);
void furi_hal_subghz_sleep(void);
void furi_hal_subghz_rx(void);
void furi_hal_subghz_flush_rx(void);
void furi_hal_subghz_load_custom_preset(const uint8_t* p);
uint32_t furi_hal_subghz_set_frequency_and_path(uint32_t f);
bool furi_hal_subghz_is_tx_allowed(uint32_t f);
bool furi_hal_subghz_is_async_tx_complete(void);
void furi_hal_subghz_stop_async_tx(void);
void furi_hal_subghz_stop_async_rx(void);
float furi_hal_subghz_get_rssi(void);
typedef uint32_t LevelDuration;
LevelDuration level_duration_make(bool level, uint32_t duration);
LevelDuration level_duration_reset(void);
bool level_duration_get_level(LevelDuration ld);
uint32_t level_duration_get_duration(LevelDuration ld);
typedef enum { FuriHalSubGhzPresetCustom } FuriHalSubGhzPreset;
typedef struct SubGhzDevice SubGhzDevice;
void subghz_devices_init(void);
void subghz_devices_deinit(void);
const SubGhzDevice* subghz_devices_get_by_name(const char* name);
bool subghz_devices_begin(const SubGhzDevice* d);
void subghz_devices_end(const SubGhzDevice* d);
bool subghz_devices_is_connect(const SubGhzDevice* d);
void subghz_devices_reset(const SubGhzDevice* d);
void subghz_devices_sleep(const SubGhzDevice* d);
void subghz_devices_idle(const SubGhzDevice* d);
void subghz_devices_load_preset(const SubGhzDevice* d, FuriHalSubGhzPreset p, uint8_t* data);
uint32_t subghz_devices_set_frequency(const SubGhzDevice* d, uint32_t f);
const GpioPin* subghz_devices_get_data_gpio(const SubGhzDevice* d);
bool subghz_devices_start_async_tx(const SubGhzDevice* d, void* cb, void* ctx);
bool subghz_devices_is_async_complete_tx(const SubGhzDevice* d);
void subghz_devices_stop_async_tx(const SubGhzDevice* d);
void subghz_devices_flush_rx(const SubGhzDevice* d);
void subghz_devices_start_async_rx(const SubGhzDevice* d, void* cb, void* ctx);
void subghz_devices_stop_async_rx(const SubGhzDevice* d);
float subghz_devices_get_rssi(const SubGhzDevice* d);
bool furi_hal_power_is_otg_enabled(void);
typedef struct Power Power;
#define RECORD_POWER "power"
void power_enable_otg(Power* power, bool enable);
typedef LevelDuration (*FuriHalSubGhzAsyncTxCallback)(void* ctx);
typedef void (*FuriHalSubGhzCaptureCallback)(bool level, uint32_t duration, void* context);
bool furi_hal_subghz_start_async_tx(FuriHalSubGhzAsyncTxCallback cb, void* ctx);
void furi_hal_subghz_start_async_rx(FuriHalSubGhzCaptureCallback cb, void* ctx);
void furi_hal_rfid_pins_reset(void);
void furi_hal_rfid_tim_read_start(float freq, float duty);
void furi_hal_rfid_tim_read_stop(void);

/* gui / input */
typedef struct Canvas Canvas;
typedef struct ViewPort ViewPort;
typedef struct Gui Gui;
typedef enum { ColorWhite, ColorBlack } Color;
typedef enum { FontPrimary, FontSecondary, FontBig, FontBigNumbers } Font;
typedef enum { AlignLeft, AlignRight, AlignTop, AlignBottom, AlignCenter } Align;
typedef enum { GuiLayerFullscreen } GuiLayer;
typedef enum { InputKeyUp, InputKeyDown, InputKeyRight, InputKeyLeft, InputKeyOk, InputKeyBack, InputKeyMAX } InputKey;
typedef enum { InputTypePress, InputTypeRelease, InputTypeShort, InputTypeLong, InputTypeRepeat } InputType;
typedef struct { uint32_t sequence; InputKey key; InputType type; } InputEvent;
void canvas_clear(Canvas* c);
void canvas_set_color(Canvas* c, Color col);
void canvas_set_font(Canvas* c, Font f);
void canvas_draw_str(Canvas* c, int x, int y, const char* s);
void canvas_draw_str_aligned(Canvas* c, int x, int y, Align h, Align v, const char* s);
uint16_t canvas_string_width(Canvas* c, const char* s);
void canvas_draw_frame(Canvas* c, int x, int y, size_t w, size_t h);
void canvas_draw_box(Canvas* c, int x, int y, size_t w, size_t h);
void canvas_draw_line(Canvas* c, int x1, int y1, int x2, int y2);
void canvas_draw_rbox(Canvas* c, int x, int y, size_t w, size_t h, size_t r);
void canvas_draw_rframe(Canvas* c, int x, int y, size_t w, size_t h, size_t r);
ViewPort* view_port_alloc(void);
void view_port_free(ViewPort* v);
void view_port_update(ViewPort* v);
void view_port_draw_callback_set(ViewPort* v, void (*cb)(Canvas*, void*), void* ctx);
void view_port_input_callback_set(ViewPort* v, void (*cb)(InputEvent*, void*), void* ctx);
void gui_add_view_port(Gui* g, ViewPort* v, GuiLayer l);
void gui_remove_view_port(Gui* g, ViewPort* v);

/* notification */
typedef struct NotificationApp NotificationApp;
typedef struct { int d; } NotificationMessage;
typedef const NotificationMessage* NotificationSequence[];
extern const NotificationMessage message_red_255, message_red_0, message_green_255, message_green_0,
    message_blue_255, message_blue_0, message_delay_100;
extern const NotificationSequence sequence_reset_rgb;
void notification_message(NotificationApp* n, const NotificationSequence* s);

/* storage / flipper_format */
typedef struct Storage Storage;
typedef struct File File;
typedef struct { uint8_t flags; uint64_t size; } FileInfo;
typedef enum { FSE_OK = 0, FSE_NOT_EXIST = 1 } FS_Error;
bool file_info_is_dir(const FileInfo* i);
File* storage_file_alloc(Storage* s);
void storage_file_free(File* f);
bool storage_dir_open(File* f, const char* p);
bool storage_dir_close(File* f);
bool storage_dir_read(File* f, FileInfo* i, char* name, uint16_t n);
bool storage_dir_exists(Storage* s, const char* p);
bool storage_common_exists(Storage* s, const char* p);
FS_Error storage_common_rename(Storage* s, const char* a, const char* b);
FS_Error storage_common_copy(Storage* s, const char* a, const char* b);
FS_Error storage_simply_remove(Storage* s, const char* p);
bool storage_simply_mkdir(Storage* s, const char* p);
typedef struct FlipperFormat FlipperFormat;
FlipperFormat* flipper_format_file_alloc(Storage* s);
void flipper_format_free(FlipperFormat* f);
bool flipper_format_file_open_always(FlipperFormat* f, const char* p);
bool flipper_format_file_open_existing(FlipperFormat* f, const char* p);
bool flipper_format_file_close(FlipperFormat* f);
bool flipper_format_rewind(FlipperFormat* f);
bool flipper_format_read_header(FlipperFormat* f, FuriString* t, uint32_t* v);
bool flipper_format_read_string(FlipperFormat* f, const char* k, FuriString* s);
bool flipper_format_read_uint32(FlipperFormat* f, const char* k, uint32_t* d, const uint16_t n);
bool flipper_format_read_int32(FlipperFormat* f, const char* k, int32_t* d, const uint16_t n);
bool flipper_format_read_hex(FlipperFormat* f, const char* k, uint8_t* d, const uint16_t n);
bool flipper_format_write_header_cstr(FlipperFormat* f, const char* t, uint32_t v);
bool flipper_format_write_string_cstr(FlipperFormat* f, const char* k, const char* s);
bool flipper_format_write_uint32(FlipperFormat* f, const char* k, const uint32_t* d, const uint16_t n);
bool flipper_format_write_int32(FlipperFormat* f, const char* k, const int32_t* d, const uint16_t n);
bool flipper_format_write_hex(FlipperFormat* f, const char* k, const uint8_t* d, const uint16_t n);
