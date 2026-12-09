#pragma once

// Generator pseudoslučajnih brojeva xorshift32.
// Svaka nit ima svoj generator (rand() deli stanje između niti i pravio bi contention).
// Isti seed daje isti niz, pa AHM i CRT malloc/free dobijaju iste zahteve.

#include <stdint.h>

typedef struct Random {
    uint32_t state;  // nikad 0 (xorshift iz nule ostaje u nuli)
} Random;

// Postavlja početno stanje generatora.
//   r    - generator
//   seed - bilo koja vrednost (i 0); isti seed uvek daje isti niz
void Random_Init(Random* r, uint32_t seed);

// Vraća sledeći 32-bitni pseudoslučajan broj (nikad 0).
uint32_t Random_Next(Random* r);

// Vraća pseudoslučajan broj u opsegu [lo, hi] (oba uključena).
//   lo, hi - granice, mora biti lo <= hi
uint32_t Random_Range(Random* r, uint32_t lo, uint32_t hi);
