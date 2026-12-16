/* Sync-Protokoll v1 (docs/protocol.md): Rahmen, Payload-Kodierung, Dispatcher. Transportunabhängig.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PROTO_MAGIC0 0xD1u
#define PROTO_MAGIC1 0xC7u
#define PROTO_VERSION 1u
#define PROTO_MAX_PAYLOAD 4096u
#define PROTO_OVERHEAD 12u /* Magic 2 + Header 6 + CRC 4 */
#define PROTO_MAX_FRAME (PROTO_MAX_PAYLOAD + PROTO_OVERHEAD)
#define PROTO_RESP 0x80u
#define PROTO_LIST_ENTRY_SIZE 32u
#define PROTO_READ_MAX 2048u

enum {
    PROTO_HELLO = 0x01,
    PROTO_SET_TIME = 0x02,
    PROTO_STATUS = 0x03,
    PROTO_LIST = 0x04,
    PROTO_READ = 0x05,
    PROTO_COMMIT = 0x06,
    PROTO_DISCARD = 0x07,
    PROTO_CONFIG_GET = 0x08,
    PROTO_CONFIG_SET = 0x09,
    PROTO_BATTERY_FULL = 0x0A, /* -> battery_pct u8 (Akkuschätzung auf 100 %) */
    PROTO_UNPAIR = 0x0B,       /* -> Status; Gerät löscht alle Bonds und trennt */
    PROTO_NOTE_CLOSE = 0x0C,   /* -> Status; offene Notiz abschließen (BUSY: Segment läuft) */
    PROTO_OTA_FIRST = 0x10,
    PROTO_OTA_BEGIN = 0x10, /* size u32, sha256[32] -> offset u32 */
    PROTO_OTA_DATA = 0x11,  /* offset u32, Daten -> next u32 (auch bei Fehler) */
    PROTO_OTA_END = 0x12,   /* -> Status; OK: Neustart ins neue Image */
    PROTO_OTA_ABORT = 0x13,
    PROTO_OTA_LAST = 0x1F,
};

enum {
    PROTO_ST_OK = 0,
    PROTO_ST_UNKNOWN_CMD = 1,
    PROTO_ST_BAD_ARG = 2,
    PROTO_ST_NOT_FOUND = 3,
    PROTO_ST_CRC_MISMATCH = 4,
    PROTO_ST_BUSY = 5,
    PROTO_ST_IO_ERROR = 6,
    PROTO_ST_UNSUPPORTED = 7,
};

typedef struct {
    uint8_t type;
    uint16_t seq;
    uint16_t len;
    const uint8_t *payload;
} proto_frame_t;

/* ---------- Rahmen ---------- */

typedef void (*proto_frame_cb)(void *ctx, const proto_frame_t *f);

typedef struct {
    uint8_t buf[PROTO_MAX_FRAME];
    size_t n;
    uint32_t rejected; /* verworfene Rahmen (CRC, Version, Länge) */
    proto_frame_cb cb;
    void *ctx;
} proto_parser_t;

void proto_parser_init(proto_parser_t *p, proto_frame_cb cb, void *ctx);
/* Ein Byte einspeisen. Rückgabe false: Byte gehört nicht zu einem Rahmen (Text). */
bool proto_parser_feed(proto_parser_t *p, uint8_t b);
/* Rahmen bauen; Rückgabe Gesamtlänge oder 0, wenn cap zu klein / len zu groß. */
size_t proto_encode(uint8_t *out, size_t cap, uint8_t type, uint16_t seq, const uint8_t *payload,
                    uint16_t len);

/* ---------- Payloads ---------- */

typedef struct {
    uint32_t rec_id, bytes, frames, boot_id, rtc_ms, unix_s;
    uint8_t codec, time_flags;
    uint16_t preskip, chunks;
    uint16_t note_off; /* Task_26: Notiz = rec_id - note_off (0 = erstes Segment) */
} proto_list_entry_t;

