/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include "identity.h"
#ifndef FELUCCA_FLASH
#define FELUCCA_FLASH 1
#endif
#ifndef FELUCCA_OTA
#define FELUCCA_OTA 1
#endif
#ifndef FELUCCA_CDC
#define FELUCCA_CDC 0
#endif
#ifndef FELUCCA_UAC
#define FELUCCA_UAC 1
#endif
#ifndef FELUCCA_UART
#define FELUCCA_UART 1
#endif
#ifndef FELUCCA_CPU2
#define FELUCCA_CPU2 1
#endif
#if FELUCCA_OTA && !FELUCCA_FLASH
#error "FELUCCA_OTA needs FELUCCA_FLASH"
#endif
#define FM1_CPU1_USED FELUCCA_CPU2
#ifndef FELUCCA_ID
#define FELUCCA_ID CHORDBOY_ID
#endif
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION CHORDBOY_VERSION
#endif
#define FELUCCA_USB_MAKER_UTF16 CHORDBOY_USB_MAKER_UTF16
#define FELUCCA_USB_PRODUCT_UTF16 CHORDBOY_USB_PRODUCT_UTF16
#ifdef CHORDBOY_HOST
#include "host_hal.h"
#else
#include "device_hal.h"
#endif
#include "../src/core.h"
#include "../src/engines.c"
#include "../src/params.c"
#include "../src/mod.c"
#include "../src/voice.c"
#include "../src/slicer.c"
#include "../src/fx.c"
#include "../src/usb.c"
#if FELUCCA_UART
#include "../src/midi_uart.c"
#endif
#ifndef CHORDBOY_HOST
#include "fm1_flash.h"
#endif
#include "platform.h"
#define CB_PUBLISH() RING_PUBLISH()
#include "input.c"
#include "output.c"
#include "kid_store.c"
#include "kid_songs.c"
#include "speech.c"
#include "app.c"
#include "sound.c"
#include "kid_drums.c"
#include "clock.c"
#ifdef FM1_INPUT_LAT
static uint32_t kb_out_tick;
#endif
#include "../src/audio.c"
#include "../src/panel.c"
static void palette_apply(void) {palette_set(UI_GREY_INDEX);}
#include "display.c"
#ifndef CHORDBOY_HOST
#if FELUCCA_FLASH
#include "fm1_flash.h"
#include "../src/storage_hw.c"
#include "../src/storage.c"
#endif
#if FELUCCA_OTA
#include "backup.c"
#include "speech_upload.c"
#include "../src/ota.c"
#include "update.c"
#endif
#include "../src/master.c"
#include "boot.c"
#endif

#ifndef CB_CUSTOM_STORE
#include "storage_adapter.c"
#endif
