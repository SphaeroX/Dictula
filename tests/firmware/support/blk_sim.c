#include "blk_sim.h"

#include <stdlib.h>
#include <string.h>

void blk_sim_init(blk_sim_t *s, uint32_t blocks)
{
    memset(s, 0, sizeof *s);
    s->blocks = blocks;
    s->mem = calloc(blocks, SDLOG_BLOCK); /* frische Karte: Nullen */
}

void blk_sim_free(blk_sim_t *s)
{
    free(s->mem);
    s->mem = NULL;
}

void blk_sim_cut_after(blk_sim_t *s, uint32_t n, blk_torn_t torn)
{
    s->cut_at = s->writes + n;
    s->torn = torn;
}

void blk_sim_power_on(blk_sim_t *s)
{
    s->dead = false;
    s->cut_at = 0;
}

static int sim_read(void *ctx, uint32_t lba, void *buf, uint32_t n)
{
    blk_sim_t *s = ctx;
    if (s->dead || s->fail_reads || lba + n > s->blocks) {
        return -1;
    }
    s->reads++;
    memcpy(buf, s->mem + (size_t)lba * SDLOG_BLOCK, (size_t)n * SDLOG_BLOCK);
    return 0;
}

static int sim_write(void *ctx, uint32_t lba, const void *buf, uint32_t n)
{
    blk_sim_t *s = ctx;
    if (s->dead || lba + n > s->blocks) {
        return -1;
    }
    const uint8_t *src = buf;
    for (uint32_t i = 0; i < n; i++) {
        uint8_t *dst = s->mem + (size_t)(lba + i) * SDLOG_BLOCK;
        s->writes++;
        if (s->cut_at != 0 && s->writes == s->cut_at) {
            if (s->torn == BLK_TORN_NEW) {
                memcpy(dst, src + (size_t)i * SDLOG_BLOCK, SDLOG_BLOCK);
            } else if (s->torn == BLK_TORN_GARBAGE) {
                memcpy(dst, src + (size_t)i * SDLOG_BLOCK, SDLOG_BLOCK / 2);
                for (uint32_t k = SDLOG_BLOCK / 2; k < SDLOG_BLOCK; k++) {
                    dst[k] = (uint8_t)(dst[k] ^ 0x5Au ^ k);
                }
            }
            s->dead = true;
            return -1;
        }
        memcpy(dst, src + (size_t)i * SDLOG_BLOCK, SDLOG_BLOCK);
    }
    return 0;
}

sdlog_dev_t blk_sim_dev(blk_sim_t *s)
{
    return (sdlog_dev_t){.read = sim_read, .write = sim_write, .ctx = s, .blocks = s->blocks};
}
