/* Vibrationsmotor der Hardware V2 (Task_35): zeitbasierte Einmal-Muster und Tastgrad.
 * Solange die Mikrofone laufen, bleibt der Motor stumm (Körperschall in der Aufnahme);
 * der Rekorder startet die Mikrofone erst, wenn haptic_busy() false ist. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define HAPTIC_TARGET_MV 3000u /* Nennspannung des Münzmotors */
#define HAPTIC_PWM_HZ 25000u   /* über dem Hörbereich (docs/hardware/v2/README.md) */

typedef enum {
    HAPTIC_OFF = 0,
    HAPTIC_REC_START, /* kurz: Aufnahme beginnt */
    HAPTIC_SAVED,     /* zweimal kurz */
    HAPTIC_DISCARDED, /* einmal lang */
    HAPTIC_SEGMENT,   /* sehr kurz: Segment gespeichert, Notiz offen */
    HAPTIC_ERROR,     /* dreimal lang */
    HAPTIC_COUNT
} haptic_pattern_t;

typedef struct {
    haptic_pattern_t pat;
    uint32_t start;
} haptic_t;

void haptic_init(haptic_t *h);
void haptic_play(haptic_t *h, haptic_pattern_t p, uint32_t now_ms);
/* Gesamtdauer eines Musters in ms. */
uint32_t haptic_duration_ms(haptic_pattern_t p);
bool haptic_busy(const haptic_t *h, uint32_t now_ms);
/* Motor an? mics_on = true sperrt den Ausgang (das Muster läuft stumm weiter). */
bool haptic_output(const haptic_t *h, uint32_t now_ms, bool mics_on);
/* PWM-Tastgrad in Promille für 3,0 V Mittelwert an V_SYS (begrenzt auf 1000). */
uint16_t haptic_duty_permille(uint32_t vsys_mv);
