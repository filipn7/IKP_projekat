#include "median.h"

double Median(double* values, int count)
{
    if (count <= 0) {
        return 0.0;
    }

    for (int i = 1; i < count; i++) {
        double v = values[i];
        int j = i - 1;
        while (j >= 0 && values[j] > v) {
            values[j + 1] = values[j];
            j--;
        }
        values[j + 1] = v;
    }

    if (count % 2 == 1) {
        return values[count / 2];
    }
    return (values[count / 2 - 1] + values[count / 2]) / 2.0;
}
