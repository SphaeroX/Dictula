/* LSM6DSL-Register, die außerhalb der HAL gebraucht oder getestet werden (Datenblatt §9). */
#pragma once

#define LSM6DSL_REG_MASTER_CONFIG 0x1A
/* Interne Pullups an SDx/SCx (Sensor-Hub-Pins, auf der Platine offen; REVIEW.md C4) */
#define LSM6DSL_MASTER_PULL_UP_EN 0x08
