#include "processing.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/**
 * Расчёт индикатора состояния процесса Q по кусочно-заданной функции.
 */
double get_q(double x) {
    if (x < 100.0) {
        return 2.0 * x + 10.0;
    }
    else if (x < 200.0) {
        return 1.5 * x + 60.0;
    }
    else {
        return 0.8 * x + 200.0;
    }
}

/**
 * Контроль типа C: накопленное отклонение.
 * После первой тревоги состояние остаётся ALARM.
 */
State check_control(double q, double* s_current, double q0, double smax, int* alarm_already)
{
    *s_current += fabs(q - q0);

    if (*s_current > smax) {
        *alarm_already = 1;
        return STATE_ALARM;
    }

    if (*alarm_already) {
        return STATE_ALARM;
    }

    return STATE_NORMAL;
}

/**
 * Потоковое обновление статистик (алгоритм Велфорда для среднего и дисперсии).
 */
void update_stats_streaming(Stats* s, double q) {
    s->count++;

    double delta = q - s->mean;
    s->mean += delta / s->count;
    double delta2 = q - s->mean;
    s->variance += delta * delta2;

    if (s->count == 1) {
        s->min_q = s->max_q = q;
    }
    else {
        if (q < s->min_q) s->min_q = q;
        if (q > s->max_q) s->max_q = q;
    }
}

/**
 * Финальный расчёт: медиана + окончательная дисперсия и СКО.
 */
void finalize_stats(Stats* s, const double* q_values, int n) {
    if (n == 0) return;

    s->variance /= n;
    s->stddev = sqrt(s->variance);

    double* sorted = (double*)malloc(n * sizeof(double));
    if (!sorted) {
        s->median = s->mean;
        return;
    }
    memcpy(sorted, q_values, n * sizeof(double));

    /* Сортировка пузырьком */
    for (int i = 0; i < n - 1; i++) {
        for (int j = 0; j < n - i - 1; j++) {
            if (sorted[j] > sorted[j + 1]) {
                double tmp = sorted[j];
                sorted[j] = sorted[j + 1];
                sorted[j + 1] = tmp;
            }
        }
    }

    if (n % 2 == 0) {
        s->median = (sorted[n / 2 - 1] + sorted[n / 2]) / 2.0;
    }
    else {
        s->median = sorted[n / 2];
    }

    free(sorted);
}

/**
 * Красивый вывод статистики.
 */
void print_stats(const Stats* s) {
    printf("\n========== СТАТИСТИКА ==========\n");
    printf("Количество измерений : %d\n", s->count);
    printf("Среднее              : %.4f\n", s->mean);
    printf("Медиана              : %.4f\n", s->median);
    printf("Дисперсия            : %.4f\n", s->variance);
    printf("СКО                  : %.4f\n", s->stddev);
    printf("Минимум Q            : %.4f\n", s->min_q);
    printf("Максимум Q           : %.4f\n", s->max_q);
    printf("================================\n");
}

/**
 * Диалог настройки параметров Q0 и Smax.
 */
int input_settings(double* q0, double* smax) {
    char buf[256];

    printf("\n--- Настройка параметров контроля ---\n");

    printf("Введите целевое значение Q0 [350]: ");
    if (fgets(buf, sizeof(buf), stdin) == NULL) return 0;
    if (sscanf(buf, "%lf", q0) != 1) *q0 = 350.0;

    printf("Введите максимальное допустимое отклонение Smax [1500]: ");
    if (fgets(buf, sizeof(buf), stdin) == NULL) return 0;
    if (sscanf(buf, "%lf", smax) != 1) *smax = 1500.0;

    if (*smax <= 0.0) {
        printf("Ошибка: Smax должен быть > 0\n");
        return 0;
    }

    printf("Параметры установлены: Q0 = %.2f, Smax = %.2f\n", *q0, *smax);
    return 1;
}
