#include <stdio.h>
#include <locale.h>
#include <math.h>
#include <stdlib.h>

int read_x(double *x);
double get_q(double x);
int check_control(double q, double *s_current, double q0, double smax);
void compute_stats(const double *q, int n, double *mean, double *median, double *var, double *std, double *min_q, double *max_q);
void print_stats(double mean, double median, double var, double std, double min_q, double max_q);

int read_x(double *x) {
    char buf[256];
    printf("Введите показания датчика X (или любой нечисловой символ для выхода): ");
    if (fgets(buf, sizeof(buf), stdin) == NULL) {
        return 0;
    }
    if (sscanf(buf, "%lf", x) != 1) {
        return 0;
    }
    if (*x < 0) {
        printf("Внимание: X < 0 физически не имеет смысла.\n");
    }
    return 1;
}

double get_q(double x) {
    if (x < 100.0) {
        return 2.0 * x + 10.0;
    } else if (x < 200.0) {
        return 1.5 * x + 60.0;
    } else {
        return 0.8 * x + 200.0;
    }
}

int check_control(double q, double *s_current, double q0, double smax) {
    *s_current += fabs(q - q0);
    if (*s_current > smax) {
        return 1;
    }
    return 0;
}

void compute_stats(const double *q, int n, double *mean, double *median, double *var, double *std, double *min_q, double *max_q) {
    int i, j;
    double sum = 0.0;
    double temp;
    double sorted[1000];

    for (i = 0; i < n; i++) {
        sorted[i] = q[i];
        sum += q[i];
    }

    *mean = sum / n;

    for (i = 0; i < n - 1; i++) {
        for (j = 0; j < n - i - 1; j++) {
            if (sorted[j] > sorted[j + 1]) {
                temp = sorted[j];
                sorted[j] = sorted[j + 1];
                sorted[j + 1] = temp;
            }
        }
    }
    if (n % 2 == 0) {
        *median = (sorted[n / 2 - 1] + sorted[n / 2]) / 2.0;
    } else {
        *median = sorted[n / 2];
    }

    *min_q = sorted[0];
    *max_q = sorted[n - 1];

    *var = 0.0;
    for (i = 0; i < n; i++) {
        *var += (q[i] - *mean) * (q[i] - *mean);
    }
    *var /= n;
    *std = sqrt(*var);
}

void print_stats(double mean, double median, double var, double std, double min_q, double max_q) {
    printf("\n--- Статистика ---\n");
    printf("Среднее: %.4f\n", mean);
    printf("Медиана: %.4f\n", median);
    printf("Дисперсия: %.4f\n", var);
    printf("СКО: %.4f\n", std);
    printf("Минимум: %.4f\n", min_q);
    printf("Максимум: %.4f\n", max_q);
}

int main() {
    setlocale(LC_ALL, "");

    double Q[1000];
    int n = 0;
    double x;
    double s_current = 0.0;
    double q0 = 350.0;
    double smax = 1500.0;
    int alarm = 0;
    int i;
    double mean = 0.0, median = 0.0, var = 0.0, std = 0.0;
    double min_q = 0.0, max_q = 0.0;

    printf("Программа моделирует цифровой двойник энергоустановки.\n");
    printf("Вводите показания датчика X, для выхода — любой нечисловой символ.\n\n");

    while (1) {
        if (!read_x(&x)) {
            break;
        }
        if (n >= 1000) {
            printf("Достигнут лимит измерений.\n");
            break;
        }

        Q[n] = get_q(x);
        printf("Q = %.4f\n", Q[n]);

        if (check_control(Q[n], &s_current, q0, smax)) {
            printf("Тревога: накопленное отклонение превысило %.2f\n", smax);
            alarm = 1;
        }

        n++;
    }

    if (n == 0) {
        printf("Нет данных для обработки.\n");
        return 0;
    }

    compute_stats(Q, n, &mean, &median, &var, &std, &min_q, &max_q);
    print_stats(mean, median, var, std, min_q, max_q);

    if (alarm) {
        printf("\nСостояние: ТРЕВОГА\n");
    } else {
        printf("\nСостояние: НОРМА\n");
    }

    return 0;
}
