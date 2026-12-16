/* PDM-Dezimierer für Hardware V2 (Task_35): zwei Mikrofone roh an einer Datenleitung
 * (ESP32-C6, I2S-PDM-RX im Rohmodus, 16 Bit je Slot) -> 16 kHz Stereo im Format von
 * audio_dsp_process (int32, 24 Bit linksbündig). Zwei FIR-Stufen: 8-Bit-Nachschlagetabellen
 * auf dem Bitstrom bis 48 kHz, dann ÷3. Entwurf: docs/research/Task_35-pdm-dezimierung.md. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PDM_OUT_RATE_HZ 16000u
#define PDM_MAX_BYTES 32u /* Stufe 1: 256 Taps */
#define PDM_H2_TAPS 96u

typedef enum {
    PDM_CLK_768K = 0, /* Low-Power-Modus der IM73D122, Standard */
    PDM_CLK_1536K = 1,
} pdm_clk_t;

typedef struct {
    uint8_t win[2 * PDM_MAX_BYTES]; /* Bytefenster, doppelt geschrieben (zusammenhängend) */
    uint8_t pos;                    /* nächste Schreibstelle 0 … nbytes-1 */
    uint8_t words;                  /* Wörter seit dem letzten Stufe-1-Ausgang */
    int32_t ring[2 * PDM_H2_TAPS];  /* Stufe-2-Verlauf, doppelt geschrieben */
    uint8_t rpos;
    uint8_t phase; /* Stufe-1-Ausgänge seit dem letzten Stufe-2-Ausgang */
} pdm_chan_t;

typedef struct {
    pdm_chan_t ch[2];
    uint8_t next_ch; /* Kanal des nächsten Eingangsworts */
    uint8_t nbytes;  /* Fensterlänge Stufe 1 in Bytes (16 bzw. 32) */
    uint8_t words_per_out;
    bool lsb_first;
    int32_t pend[2]; /* Stufe-1-Ergebnis von Kanal 0, bis Kanal 1 seins hat */
} pdm_decim_t;

/* Baut die Nachschlagetabelle für `clk` (eine Tabelle im Modul: alle Instanzen teilen
 * denselben Takt). lsb_first: ältestes Bit im LSB des Worts (Bring-up, Task_37). */
void pdm_decim_init(pdm_decim_t *d, pdm_clk_t clk, bool lsb_first);

/* words: Rohwörter abwechselnd Kanal 0/1 (beliebige Blockgrenzen). Schreibt höchstens
 * max_frames Stereo-Frames nach lr (L, R, L, R …) und gibt ihre Zahl zurück. Eingänge, die
 * keinen Platz mehr fänden, laufen trotzdem durch den Zustand; ihre Ausgänge entfallen. */
size_t pdm_decim_process(pdm_decim_t *d, const uint16_t *words, size_t n, int32_t *lr,
                         size_t max_frames);
