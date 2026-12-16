/* Aufnahme-Log je Board: dlog auf dem NOR (V1, Format 2) bzw. sdlog auf dem SD-NAND (V2,
 * Format 3, Task_36). Gleiche Signaturen und Typen (dlog_meta_t, dlog_rec_info_t, dlog_stats_t,
 * DLOG_ERR_*), damit Recorder, Sync und Notizen boardfrei bleiben. */
#pragma once
#include "hal_pins.h"

#if HAL_HW_V2
#include "sdlog.h"
typedef sdlog_t rlog_t;
#define rlog_rec_begin sdlog_rec_begin
#define rlog_rec_append sdlog_rec_append
#define rlog_rec_end sdlog_rec_end
#define rlog_rec_count sdlog_rec_count
#define rlog_rec_next sdlog_rec_next
#define rlog_rec_find sdlog_rec_find
#define rlog_read sdlog_read
#define rlog_mark_synced sdlog_mark_synced
#define rlog_mark_discarded sdlog_mark_discarded
#define rlog_mark_note_end sdlog_mark_note_end
#define rlog_close_dangling_notes sdlog_close_dangling_notes
#define rlog_set_id_floor sdlog_set_id_floor
#define rlog_maintain sdlog_maintain
#define rlog_stats sdlog_stats
#else
#include "dlog.h"
typedef dlog_t rlog_t;
#define rlog_rec_begin dlog_rec_begin
#define rlog_rec_append dlog_rec_append
#define rlog_rec_end dlog_rec_end
#define rlog_rec_count dlog_rec_count
#define rlog_rec_next dlog_rec_next
#define rlog_rec_find dlog_rec_find
#define rlog_read dlog_read
#define rlog_mark_synced dlog_mark_synced
#define rlog_mark_discarded dlog_mark_discarded
#define rlog_mark_note_end dlog_mark_note_end
#define rlog_close_dangling_notes dlog_close_dangling_notes
#define rlog_set_id_floor dlog_set_id_floor
#define rlog_maintain dlog_maintain
#define rlog_stats dlog_stats
#endif
