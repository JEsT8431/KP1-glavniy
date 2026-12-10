#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include "processing.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/**
 * Возвращает текстовое название состояния.
 */
static const char* state_name(State st) {
    if (st == STATE_ALARM) return "ТРЕВОГА";
    if (st == STATE_UNKNOWN) return "ОШИБКА X";
    return "НОРМА";
}

/**
 * Настройки по умолчанию.
 */
Settings default_settings(void) {
    Settings s;

    s.q0 = DEFAULT_Q0;
    s.smax = DEFAULT_SMAX;
    s.limit = DEFAULT_LIMIT;
    s.brief = 0;
    strcpy(s.log_name, DEFAULT_LOG);
    return s;
}

/**
 * Расчёт индикатора состояния процесса Q по кусочно-заданной функции.
 */
double calc_q(double x) {
    if (x < 100.0) {
        return 2.0 * x + 10.0;
    }
    else if (x < 200.0) {
        return 1.5 * x + 60.0;
    }
    return 0.8 * x + 200.0;
}

/**
 * Накопленное отклонение (контроль типа C).
 */
double update_accumulated(double q, double q0, double s_prev) {
    return s_prev + fabs(q - q0);
}

/**
 * Состояние процесса. После первой тревоги остаётся ALARM.
 */
State get_state(double s_current, double smax, int alarm_already) {
    if (alarm_already || s_current > smax) {
        return STATE_ALARM;
    }
    return STATE_NORMAL;
}

/**
 * Потоковое обновление статистик (алгоритм Велфорда).
 */
void update_stats_streaming(Stats* s, double q) {
    double delta;
    double delta2;

    s->count++;
    delta = q - s->mean;
    s->mean += delta / s->count;
    delta2 = q - s->mean;
    s->m2 += delta * delta2;

    if (s->count == 1) {
        s->min_q = s->max_q = q;
    }
    else {
        if (q < s->min_q) s->min_q = q;
        if (q > s->max_q) s->max_q = q;
    }
}

/**
 * Дисперсия и СКО по накопленной сумме m2.
 */
void finalize_stats(Stats* s) {
    if (s->count == 0) return;
    s->variance = s->m2 / s->count;
    s->stddev = sqrt(s->variance);
}

/**
 * Ищет k-й (с нуля) элемент в отсортированном порядке, не храня данные в памяти.
 * Каждый проход находит следующее по величине различное значение и число его повторов.
 */
static int find_kth(FILE* f, int k, double* out) {
    double v;
    double low = 0.0;
    double best = 0.0;
    int have_low = 0;
    int have_best;
    int cum = 0;
    int cnt;

    for (;;) {
        have_best = 0;
        cnt = 0;
        rewind(f);
        while (fread(&v, sizeof(double), 1, f) == 1) {
            if (have_low && v <= low) continue;
            if (!have_best || v < best) {
                best = v;
                cnt = 1;
                have_best = 1;
            }
            else if (v == best) {
                cnt++;
            }
        }
        if (!have_best) return 0;
        cum += cnt;
        if (cum > k) {
            *out = best;
            return 1;
        }
        low = best;
        have_low = 1;
    }
}

/**
 * Медиана по значениям из временного файла.
 */
int compute_median_from_file(FILE* tmp, int n, double* median) {
    double a;
    double b;

    if (n <= 0) return 0;
    if (n % 2 == 1) {
        return find_kth(tmp, n / 2, median);
    }
    if (!find_kth(tmp, n / 2 - 1, &a)) return 0;
    if (!find_kth(tmp, n / 2, &b)) return 0;
    *median = (a + b) / 2.0;
    return 1;
}

/**
 * Потоковая обработка входных данных.
 */
