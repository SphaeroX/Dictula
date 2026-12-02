/* Aufnahmespeicher: dlog auf dem W25Q128 (Format: docs/flash-format.md). */
#pragma once
#include <stdbool.h>

#include "dlog.h"
#include "nvs.h"

/* Mountet den Ring (Recovery) und füllt den Pool etwas auf. */
bool storage_init(void);
/* Fortlaufende Boot-Nummer aus NVS (Zeitbasis (boot_id, rtc_ms)). */
uint32_t storage_boot_id(void);
/* Gemeinsamer NVS-Namespace "dictula" (0, wenn NVS fehlt). */
nvs_handle_t storage_nvs(void);
/* Nach dlog_rec_begin: nächste rec_id/seq in NVS sichern. */
void storage_note_next_rec(void);
/* Exklusiver Zugriff auf storage_log() über Tasks hinweg. */
void storage_lock(void);
void storage_unlock(void);
dlog_t *storage_log(void);
/* Leerlauf-Pflege: bis zu n Sektoren in den Pool löschen. Rückgabe: noch mehr zu tun. */
bool storage_maintain(unsigned n);
/* Entwicklungsbefehle über USB: NORTEST, DLOGFILL <frames>, DLOGSTAT. true = erkannt. */
bool storage_command(const char *line);
