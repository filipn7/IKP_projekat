#pragma once

// Upis rezultata TestApp-a u CSV fajl.
// Kolone: alokator,N_heapova,rezim_rr,niti,prolaz,ukupno_ms,malloc_ms,free_ms,broj_alokacija

#include <stdio.h>
#include <stdint.h>

typedef struct CsvWriter {
    FILE* file;
} CsvWriter;

// Otvara CSV fajl za dopisivanje. Ako je fajl nov (prazan), upisuje red sa nazivima kolona.
//   w    - writer
//   path - putanja do fajla
// Vraća 1 ako je fajl otvoren, 0 ako nije.
int Csv_Open(CsvWriter* w, const char* path);

// Upisuje jedan red rezultata.
//   allocator  - "ahm" ili "crt"
//   heapCount  - broj heap-ova (0 za CRT)
//   mode       - "rr", "try" ili "-" za CRT
//   threads    - broj niti T
//   pass       - oznaka prolaza ("1".."5" ili "medijana")
//   totalMs, mallocMs, freeMs - izmerena vremena u ms
//   allocCount - broj alokacija
void Csv_WriteRow(CsvWriter* w, const char* allocator, int heapCount, const char* mode,
                  int threads, const char* pass, double totalMs, double mallocMs,
                  double freeMs, uint64_t allocCount);

// Zatvara fajl.
void Csv_Close(CsvWriter* w);
