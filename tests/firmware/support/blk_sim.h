/* SD-Blockgerät-Simulator für Host-Tests (Format 3): 512-B-Blöcke, beliebig überschreibbar.
 * Stromausfall beim n-ten geschriebenen Block: dieser Block ist danach alt, neu oder Müll
 * (je nach Modus), alle späteren Schreib- und Lesezugriffe schlagen fehl bis power_on. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "sdlog.h"

typedef enum {
    BLK_TORN_OLD = 0, /* abgerissener Block behält den alten Inhalt */
    BLK_TORN_NEW,     /* abgerissener Block ist vollständig geschrieben */
    BLK_TORN_GARBAGE, /* halb neu, halb Müll */
} blk_torn_t;

typedef struct {
    uint8_t *mem;
    uint32_t blocks;
    uint32_t writes; /* geschriebene Blöcke */
    uint32_t reads;  /* Lesebefehle */
    uint32_t cut_at; /* 0 = kein Ausfall, sonst Ausfall beim Block Nr. cut_at */
    blk_torn_t torn;
    bool dead;
    bool fail_reads; /* Lesefehler simulieren */
} blk_sim_t;

void blk_sim_init(blk_sim_t *s, uint32_t blocks);
void blk_sim_free(blk_sim_t *s);
/* Ausfall beim n-ten folgenden geschriebenen Block (1 = der nächste). */
void blk_sim_cut_after(blk_sim_t *s, uint32_t n, blk_torn_t torn);
void blk_sim_power_on(blk_sim_t *s);
sdlog_dev_t blk_sim_dev(blk_sim_t *s);
