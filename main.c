#include <stdio.h>
#include <stdlib.h>
#include <locale.h>
#include <string.h>
#include "processing.h"

#define MAX_MEASUREMENTS 1000

int main(int argc, char* argv[]) {
    setlocale(LC_ALL, "");

    double q0 = 350.0;
    double smax = 1500.0;
    double s_current = 0.0;
    int alarm_already = 0;
    State current_state = STATE_NORMAL;

    double Q[MAX_MEASUREMENTS];
    int n = 0;
    Stats stats = { 0 };

    FILE* in = NULL;
    FILE* logf = NULL;
    int use_stdin = 0;

    printf("=== ЦИФРОВОЙ ДВОЙНИК ЭНЕРГЕТИЧЕСКОЙ УСТАНОВКИ ===\n");
    printf("Вариант A30\n\n");

    /* ----- Меню ----- */
    printf("Выберите источник данных:\n");
    printf("  1 - файл input.txt\n");
    printf("  2 - указать имя файла\n");
    printf("  3 - стандартный ввод (stdin)\n");
    printf("Ваш выбор [1]: ");

    char choice_buf[32];
    int choice = 1;
    if (fgets(choice_buf, sizeof(choice_buf), stdin)) {
        sscanf(choice_buf, "%d", &choice);
    }

    char filename[256] = "input.txt";

    if (choice == 2) {
        printf("Введите имя файла: ");
        if (fgets(filename, sizeof(filename), stdin)) {
            filename[strcspn(filename, "\n")] = 0;
        }
    }
    else if (choice == 3 || (argc > 1 && strcmp(argv[1], "-") == 0)) {
        use_stdin = 1;
    }
    else if (argc > 1) {
        strncpy(filename, argv[1], sizeof(filename) - 1);
    }

    /* Настройки */
    if (!input_settings(&q0, &smax)) {
        fprintf(stderr, "Ошибка ввода настроек. Завершение.\n");
        return 1;
    }

    /* Открытие входного потока */
    if (use_stdin) {
        in = stdin;
        printf("\nЧтение данных из stdin (вводите числа, Ctrl+D / Ctrl+Z для завершения)...\n");
    }
    else {
        in = fopen(filename, "r");
        if (!in) {
            fprintf(stderr, "Ошибка: не удалось открыть файл \"%s\"\n", filename);
            return 1;
        }
        printf("\nЧтение данных из файла \"%s\"...\n", filename);
    }

    /* Лог-файл */
    logf = fopen("log.txt", "w");
    if (!logf) {
        fprintf(stderr, "Предупреждение: не удалось создать log.txt\n");
    }
    else {
        fprintf(logf, "--- Лог обработки цифрового двойника ---\n");
        fprintf(logf, "Q0 = %.2f, Smax = %.2f\n\n", q0, smax);
    }

    printf("\n--- Начало обработки ---\n");
    printf("%-10s %-12s %-12s %-10s\n", "X", "Q", "S_накоп", "Состояние");
    printf("------------------------------------------------\n");

    double x;
    while (fscanf(in, "%lf", &x) == 1) {
        if (n >= MAX_MEASUREMENTS) {
            printf("Достигнут лимит измерений (%d).\n", MAX_MEASUREMENTS);
            if (logf) fprintf(logf, "Достигнут лимит измерений.\n");
            break;
        }

        /* Предупреждение при отрицательной мощности */
        if (x < 0.0) {
            printf("ВНИМАНИЕ: X = %.2f < 0 (вне области определения модели)\n", x);
            if (logf) fprintf(logf, "ВНИМАНИЕ: X = %.2f < 0\n", x);
        }

        double q = get_q(x);
        Q[n] = q;

        /* Контроль */
        current_state = check_control(q, &s_current, q0, smax, &alarm_already);

        /* Потоковая статистика */
        update_stats_streaming(&stats, q);

        /* Вывод на каждом шаге */
        const char* state_str = (current_state == STATE_ALARM) ? "ТРЕВОГА" : "НОРМА";
        printf("%-10.2f %-12.4f %-12.2f %-10s\n", x, q, s_current, state_str);

        if (logf) {
            fprintf(logf, "X=%.2f -> Q=%.4f  S=%.2f  %s\n",
                x, q, s_current, state_str);
        }

        // Выводим сообщение "ПЕРВАЯ ТРЕВОГА" только один раз
        static int first_alarm_printed = 0;

        if (current_state == STATE_ALARM && !first_alarm_printed) {
            printf("!!! ПЕРВАЯ ТРЕВОГА: накопленное отклонение %.2f > %.2f !!!\n",
                s_current, smax);
            if (logf) {
                fprintf(logf, "!!! ПЕРВАЯ ТРЕВОГА: S=%.2f > Smax=%.2f !!!\n",
                    s_current, smax);
            }
            first_alarm_printed = 1;
        }

        n++;
    }

    if (!use_stdin && in) fclose(in);

    if (n == 0) {
        printf("Нет данных для обработки.\n");
        if (logf) fclose(logf);
        return 0;
    }

    /* Финальный расчёт медианы и СКО */
    finalize_stats(&stats, Q, n);

    /* Итоговый вывод */
    print_stats(&stats);

    printf("\nИтоговое состояние процесса: %s\n",
        alarm_already ? "ТРЕВОГА" : "НОРМА");

    if (logf) {
        fprintf(logf, "\n--- Итог ---\n");
        fprintf(logf, "Измерений: %d\n", n);
        fprintf(logf, "Состояние: %s\n", alarm_already ? "ТРЕВОГА" : "НОРМА");
        fclose(logf);
        printf("Подробный лог сохранён в log.txt\n");
    }

    return 0;
}