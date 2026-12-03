#include "ota_fsm.h"

#include <string.h>

#include "proto.h"

void ota_fsm_init(ota_fsm_t *o)
{
    memset(o, 0, sizeof *o);
}

uint8_t ota_begin(ota_fsm_t *o, uint32_t size, const uint8_t sha[32], uint32_t max_size,
                  uint32_t *offset, bool *need_erase)
{
    if (size == 0 || size > max_size) {
        return PROTO_ST_BAD_ARG;
    }
    if (o->state == OTA_RECEIVING && o->size == size && memcmp(o->sha, sha, 32) == 0) {
        *offset = o->written;
        *need_erase = false;
        return PROTO_ST_OK;
    }
    o->state = OTA_RECEIVING;
    o->size = size;
    o->written = 0;
    memcpy(o->sha, sha, 32);
    *offset = 0;
    *need_erase = true;
    return PROTO_ST_OK;
}

uint8_t ota_data_check(const ota_fsm_t *o, uint32_t offset, uint32_t len, uint32_t *next)
{
    *next = o->state == OTA_RECEIVING ? o->written : 0;
    if (o->state != OTA_RECEIVING || offset != o->written || len == 0 ||
        len > o->size - o->written) {
        return PROTO_ST_BAD_ARG;
    }
    return PROTO_ST_OK;
}

void ota_data_done(ota_fsm_t *o, uint32_t len)
{
    o->written += len;
}

uint8_t ota_end_check(ota_fsm_t *o, const uint8_t sha_actual[32])
{
    if (o->state != OTA_RECEIVING || o->written != o->size) {
        return PROTO_ST_BAD_ARG;
    }
    if (memcmp(o->sha, sha_actual, 32) != 0) {
        o->state = OTA_IDLE;
        return PROTO_ST_CRC_MISMATCH;
    }
    o->state = OTA_DONE;
    return PROTO_ST_OK;
}

void ota_abort(ota_fsm_t *o)
{
    ota_fsm_init(o);
}
