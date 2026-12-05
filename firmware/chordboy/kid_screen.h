#ifndef CHORDBOY_KID_SCREEN_H
#define CHORDBOY_KID_SCREEN_H
#include <stdint.h>
typedef enum { CB_KID_SONGS, CB_KID_LETTERS, CB_KID_NUMBERS, CB_KID_PIANO, CB_KID_CARDS } cb_kid_card_t;
#define CB_KID_SOUNDS 17u
#define CB_KID_GLYPH_NONE 255u
typedef struct {
    uint8_t card, card_splash, sound, playing;      /* playing: song running */
    uint8_t key;                                    /* last pad, 255 none */
    char glyph[3];                                  /* "A", "25", "F#", "" */
    uint8_t glyph_color;                            /* pitch class 0..11, CB_KID_GLYPH_NONE = white */
    uint8_t dots_total, dots_lit;                   /* NUMBERS 0..25 */
    uint8_t letter;                                 /* alphabet strip 0..25, 255 none */
    uint8_t beat, progress;                         /* beat counter (wraps), 0..255 */
    uint8_t speed, speed_toast, voice_ok;           /* speed percent/10 (5..15) */
    uint32_t piano_keys;                            /* PIANO: held pads */
    char title[24], sound_name[12];
} cb_kid_screen_t;
#endif
