#include <stdio.h>
#include <locale.h>
#include <math.h>
#include <stdlib.h>


int input_settings(double *q0, double *smax);
int read_x(FILE *file, double *x);
double get_q(double x);
int check_control(double q, double *s_current, double q0, double smax);
void compute_stats(const double *q, int n, double *mean, double *median, double *var, double *std, double *min_q, double *max_q);
void print_stats(double mean, double median, double var, double std, double min_q, double max_q);


int input_settings(double *q0, double *smax) {
    char buf[256];
    printf("--- Настройка параметров контроля ---\n");
    
    printf("Введите целевое значение Q0 (например, 350): ");
    if (fgets(buf, sizeof(buf), stdin) == NULL || sscanf(buf, "%lf", q0) != 1) {
        return 0; 
    }
    
    printf("Введите максимальное допустимое отклонение Smax (например, 1500): ");
    if (fgets(buf, sizeof(buf), stdin) == NULL || sscanf(buf, "%lf", smax) != 1) {
        return 0;
    }
    
    if (*smax <= 0) {
        printf("Ошибка: Smax должен быть больше нуля.\n");
        return 0;
    }
    
    return 1;
}


int read_x(FILE *file, double *x) {
    if (fscanf(file, "%lf", x) != 1) {
        return 0; 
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

    FILE *in_file, *log_file;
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

    printf("=== ЦИФРОВОЙ ДВОЙНИК ЭНЕРГОУСТАНОВКИ ===\n\n");

    
    if (!input_settings(&q0, &smax)) {
        printf("Ошибка ввода настроек. Завершение.\n");
        return 1;
    }

    
    in_file = fopen("input.txt", "r");
    if (in_file == NULL) {
        printf("Ошибка: не удалось открыть файл input.txt\n");
        return 1;
    }

    
    log_file = fopen("log.txt", "w");
    if (log_file == NULL) {
        printf("Ошибка: не удалось создать файл log.txt\n");
        fclose(in_file);
        return 1;
    }

    printf("\n--- Начало обработки данных ---\n");
    fprintf(log_file, "--- Лог обработки ---\n");

   
    while (read_x(in_file, &x)) {
        if (n >= 1000) {
            printf("Достигнут лимит измерений (1000).\n");
            fprintf(log_file, "Достигнут лимит измерений.\n");
            break;
        }

        Q[n] = get_q(x);
        
        
        printf("X = %7.2f -> Q = %7.4f\n", x, Q[n]);
        fprintf(log_file, "X = %7.2f -> Q = %7.4f\n", x, Q[n]);

        
        if (check_control(Q[n], &s_current, q0, smax)) {
            printf("!!! ТРЕВОГА: накопленное отклонение %.2f > %.2f !!!\n", s_current, smax);
            fprintf(log_file, "!!! ТРЕВОГА: накопленное отклонение %.2f > %.2f !!!\n", s_current, smax);
            alarm = 1;
        }

        n++;
    }

    fclose(in_file);

    if (n == 0) {
        printf("Файл пуст или данные некорректны.\n");
        fclose(log_file);
        return 0;
    }

   
    compute_stats(Q, n, &mean, &median, &var, &std, &min_q, &max_q);
    print_stats(mean, median, var, std, min_q, max_q);

    
    if (alarm) {
        printf("\nСостояние: ТРЕВОГА\n");
        fprintf(log_file, "\nСостояние: ТРЕВОГА\n");
    } else {
        printf("\nСостояние: НОРМА\n");
        fprintf(log_file, "\nСостояние: НОРМА\n");
    }

    fclose(log_file);
    printf("\nРезультаты сохранены в файл log.txt\n");

    return 0;
}
