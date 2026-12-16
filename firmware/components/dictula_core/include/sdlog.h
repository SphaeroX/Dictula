/* Stromausfallsicherer Aufnahme-Log auf SD-NAND (Hardware V2). Format: docs/flash-format.md,
 * Version 3; Begründung: docs/research/Task_36-sd-nand-log.md. Gleiche Semantik und Typen wie
 * dlog (Meta, Aufnahme-Info, Fehlercodes), damit Recorder, Sync und Notizen unverändert bleiben. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "dlog.h"

#define SDLOG_BLOCK 512u
#define SDLOG_SEG_BLOCKS 128u
#define SDLOG_RING_BASE 128u /* Blöcke 0/1: Checkpoint A/B, Rest reserviert */
#define SDLOG_DATA_BLOCK0 3u /* 0 Kopf, 1/2 Status A/B */
#define SDLOG_DATA_BLOCKS (SDLOG_SEG_BLOCKS - SDLOG_DATA_BLOCK0) /* 125 */
#define SDLOG_BLOCK_DATA 504u
#define SDLOG_SEG_DATA (SDLOG_DATA_BLOCKS * SDLOG_BLOCK_DATA) /* 63000 */
#define SDLOG_BATCH 8u                                        /* Datenblöcke je Schreibbefehl */
#define SDLOG_HDR_MAGIC 0x33474C44u                           /* "DLG3" */
#define SDLOG_STATUS_MAGIC 0x33534C44u                        /* "DLS3" */
#define SDLOG_CP_MAGIC 0x33434C44u                            /* "DLC3" */
#define SDLOG_VERSION 3u

#define SDLOG_F_CLOSED 0x01u
#define SDLOG_F_SYNCED 0x02u
#define SDLOG_F_DISCARDED 0x04u
#define SDLOG_F_NOTE_END 0x08u

/* Blockgerät (HAL bzw. Simulator). Rückgabe 0 = ok. */
typedef struct {
    int (*read)(void *ctx, uint32_t lba, void *buf, uint32_t nblocks);
    int (*write)(void *ctx, uint32_t lba, const void *buf, uint32_t nblocks);
    void *ctx;
    uint32_t blocks;
} sdlog_dev_t;

typedef struct {
    uint8_t codec;
    uint32_t seg_seq;
    uint32_t rec_id;
    uint16_t chunk_idx;
    uint16_t note_off;
    uint32_t boot_id;
    uint32_t rtc_ms;
    uint32_t unix_est;
    uint8_t time_flags;
} sdlog_hdr_t;

typedef struct {
    uint32_t seg_seq;
    uint32_t counter;
    uint8_t flags;
    uint32_t payload_bytes;
    uint32_t frame_count;
} sdlog_status_t;

typedef struct {
    uint32_t counter;
    uint32_t tail_seq;
    uint32_t next_seq;
    uint32_t next_rec;
    uint32_t nseg;
} sdlog_cp_t;

/* Blöcke kodieren/prüfen (512 B). get_* liefern false bei falscher Magic/Version/CRC. */
void sdlog_put_header(uint8_t blk[SDLOG_BLOCK], const sdlog_hdr_t *h);
bool sdlog_get_header(const uint8_t blk[SDLOG_BLOCK], sdlog_hdr_t *h);
void sdlog_put_status(uint8_t blk[SDLOG_BLOCK], const sdlog_status_t *s);
bool sdlog_get_status(const uint8_t blk[SDLOG_BLOCK], sdlog_status_t *s);
void sdlog_put_cp(uint8_t blk[SDLOG_BLOCK], const sdlog_cp_t *c);
bool sdlog_get_cp(const uint8_t blk[SDLOG_BLOCK], sdlog_cp_t *c);
/* Trailer setzen: Daten stehen schon in blk[0..fill), der Rest bis 504 wird genullt. */
void sdlog_seal_data(uint8_t blk[SDLOG_BLOCK], uint32_t seg_seq, uint16_t index, uint16_t fill);
/* Datenblock prüfen; fill = belegte Bytes. */
bool sdlog_check_data(const uint8_t blk[SDLOG_BLOCK], uint32_t seg_seq, uint16_t index,
                      uint16_t *fill);

