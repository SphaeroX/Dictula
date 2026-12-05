/* Stromausfallsicherer Aufnahme-Log-Ring auf NOR-Flash. Format: docs/flash-format.md. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DLOG_SECTOR_SIZE 4096u
#define DLOG_PAGE_SIZE 256u
#define DLOG_HDR_SIZE 64u
#define DLOG_TRAILER_SIZE 8u
#define DLOG_PAGE_DATA (DLOG_PAGE_SIZE - DLOG_TRAILER_SIZE)       /* 248 */
#define DLOG_PAGE0_DATA (DLOG_PAGE_DATA - DLOG_HDR_SIZE)          /* 184 */
#define DLOG_SECTOR_DATA (DLOG_PAGE0_DATA + 15u * DLOG_PAGE_DATA) /* 3904 */
#define DLOG_MAX_FRAME 1024u
#define DLOG_MAGIC 0x31474C44u
#define DLOG_VERSION 2u /* 2 = Notiz-Felder (Task_26); Version 1 wird weiter gelesen */
#define DLOG_NOTE_OFF_NONE 0xFFFFu
#define DLOG_POOL_TARGET 64u

typedef enum {
    DLOG_OK = 0,
    DLOG_ERR_IO = -1,
    DLOG_ERR_FULL = -2,
    DLOG_ERR_STATE = -3,
    DLOG_ERR_ARG = -4,
    DLOG_ERR_NOT_FOUND = -5,
    DLOG_ERR_CRC = -6,
} dlog_err_t;

typedef enum {
    DLOG_S_DIRTY = 0, /* vor Benutzung löschen */
    DLOG_S_ERASED,    /* Pool */
    DLOG_S_OPEN,
    DLOG_S_CLOSED,
    DLOG_S_SYNCED,
    DLOG_S_DISCARDED,
    DLOG_S_BAD, /* Löschen schlug wiederholt fehl, wird ignoriert */
} dlog_sector_state_t;

/* Flash-Zugriff (HAL bzw. Simulator). Rückgabe 0 = ok. program() überschreitet nie eine Page. */
typedef struct {
    int (*read)(void *ctx, uint32_t addr, void *buf, size_t n);
    int (*program)(void *ctx, uint32_t addr, const void *buf, size_t n);
    int (*erase)(void *ctx, uint32_t addr); /* ein 4-KB-Sektor */
    void *ctx;
    uint32_t sectors;
} dlog_flash_t;

/* RAM-Index-Eintrag, 8 Byte (4096 Sektoren = 32 KB): Bitfelder, weil der C3 ohne PSRAM für
 * BLE jedes KB braucht. Grenzen: rec_id < 2^21, chunk < 4096, bytes <= 3904 (< 4096),
 * frames <= 3904/3 (< 2048). */
typedef struct {
    uint32_t rec_id : 21;
    uint32_t frames : 11;
    uint32_t chunk : 12;
    uint32_t bytes : 12;
    uint32_t state : 3;
    uint32_t pad : 5;
} dlog_sector_t;

#define DLOG_MAX_REC_ID ((1u << 21) - 1u)

typedef struct {
    uint8_t codec;
    uint8_t time_flags;
    uint32_t boot_id;
    uint32_t rtc_ms;
    uint32_t unix_est;
    uint32_t note_id; /* beim Schreiben: 0 = neue Notiz, sonst rec_id ihres ersten Segments */
} dlog_meta_t;

typedef struct {
    uint32_t rec_id;
    uint32_t bytes; /* Länge des Frame-Stroms */
    uint32_t frames;
    uint16_t chunks;
    dlog_meta_t meta; /* aus Chunk 0 */
    uint32_t note_id; /* Notiz = rec_id ihres ersten Segments (Version 1: eigene rec_id) */
    bool note_end;    /* Abschlussmarke gesetzt (Version 1: immer) */
} dlog_rec_info_t;

