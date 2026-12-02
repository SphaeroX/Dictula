/* NOR-Flash-Simulator für Host-Tests: Programmieren nur 1 -> 0, Erase setzt 4 KB auf 0xFF,
 * Stromausfall nach N Operationen mit halb programmierten Bytes bzw. halb gelöschten Sektoren. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "dlog.h"

#define NOR_SIM_SECTOR 4096u
#define NOR_SIM_PAGE 256u

typedef struct {
    uint8_t *mem;
    uint32_t sectors;
    uint32_t ops;          /* gezählte Program-/Erase-Operationen */
    uint32_t cut_at;       /* 0 = kein Ausfall geplant, sonst Ausfall bei Operation Nr. cut_at */
    bool dead;             /* nach dem Ausfall schlagen alle Operationen fehl */
    uint32_t rng;          /* deterministischer Zufall */
    uint32_t erases;       /* Statistik */
    uint32_t programs;     /* Statistik */
    uint32_t *erase_count; /* pro Sektor */
} nor_sim_t;

void nor_sim_init(nor_sim_t *s, uint32_t sectors, uint32_t seed);
void nor_sim_free(nor_sim_t *s);
/* Ausfall bei der n-ten folgenden Program-/Erase-Operation (1 = die nächste). */
void nor_sim_cut_after(nor_sim_t *s, uint32_t n);
/* Strom wieder an: Operationen funktionieren wieder, Speicherinhalt bleibt. */
void nor_sim_power_on(nor_sim_t *s);
dlog_flash_t nor_sim_flash(nor_sim_t *s);
