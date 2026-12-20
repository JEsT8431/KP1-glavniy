#ifndef STATISTICS_H
#define STATISTICS_H

/** Среднее арифметическое массива. Для пустого массива возвращает 0. */
double stats_mean(const double values[], int n);
/** Медиана массива. Для пустого массива возвращает 0. */
double stats_median(double values[], int n);
/** Генеральная дисперсия (деление на n). Для пустого массива возвращает 0. */
double stats_variance(const double values[], int n);
/** Среднеквадратическое отклонение. Для пустого массива возвращает 0. */
double stats_stddev(const double values[], int n);
/** Минимум массива. Для пустого массива возвращает 0. */
double stats_min(const double values[], int n);
/** Максимум массива. Для пустого массива возвращает 0. */
double stats_max(const double values[], int n);

#endif
