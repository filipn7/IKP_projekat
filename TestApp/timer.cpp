#include "timer.h"

#include <windows.h>

int64_t Timer_Now(void)
{
    LARGE_INTEGER v;
    QueryPerformanceCounter(&v);
    return v.QuadPart;
}

int64_t Timer_Frequency(void)
{
    // Frekvencija se ne menja dok sistem radi, pa se čita samo jednom.
    // Ako dve niti istovremeno uđu ovde, obe upišu istu vrednost.
    static int64_t frequency = 0;
    if (frequency == 0) {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        frequency = f.QuadPart;
    }
    return frequency;
}

double Timer_TicksToMs(int64_t ticks)
{
    return (double)ticks * 1000.0 / (double)Timer_Frequency();
}
