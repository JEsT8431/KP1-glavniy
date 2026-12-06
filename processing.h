#ifndef PROCESSING_H
#define PROCESSING_H

#include <stdio.h>

/* Состояния процесса */
typedef enum {
    STATE_NORMAL,
    STATE_ALARM
} State;

/* Структура статистики */
typedef struct {
    double mean;
    double median;
    double variance;
    double stddev;
    double min_q;
    double max_q;
    int count;
} Stats;

/* Расчёт индикатора Q по кусочно-заданной функции */
double get_q(double x);

/* Обновление накопленного отклонения и проверка тревоги.
   Возвращает текущее состояние. */
State check_control(double q, double* s_current, double q0, double smax, int* alarm_already);

/* Потоковое обновление статистики (mean, var, min, max) */
void update_stats_streaming(Stats* s, double q);

/* Финальный расчёт медианы (требует массива) и СКО */
void finalize_stats(Stats* s, const double* q_values, int n);

/* Вывод статистики */
void print_stats(const Stats* s);

/* Настройка параметров */
int input_settings(double* q0, double* smax);

#endif