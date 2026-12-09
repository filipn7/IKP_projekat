#pragma once

// Računa medijanu niza. Niz se sortira u mestu (sortiranje umetanjem, nizovi su mali).
//   values - niz vrednosti (menja se redosled)
//   count  - broj elemenata
// Vraća medijanu; za paran broj elemenata prosek dva srednja; za count <= 0 vraća 0.
double Median(double* values, int count);
