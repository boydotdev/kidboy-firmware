/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_IDENTITY_H
#define CHORDBOY_IDENTITY_H
/* Kidboy product identity (docs/IDENTITY.md). The macro prefix is inherited:
 * tools/build.py reads CHORDBOY_*. FM-1_938 stays so the Felucca loader
 * handshake and tools/fm1_install.py accept the package; the brand differs. */
#define CHORDBOY_ID "FM-1_938"
#define CHORDBOY_VERSION "KIDBOY 0.1"
#define CHORDBOY_USB_MAKER "Kidboy"
#define CHORDBOY_USB_PRODUCT "KIDBOY FM-1"
#define CHORDBOY_PACKAGE "kidboy.fwsc"
#define CHORDBOY_USB_MAKER_UTF16 {14, 3, 'K', 0, 'i', 0, 'd', 0, 'b', 0, 'o', 0, 'y', 0}
#define CHORDBOY_USB_PRODUCT_UTF16 {24, 3, 'K', 0, 'I', 0, 'D', 0, 'B', 0, 'O', 0, 'Y', 0, ' ', 0, 'F', 0, 'M', 0, '-', 0, '1', 0}
#endif
