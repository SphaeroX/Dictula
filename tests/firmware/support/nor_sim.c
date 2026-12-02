#include "nor_sim.h"

#include <stdlib.h>
#include <string.h>

static uint32_t rnd(nor_sim_t *s)
{
    s->rng ^= s->rng << 13;
    s->rng ^= s->rng >> 17;
    s->rng ^= s->rng << 5;
    return s->rng;
}

void nor_sim_init(nor_sim_t *s, uint32_t sectors, uint32_t seed)
{
    memset(s, 0, sizeof *s);
    s->sectors = sectors;
    s->mem = malloc((size_t)sectors * NOR_SIM_SECTOR);
    s->erase_count = calloc(sectors, sizeof(uint32_t));
    /* Fabrikneuer Chip: gelöscht, aber ohne erase_ok-Marker. */
    memset(s->mem, 0xFF, (size_t)sectors * NOR_SIM_SECTOR);
    s->rng = seed ? seed : 0x12345678u;
}

void nor_sim_free(nor_sim_t *s)
{
    free(s->mem);
    free(s->erase_count);
    s->mem = NULL;
}

void nor_sim_cut_after(nor_sim_t *s, uint32_t n)
{
    s->cut_at = s->ops + n;
}

void nor_sim_power_on(nor_sim_t *s)
{
    s->dead = false;
    s->cut_at = 0;
}

/* true, wenn diese Operation die Ausfall-Operation ist */
static bool tick(nor_sim_t *s)
{
    s->ops++;
    return s->cut_at != 0 && s->ops == s->cut_at;
}

static int sim_read(void *ctx, uint32_t addr, void *buf, size_t n)
{
    nor_sim_t *s = ctx;
    if (s->dead || addr + n > s->sectors * NOR_SIM_SECTOR) {
        return -1;
    }
    memcpy(buf, s->mem + addr, n);
    return 0;
}

static int sim_program(void *ctx, uint32_t addr, const void *buf, size_t n)
{
    nor_sim_t *s = ctx;
    if (s->dead || addr + n > s->sectors * NOR_SIM_SECTOR) {
        return -1;
    }
    /* Ein Program-Befehl darf keine Page-Grenze überschreiten (wie beim echten Chip). */
    if (n == 0 || (addr / NOR_SIM_PAGE) != ((addr + (uint32_t)n - 1) / NOR_SIM_PAGE)) {
        return -2;
    }
    const uint8_t *src = buf;
    size_t full = n;
    bool cut = tick(s);
    if (cut) {
        full = rnd(s) % (n + 1);
    }
    for (size_t i = 0; i < full; i++) {
        s->mem[addr + i] &= src[i];
    }
    if (cut) {
        if (full < n) {
            /* halb programmiertes Byte: nur ein Teil der Null-Bits ist angekommen */
            s->mem[addr + full] &= (uint8_t)(src[full] | (rnd(s) & 0xFFu));
        }
        s->dead = true;
        return -1;
    }
    s->programs++;
    return 0;
}

static int sim_erase(void *ctx, uint32_t addr)
{
    nor_sim_t *s = ctx;
    if (s->dead || addr % NOR_SIM_SECTOR || addr >= s->sectors * NOR_SIM_SECTOR) {
        return -1;
    }
    uint8_t *p = s->mem + addr;
    if (tick(s)) {
        switch (rnd(s) % 3) {
        case 0: /* Vorprogrammier-Phase: Bits gehen Richtung 0 */
            for (uint32_t i = 0; i < NOR_SIM_SECTOR; i++) {
                p[i] &= (uint8_t)rnd(s);
            }
            break;
        case 1: /* Löschphase: Bits gehen teilweise Richtung 1 */
            for (uint32_t i = 0; i < NOR_SIM_SECTOR; i++) {
                p[i] |= (uint8_t)rnd(s);
            }
            break;
        default: /* liest komplett 0xFF, ist aber nicht fertig gelöscht */
            memset(p, 0xFF, NOR_SIM_SECTOR);
            break;
        }
        s->dead = true;
        return -1;
    }
    memset(p, 0xFF, NOR_SIM_SECTOR);
    s->erases++;
    s->erase_count[addr / NOR_SIM_SECTOR]++;
    return 0;
}

dlog_flash_t nor_sim_flash(nor_sim_t *s)
{
    dlog_flash_t f = {
        .read = sim_read,
        .program = sim_program,
        .erase = sim_erase,
        .ctx = s,
        .sectors = s->sectors,
    };
    return f;
}
