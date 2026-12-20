#include "statistics.h"
#include <math.h>
#include <stdlib.h>

/** Сравнивает два числа для сортировки qsort. */
static int compare_double(const void* a, const void* b) {
    double x = *(const double*)a;
    double y = *(const double*)b;
    return (x > y) - (x < y);
}

/** Суммирует элементы и делит сумму на количество значений. */
double stats_mean(const double values[], int n) {
    double sum = 0.0;
    int i;
    if (!values || n <= 0) return 0.0;
    for (i = 0; i < n; ++i) sum += values[i];
    return sum / n;
}

/** Сортирует копию массива, поэтому исходный порядок Q_i сохраняется. */
double stats_median(double values[], int n) {
    if (!values || n <= 0) return 0.0;
    qsort(values, (size_t)n, sizeof(double), compare_double);
    if (n % 2) return values[n / 2];
    return (values[n / 2 - 1] + values[n / 2]) / 2.0;
}

/** Рассчитывает генеральную дисперсию по формуле sum((x-mean)^2)/n. */
double stats_variance(const double values[], int n) {
    double mean, sum = 0.0, d;
    if (!values || n <= 0) return 0.0;
    mean = stats_mean(values, n);
    for (int i = 0; i < n; ++i) {
        d = values[i] - mean;
        sum += d * d;
    }
    return sum / n;
}

/** Возвращает квадратный корень из генеральной дисперсии. */
double stats_stddev(const double values[], int n) {
    return sqrt(stats_variance(values, n));
}

/** Находит наименьшее значение массива. */
double stats_min(const double values[], int n) {
    double result;
    if (!values || n <= 0) return 0.0;
    result = values[0];
    for (int i = 1; i < n; ++i) if (values[i] < result) result = values[i];
    return result;
}

/** Находит наибольшее значение массива. */
double stats_max(const double values[], int n) {
    double result;
    if (!values || n <= 0) return 0.0;
    result = values[0];
    for (int i = 1; i < n; ++i) if (values[i] > result) result = values[i];
    return result;
}