typedef struct {
    uint8_t proto;
    uint32_t fw, boot_id, rtc_ms;
    uint8_t time_state, codec;
    uint16_t max_payload;
} proto_hello_t;

#define PROTO_HW_V1 0u
#define PROTO_HW_V2 1u

typedef struct {
    uint16_t sectors_total, sectors_used, sectors_free, recs;
    uint8_t recording, battery_pct;
    uint32_t uptime_s;
    uint8_t flags; /* PROTO_STATUS_F_* */
    uint8_t sleep_mode;
} proto_status_t;

#define PROTO_STATUS_F_IMU_FALLBACK 0x01u
#define PROTO_STATUS_F_CHARGING 0x10u /* Task_35: V2 lädt (USB) */
#define PROTO_STATUS_F_BATTERY_LOW 0x02u
#define PROTO_STATUS_F_TIME_SYNCED 0x04u
#define PROTO_STATUS_F_NOTE_OPEN 0x08u /* Notiz offen, ihre Segmente fehlen in LIST */

void proto_put_list_entry(uint8_t *out, const proto_list_entry_t *e);
void proto_get_list_entry(const uint8_t *in, proto_list_entry_t *e);
/* Task_35: Hardware dieses Firmware-Images (PROTO_HW_*), letztes Byte von HELLO.
 * Einmal beim Start setzen; Standard PROTO_HW_V1. */
void proto_set_hardware(uint8_t hw);
size_t proto_put_hello(uint8_t *out, const proto_hello_t *h);   /* ohne Status-Byte */
size_t proto_put_status(uint8_t *out, const proto_status_t *s); /* ohne Status-Byte */

/* ---------- Dispatcher ---------- */

typedef struct {
    void *ctx;
    uint8_t (*hello)(void *ctx, proto_hello_t *h);
    uint8_t (*set_time)(void *ctx, uint64_t unix_ms, uint8_t *time_state);
    uint8_t (*status)(void *ctx, proto_status_t *s);
    uint8_t (*list)(void *ctx, uint32_t after_id, uint8_t max, proto_list_entry_t *out,
                    uint8_t *count);
    uint8_t (*read)(void *ctx, uint32_t rec_id, uint32_t offset, uint8_t *buf, uint16_t len,
                    uint16_t *got);
    uint8_t (*commit)(void *ctx, uint32_t rec_id, uint32_t crc);
    uint8_t (*discard)(void *ctx, uint32_t rec_id);
    uint8_t (*config_get)(void *ctx, uint16_t key, int32_t *value);
    uint8_t (*config_set)(void *ctx, uint16_t key, int32_t *value);
    /* Firmware-Update (Task_19); NULL = UNSUPPORTED */
    uint8_t (*ota_begin)(void *ctx, uint32_t size, const uint8_t *sha256, uint32_t *offset);
    uint8_t (*ota_data)(void *ctx, uint32_t offset, const uint8_t *data, uint16_t len,
                        uint32_t *next);
    uint8_t (*ota_end)(void *ctx);
    uint8_t (*ota_abort)(void *ctx);
    /* Wartung (Task_16); NULL = UNSUPPORTED */
    uint8_t (*battery_full)(void *ctx, uint8_t *battery_pct);
    uint8_t (*unpair)(void *ctx);
    /* Task_26: offene Notiz abschließen; NULL = UNSUPPORTED */
    uint8_t (*note_close)(void *ctx);
} proto_backend_t;

/* Bearbeitet eine Anfrage und schreibt den Antwortrahmen nach out (cap >= PROTO_MAX_FRAME).
 * Rückgabe Länge der Antwort. scratch: Arbeitsspeicher für LIST (>= 127 Einträge). */
size_t proto_dispatch(const proto_backend_t *be, const proto_frame_t *req, uint8_t *out, size_t cap,
                      proto_list_entry_t *scratch, uint8_t scratch_n);