RunResult process_stream(FILE* in, const Settings* cfg, FILE* logf, FILE* tmp, Stats* st) {
    RunResult res;
    double x;
    double q;
    double s_current = 0.0;
    State state;

    memset(&res, 0, sizeof(res));

    if (!cfg->brief) {
        printf("\n--- Начало обработки ---\n");
        printf("%-10s %-12s %-12s %-10s\n", "X", "Q", "S_накоп", "Состояние");
        printf("------------------------------------------------\n");
    }

    while (fscanf(in, "%lf", &x) == 1) {
        if (res.processed >= cfg->limit) {
            fprintf(stderr, "Достигнут лимит измерений (%d).\n", cfg->limit);
            if (logf) fprintf(logf, "Достигнут лимит измерений (%d).\n", cfg->limit);
            res.limit_reached = 1;
            break;
        }

        if (x < 0.0) {
            fprintf(stderr, "ВНИМАНИЕ: X = %.2f < 0 (вне области определения модели), значение пропущено\n", x);
            if (logf) fprintf(logf, "ВНИМАНИЕ: X = %.2f < 0, значение пропущено (%s)\n", x, state_name(STATE_UNKNOWN));
            if (!cfg->brief) {
                printf("%-10.2f %-12s %-12s %-10s\n", x, "-", "-", state_name(STATE_UNKNOWN));
            }
            res.skipped++;
            continue;
        }

        q = calc_q(x);
        s_current = update_accumulated(q, cfg->q0, s_current);
        state = get_state(s_current, cfg->smax, res.alarm);
        update_stats_streaming(st, q);

        if (fwrite(&q, sizeof(double), 1, tmp) != 1) {
            fprintf(stderr, "Ошибка записи во временный файл, медиана будет недоступна.\n");
            res.io_error = 1;
        }

        if (!cfg->brief) {
            printf("%-10.2f %-12.4f %-12.2f %-10s\n", x, q, s_current, state_name(state));
        }
        if (logf) {
            fprintf(logf, "X=%.2f -> Q=%.4f  S=%.2f  %s\n", x, q, s_current, state_name(state));
        }

        if (state == STATE_ALARM && !res.alarm) {
            res.alarm = 1;
            printf("!!! ПЕРВАЯ ТРЕВОГА: накопленное отклонение %.2f > %.2f !!!\n", s_current, cfg->smax);
            if (logf) {
                fprintf(logf, "!!! ПЕРВАЯ ТРЕВОГА: S=%.2f > Smax=%.2f !!!\n", s_current, cfg->smax);
            }
        }

        res.processed++;
    }

    if (!res.limit_reached && (ferror(in) || !feof(in))) {
        fprintf(stderr, "Ошибка: во входных данных встретилось не число, чтение остановлено.\n");
        if (logf) fprintf(logf, "Ошибка: некорректное значение во входных данных.\n");
        res.input_error = 1;
    }

    return res;
}

/**
 * Вывод статистики.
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
 * Диалог настройки Q0 и Smax.
 */
Settings input_settings(Settings cur) {
    char buf[256];
    double v;

    printf("\n--- Настройка параметров контроля ---\n");

    printf("Целевое значение Q0 [%.2f]: ", cur.q0);
    if (fgets(buf, sizeof(buf), stdin) && sscanf(buf, "%lf", &v) == 1) {
        cur.q0 = v;
    }

    printf("Максимальное допустимое отклонение Smax [%.2f]: ", cur.smax);
    if (fgets(buf, sizeof(buf), stdin) && sscanf(buf, "%lf", &v) == 1) {
        if (v > 0.0) {
            cur.smax = v;
        }
        else {
            fprintf(stderr, "Ошибка: Smax должен быть > 0, оставлено %.2f\n", cur.smax);
        }
    }

    printf("Параметры установлены: Q0 = %.2f, Smax = %.2f\n", cur.q0, cur.smax);
    return cur;
}

/**
 * Диалог дополнительных настроек.
 */
Settings input_extra_settings(Settings cur) {
    char buf[NAME_LEN];
    int v;

    printf("\n--- Дополнительные настройки ---\n");

    printf("Имя лог-файла [%s]: ", cur.log_name);
    if (fgets(buf, sizeof(buf), stdin)) {
        buf[strcspn(buf, "\r\n")] = '\0';
        if (buf[0] != '\0') {
            strncpy(cur.log_name, buf, NAME_LEN - 1);
            cur.log_name[NAME_LEN - 1] = '\0';
        }
    }

    printf("Формат вывода (1 - построчный, 2 - краткий) [%d]: ", cur.brief ? 2 : 1);
    if (fgets(buf, sizeof(buf), stdin) && sscanf(buf, "%d", &v) == 1) {
        if (v == 1) cur.brief = 0;
        else if (v == 2) cur.brief = 1;
        else fprintf(stderr, "Ошибка: нужно 1 или 2, формат не изменён\n");
    }

    printf("Лимит измерений [%d]: ", cur.limit);
    if (fgets(buf, sizeof(buf), stdin) && sscanf(buf, "%d", &v) == 1) {
        if (v > 0) cur.limit = v;
        else fprintf(stderr, "Ошибка: лимит должен быть > 0, оставлено %d\n", cur.limit);
    }

    return cur;
}
