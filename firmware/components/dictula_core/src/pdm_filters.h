/* Koeffizienten des PDM-Dezimierers (erzeugt: tools/scripts/gen_pdm_filters.py). */
#pragma once
#include <stdint.h>

extern const int32_t pdm_h1_768k[128];  /* Summe 2^23 */
extern const int32_t pdm_h1_1536k[256]; /* Summe 2^23 */
extern const int16_t pdm_h2[96];        /* Summe 2^15 */
