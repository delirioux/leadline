/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* Leadline: the app's half of the contract with fm1-base. */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "LEADLINE"
#define APP_SPLASH_RGB RGB(79, 209, 197)
#define APP_SPLASH                       /* the logo while it starts */
void app_splash(void);
#define APP_BLOCK 256u
#define APP_BLE_AT_BOOT 0                /* the scan starts the radio; no Bluetooth of its own */

/* the store: the settings (theme, sound, brightness), the panel calibration and the radio's address. The Wi-Fi record stays in RAM: no network is ever kept */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u}
#define APP_WIFI_STORE
uint8_t *app_wifi_store(void);
void app_wifi_store_dirty(void);

#define APP_WIFI_BEACON                  /* every Wi-Fi beacon, whole, to app_wifi_beacon */
#define APP_BT_CLASSIC                   /* every classic Bluetooth device that answers, to app_bt_classic */
#define APP_BLE_ALL                      /* .. beacons, requests and connections too, not only what can be connected to */
#define APP_BLE_PEERS                    /* every Bluetooth advertisement heard comes to app_ble_scan_report */

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
