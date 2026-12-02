/* Aufnahmespeicher: dlog auf dem W25Q128 (Format: docs/flash-format.md). */
#pragma once
#include <stdbool.h>

#include "dlog.h"

/* Mountet den Ring (Recovery) und füllt den Pool etwas auf. */
bool storage_init(void);
dlog_t *storage_log(void);
/* Leerlauf-Pflege: bis zu n Sektoren in den Pool löschen. */
void storage_maintain(unsigned n);
/* Entwicklungsbefehle über USB: NORTEST, DLOGFILL <frames>, DLOGSTAT. true = erkannt. */
bool storage_command(const char *line);