/* RAM-Index: eine Zeile je Aufnahme ab dem Ringende (nicht erledigte und jüngere). */
typedef struct {
    uint32_t rec_id;
    uint32_t first_seq;
    uint32_t last_seq;
    uint32_t bytes;
    uint32_t frames;
    uint16_t chunks;
    uint16_t note_off;
    uint8_t flags; /* SDLOG_F_*; closed = Aufnahme beendet */
} sdlog_rec_t;

typedef struct {
    sdlog_dev_t dev;
    sdlog_rec_t *recs;
    uint32_t max_recs;
    uint32_t nrecs;
    uint32_t nseg;
    uint32_t tail_seq;
    uint32_t next_seq;
    uint32_t next_rec;
    uint32_t cp_counter;
    uint32_t cp_tail; /* tail_seq im zuletzt geschriebenen Checkpoint */
    bool index_full;  /* beim Start passten nicht alle Aufnahmen in den Index: nur lesen */
    /* laufende Aufnahme */
    bool rec_open;
    bool seg_open;
    uint32_t cur_rec;
    dlog_meta_t cur_meta;
    uint16_t cur_chunk;
    uint32_t cur_seq;
    uint32_t cur_bytes;
    uint32_t cur_frames;
    uint32_t blk_next; /* Index des nächsten Datenblocks im Segment */
    uint32_t batch_n;  /* volle Blöcke im Schubpuffer */
    uint32_t blk_fill; /* Bytes im angefangenen Block */
    /* Lesecache */
    uint32_t rd_rec;
    uint32_t rd_seq;
    uint32_t rd_start;
    uint32_t rd_len;
    /* 4-Byte-ausgerichtet: DMA des SD-Treibers ohne Umkopieren */
    _Alignas(4) uint8_t batch[SDLOG_BATCH * SDLOG_BLOCK];
    _Alignas(4) uint8_t blk[3u * SDLOG_BLOCK];
} sdlog_t;

/* Checkpoint lesen, Segmente ab dem Ringende lesen, unterbrochene Segmente reparieren. recs:
 * max_recs Einträge vom Aufrufer. */
int sdlog_mount(sdlog_t *d, const sdlog_dev_t *dev, sdlog_rec_t *recs, uint32_t max_recs);
/* rec_id nie unter next_rec fallen lassen (NVS). next_seq wird ignoriert (Position = seq). */
void sdlog_set_id_floor(sdlog_t *d, uint32_t next_rec, uint32_t next_seq);

int sdlog_rec_begin(sdlog_t *d, const dlog_meta_t *meta, uint32_t *rec_id);
int sdlog_rec_append(sdlog_t *d, const uint8_t *frame, uint16_t len, uint32_t rtc_ms);
int sdlog_rec_end(sdlog_t *d);

uint32_t sdlog_rec_count(const sdlog_t *d);
int sdlog_rec_next(sdlog_t *d, uint32_t after, dlog_rec_info_t *info);
int sdlog_rec_find(sdlog_t *d, uint32_t rec_id, dlog_rec_info_t *info);
int sdlog_read(sdlog_t *d, uint32_t rec_id, uint32_t offset, uint8_t *buf, uint32_t n,
               uint32_t *got);

int sdlog_mark_synced(sdlog_t *d, uint32_t rec_id);
int sdlog_mark_discarded(sdlog_t *d, uint32_t rec_id);
int sdlog_mark_note_end(sdlog_t *d, uint32_t rec_id);
int sdlog_close_dangling_notes(sdlog_t *d);

/* Kein Löschen nötig; für die gemeinsame Schnittstelle mit dlog. Rückgabe 0. */
int sdlog_maintain(sdlog_t *d, uint32_t max_erases);
/* total = Segmente, used = belegt ab Ringende, erased = frei, free/bad = 0. */
void sdlog_stats(const sdlog_t *d, dlog_stats_t *st);
