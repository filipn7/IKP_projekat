#pragma once

// Statistika vremena odgovora: prosek, minimum, maksimum i 95. percentil.

typedef struct LatencyStats {
    int    count;
    double avgMs;
    double minMs;
    double maxMs;
    double p95Ms;
} LatencyStats;

// Računa statistiku. Niz se sortira u mestu (qsort).
//   valuesMs - vremena u milisekundama (menja se redosled)
//   count    - broj vremena
//   out      - rezultat; za count <= 0 sve vrednosti su 0
void LatencyStats_Compute(double* valuesMs, int count, LatencyStats* out);
