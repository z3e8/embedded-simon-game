
#ifndef music_include
#define music_include

#define G6 1567.98
#define C7 2093.00
#define E7 2637.02
#define G7 3135.96
#define C8 4186.01

#define MCLK_FREQUENCY 8000000.0  // keep .0 so calc uses float math

// timer load calc from tone freq
// -1 because timer counts from 0
// +0.5 for nearest-int rounding
#define CALC_LOAD(freq) ((uint16_t)((MCLK_FREQUENCY / (freq)) + 0.5) - 1)

#define G6_LOAD CALC_LOAD(G6)
#define C7_LOAD CALC_LOAD(C7)
#define E7_LOAD CALC_LOAD(E7)
#define G7_LOAD CALC_LOAD(G7)
#define C8_LOAD CALC_LOAD(C8)

#endif /* music_include */

/*
 *
 * Copyright (c) 2026, Caleb Kemere
 * All rights reserved, see LICENSE.md
 *
 */