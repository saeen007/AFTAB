#pragma once
#define AFTAB_VERSION "1.8.0"                 /* release.sh sets it */
#define APP_BATTERY_RAW
#include <stdint.h>
#include "plat.h"
#define APP_NAME "AFTAB"
#define APP_SPLASH_RGB RGB(255, 150, 40)
#define APP_BLOCK 256u
#if defined FM1B_MIRROR && FM1B_MIRROR          /* the private Studio build (FM1B_MIRROR=1): the screen mirrored over USB */
#define MR_SEGW 60u                       /* its change detection: 60-pixel segments (3.8 KB of pool less) */
#define APP_REDRAW                       /* it lost a part: draw the page again */
#define AF_POOL_SAVE PLAT_POOL            /* the preset banks go to the pool: main RAM is full with the mirror */
#define AF_RAM_KEEP                       /* and the reverb pre-delay stays in main RAM */
#else
#define AF_POOL_SAVE
#endif
#define APP_BTDEV                        /* Bluetooth MIDI devices (lib/btdev.h) */
#define APP_BLE_AT_BOOT (!aftab_ble_off())   /* Bluetooth at power-on: as it was left in Settings */
int aftab_ble_off(void);
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_P1, OBJ_P2, OBJ_P3, OBJ_SEQ, OBJ_SEQ2, OBJ_FM, OBJ_SQA1, OBJ_SQB0, OBJ_SQB1, OBJ_SQC0, OBJ_SQC1, OBJ_CFG, OBJ_PH0, OBJ_PH1, OBJ_PH2, OBJ_PH3, OBJ_BASS, OBJ_SONG, OBJ_SONG1, OBJ_SONG2, OBJ_SONG3, OBJ_SONG4, OBJ_SONG5, OBJ_SONG6, OBJ_SONG7, OBJ_SONG8, OBJ_SONG9, OBJ_SONG10, OBJ_SONG11, OBJ_SONG12, OBJ_SONG13, OBJ_SONG14, OBJ_SONG15, OBJ_SONGU, OBJ_NOBJ };   /* P1..P3: preset banks 2..4; PH0..PH3: the second half of each bank */
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u, 0xDA000u, 0xD8000u, 0xD6000u, 0xD4000u, 0xD2000u, 0xD0000u, 0xCE000u, 0xCC000u, 0xCA000u, 0xC8000u, 0xC6000u, 0xC4000u, 0xC2000u, 0xC0000u, 0xBE000u, 0xBC000u, 0xBA000u, 0xB8000u, 0xB6000u, 0xB4000u, 0xB2000u, 0xB0000u, 0xAE000u, 0xAC000u, 0xAA000u, 0xA8000u, 0xA6000u, 0xA4000u, 0xA2000u, 0xA0000u, 0x9E000u, 0x9C000u, 0x9A000u, 0x98000u}
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
void app_redraw(void);                /* the screen mirror lost a part: draw the page again (APP_REDRAW) */
