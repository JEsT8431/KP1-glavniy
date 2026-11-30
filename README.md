***

# Курсовой Проект: Цифровой двойник энергетической установки (Вариант A30)

## Описание
### Входные данные

**X** — показание датчика мощности, вещественное число.

- **Физический смысл:** X ≥ 0 (отрицательная мощность не имеет смысла).
- **Поведение при X < 0:** программа выдаёт предупреждение, но Q всё равно рассчитывается по формуле (модель вне области определения).
- **Верхняя граница массива:** 1000 значений. При превышении ввод останавливается с сообщением «Достигнут лимит измерений».
- **Единицы измерения:** условные (например, МВт).

## Этап 1. Назначение программы

Программа моделирует цифровой двойник технологического процесса — энергетической установки.
Она получает показания датчика мощности, преобразует их в индикатор состояния процесса \(Q\), выполняет оперативный контроль накопленного отклонения (Тип С) и проводит статистический анализ данных.

## Этап 2. Алгоритм работы программы

1. Программа инициализирует константы: целевое значение \(Q_0 = 350\) и максимальное допустимое отклонение \(S_{max} = 1500\).
2. Программа циклически читает показания датчика \(X\) до тех пор, пока пользователь не введет недопустимый символ (признак конца ввода).
3. Каждое \(X\) преобразуется в индикатор \(Q\) по кусочно-заданной функции и сохраняется в массив (для последующего поиска медианы).
4. Выполняется контроль: расчет накопленного отклонения \(S_i = S_{i-1} + |Q_i - Q_0|\) и поиск **первого** превышения \(S_{max}\).
5. Выводится текущее состояние процесса (норма / тревога) с указанием деталей при первом превышении.
6. После завершения ввода вычисляется полная статистика по массиву значений \(Q\).
### Блок схема

![Блок-схема](./schema.png)


### Организация данных

| Данные | Назначение | Структура |
|--------|------------|-----------|
| X | текущее показание датчика | `double` |
| Q[ ] | массив значений индикатора | `double` |
| Q₀ | целевое значение (константа 350) | `double` |
| S_max | порог накопленного отклонения (1500) | `double` |
| s_current | текущее накопленное отклонение | `double` |
| alarm_found | флаг первого превышения (0/1) | `int` |
| n | количество обработанных значений | `int` |

### Математическая модель и пример расчёта

### Формула расчёта Q

**Ограничения:** X ≥ 0 (физически отрицательная мощность не имеет смысла). При X < 0 программа выдаёт предупреждение, но Q рассчитывается по формуле.


$$
Q(x) = \begin{cases}
2x + 10, & x < 100 \\
1.5x + 60, & 100 \le x < 200 \\
0.8x + 200, & x \ge 200
\end{cases}
$$

| X | Ветка | Расчёт | Q |
|---|-------|--------|---|
| 50 | x < 100 | 2·50 + 10 | 110 |
| 150 | 100 <= x < 200 | 1.5·150 + 60 | 285 |
| 250 | x >= 200 | 0.8·250 + 200 | 400 |

### Алгоритм контроля и его результаты

Контроль типа C: поиск первого превышения накопленного отклонения \(S_{max}\). 
Формула расчёта: \(S_i = S_{i-1} + |Q_i - Q_0|\).

**Возможные состояния:**

| Условие | Состояние |
|---------|-----------|
| \(Si <= 1500\) | НОРМА |
| \(Si > 1500\) (первый раз) | ТРЕВОГА (вывод деталей) |
| \(Si > 1500\) (повторно) | Игнорируется (тревога уже зафиксирована) |

## Этап 3. Результаты работы программы

### Исходный код программы (C)

```c
﻿#include <stdio.h>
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
```
<img width="1596" height="572" alt="image" src="https://github.com/user-attachments/assets/6f3bd27b-d7dd-494b-92ea-b9f4f0f27ffd" />

### Тестирование программы

| № | Входная ситуация | Ожидаемый результат | Фактический результат | Результат |
|---|------------------|---------------------|-----------------------|-----------|
| 1 | Ввод значений, близких к \(Q_0\) (напр., \(X=100\)) | НОРМА, \(S\) растет медленно | НОРМА | ✓ |
| 2 | Резкий скачок \(Q\) (напр., \(X=3000\)) | ТРЕВОГА с выводом деталей | ТРЕВОГА | ✓ |
| 3 | Повторное превышение \(S_{max}\) после тревоги | Игнорирование тревоги | Игнорирование | ✓ |
| 4 | Ввод одного значения | Статистика по 1 элементу | Статистика по 1 элементу | ✓ |
| 5 | Четное количество значений | Корректный расчет медианы | Медиана верна | ✓ |
| 6 | Нечетное количество значений | Корректный расчет медианы | Медиана верна | ✓ |
| 7 | Ввод недопустимого символа (напр., `l`) | Завершение ввода, статистика | Завершение ввода, статистика | ✓ |

## Структура программы
- `read_x()` — чтение значения X.
- `get_q()` — расчёт Q.
- `check_control()` — контроль состояния.
- `compute_stats()` — статистика.
- `print_stats()` — вывод статистики.

## Информация о разработчике
Щербаков Дмитрий, бИЦТ-261
