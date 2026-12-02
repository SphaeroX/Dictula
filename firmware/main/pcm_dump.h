/* Debug-Mitschnitt über USB-Serial-JTAG (Task_05). Rahmenformat: tools/dictula_cli/pcm_stream.py.
 * Befehl vom Host: "DUMP <ms> <m|s>\n"; ms = 0 heißt: per Button (Druck bis Loslassen). */
#pragma once
#include <stdbool.h>

void pcm_dump_init(void);
/* Vom Button-Handler: Mitschnitt starten/stoppen, wenn der Host einen Button-Dump angefordert hat.
 */
void pcm_dump_button(bool pressed);
/* Host hat einen Button-Mitschnitt angefordert bzw. er läuft gerade. */
bool pcm_dump_armed(void);
bool pcm_dump_active(void);
