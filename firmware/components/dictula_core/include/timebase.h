/* Zeitbasis ohne Echtzeituhr: Zeitpunkte sind (boot_id, rtc_ms); SET_TIME legt Anker an,
 * daraus wird Unix-Zeit mit linearer Drift-Korrektur geschätzt (docs/protocol.md, Zeitbasis). */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TB_MAX_ANCHORS 8
#define TB_BLOB_SIZE (4 + TB_MAX_ANCHORS * 16 + 4)
#define TB_SYNC_WINDOW_MS (24u * 3600u * 1000u)

enum { TB_UNKNOWN = 0, TB_ESTIMATED = 1, TB_SYNCED = 2 };

typedef struct {
    uint32_t boot_id;
    uint32_t rtc_ms;
    uint64_t unix_ms;
} tb_anchor_t;

typedef struct {
    tb_anchor_t a[TB_MAX_ANCHORS]; /* älteste zuerst */
    uint8_t n;
} timebase_t;

void tb_init(timebase_t *tb);
void tb_add_anchor(timebase_t *tb, uint32_t boot_id, uint32_t rtc_ms, uint64_t unix_ms);
/* Unix-Zeit (ms) für einen Gerätezeitpunkt; Rückgabe TB_UNKNOWN/ESTIMATED/SYNCED. */
uint8_t tb_estimate(const timebase_t *tb, uint32_t boot_id, uint32_t rtc_ms, uint64_t *unix_ms);
/* Zustand der Uhr in der angegebenen Boot-Sitzung. */
uint8_t tb_state(const timebase_t *tb, uint32_t boot_id);
void tb_save(const timebase_t *tb, uint8_t out[TB_BLOB_SIZE]);
bool tb_load(timebase_t *tb, const uint8_t *in, size_t len);
