#pragma once

// Merenje vremena preko QueryPerformanceCounter (QPC).

#include <stdint.h>

// Vraća trenutnu vrednost QPC brojača (u tikovima).
int64_t Timer_Now(void);

// Vraća frekvenciju QPC brojača (broj tikova u sekundi).
int64_t Timer_Frequency(void);

// Pretvara broj tikova u milisekunde.
//   ticks - razlika dve vrednosti Timer_Now
// Vraća vreme u milisekundama.
double Timer_TicksToMs(int64_t ticks);