typedef struct {
    uint32_t total;
    uint32_t used;   /* OPEN + CLOSED */
    uint32_t erased; /* Pool */
    uint32_t free;   /* DIRTY + SYNCED + DISCARDED (löschbar) */
    uint32_t bad;
} dlog_stats_t;

typedef struct {
    dlog_flash_t flash;
    dlog_sector_t *idx; /* flash.sectors Einträge, vom Aufrufer bereitgestellt */
    uint32_t next_seq;
    uint32_t next_rec;
    uint32_t cursor; /* Startpunkt der Suche nach freien Sektoren */
    /* laufende Aufnahme */
    bool rec_open;
    uint32_t cur_rec;
    uint32_t cur_sector;
    uint32_t cur_seq;
    uint16_t cur_chunk;
    uint32_t cur_bytes; /* belegte Bytes im aktuellen Chunk */
    uint32_t cur_frames;
    uint32_t page_idx;  /* aktuelle Page im Chunk */
    uint32_t page_fill; /* Bytes im Page-Puffer */
    bool chunk_valid;   /* aktueller Chunk-Header geschrieben */
    /* Lesecache für sequentielles dlog_read */
    uint32_t rd_rec;
    uint32_t rd_chunk;
    uint32_t rd_start;
    dlog_meta_t cur_meta;
    uint8_t page[DLOG_PAGE_SIZE];
} dlog_t;

/* Liest alle Header, repariert unterbrochene Vorgänge, baut den RAM-Index. */
int dlog_mount(dlog_t *d, const dlog_flash_t *flash, dlog_sector_t *idx);

/* rec_id/sector_seq nie unter diese Werte fallen lassen (aus NVS), damit nach dem Löschen aller
 * alten Sektoren keine rec_id doppelt vergeben wird. */
void dlog_set_id_floor(dlog_t *d, uint32_t next_rec, uint32_t next_seq);

int dlog_rec_begin(dlog_t *d, const dlog_meta_t *meta, uint32_t *rec_id);
/* rtc_ms: aktuelle Zeit, landet im Header, falls ein neuer Chunk beginnt. */
int dlog_rec_append(dlog_t *d, const uint8_t *frame, uint16_t len, uint32_t rtc_ms);
int dlog_rec_end(dlog_t *d);

/* Nicht synchronisierte Aufnahmen, aufsteigend nach rec_id. */
uint32_t dlog_rec_count(const dlog_t *d);
int dlog_rec_get(dlog_t *d, uint32_t i, dlog_rec_info_t *info);
/* Nächste Aufnahme mit rec_id > after (after = 0 für die erste). Effizient zum Auflisten. */
int dlog_rec_next(dlog_t *d, uint32_t after, dlog_rec_info_t *info);
int dlog_rec_find(dlog_t *d, uint32_t rec_id, dlog_rec_info_t *info);
/* Frame-Strom einer Aufnahme ab Byte-Offset lesen; prüft die Page-CRCs. */
int dlog_read(dlog_t *d, uint32_t rec_id, uint32_t offset, uint8_t *buf, uint32_t n, uint32_t *got);

int dlog_mark_synced(dlog_t *d, uint32_t rec_id);
/* Abschlussmarke der Notiz auf das Segment rec_id setzen (Byte 41 in dessen erstem Chunk). */
int dlog_mark_note_end(dlog_t *d, uint32_t rec_id);
/* Nach dem Mount: jede Notiz ohne Abschlussmarke an ihrem letzten Segment schließen
 * (Neustart, Stromausfall, Deep Sleep). Rückgabe: Anzahl geschlossener Notizen oder Fehler. */
int dlog_close_dangling_notes(dlog_t *d);
int dlog_mark_discarded(dlog_t *d, uint32_t rec_id);

/* Löscht bis zu max_erases freie Sektoren in den Pool (Leerlauf). Rückgabe: Anzahl gelöscht. */
int dlog_maintain(dlog_t *d, uint32_t max_erases);
void dlog_stats(const dlog_t *d, dlog_stats_t *st);
