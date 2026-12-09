#include "csv_writer.h"

int Csv_Open(CsvWriter* w, const char* path)
{
    w->file = NULL;
    if (fopen_s(&w->file, path, "a") != 0 || w->file == NULL) {
        fprintf(stderr, "Csv_Open: ne mogu da otvorim %s\n", path);
        w->file = NULL;
        return 0;
    }

    fseek(w->file, 0, SEEK_END);
    if (ftell(w->file) == 0) {
        fprintf(w->file,
                "alokator,N_heapova,rezim_rr,niti,prolaz,ukupno_ms,malloc_ms,free_ms,broj_alokacija\n");
    }
    return 1;
}

void Csv_WriteRow(CsvWriter* w, const char* allocator, int heapCount, const char* mode,
                  int threads, const char* pass, double totalMs, double mallocMs,
                  double freeMs, uint64_t allocCount)
{
    if (w->file == NULL) {
        return;
    }
    fprintf(w->file, "%s,%d,%s,%d,%s,%.3f,%.3f,%.3f,%llu\n",
            allocator, heapCount, mode, threads, pass,
            totalMs, mallocMs, freeMs, (unsigned long long)allocCount);
    fflush(w->file);  // rezultat ostaje u fajlu i ako se program prekine
}

void Csv_Close(CsvWriter* w)
{
    if (w->file != NULL) {
        fclose(w->file);
        w->file = NULL;
    }
}
