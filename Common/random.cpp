#include "random.h"

void Random_Init(Random* r, uint32_t seed)
{
    // Seed se meša množenjem neparnom konstantom, da susedni seed-ovi (indeksi niti
    // 0, 1, 2...) ne daju slične početne nizove. Rezultat je 0 samo za seed 0xFFFFFFFF.
    uint32_t s = (seed + 1u) * 2654435761u;
    r->state = (s != 0) ? s : 0x9E3779B9u;
}

uint32_t Random_Next(Random* r)
{
    uint32_t x = r->state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    r->state = x;
    return x;
}

uint32_t Random_Range(Random* r, uint32_t lo, uint32_t hi)
{
    uint32_t span = hi - lo + 1u;
    if (span == 0) {  // ceo opseg 0..0xFFFFFFFF
        return Random_Next(r);
    }
    return lo + Random_Next(r) % span;
}
