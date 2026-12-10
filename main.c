#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <stdio.h>
#include <stdlib.h>
#include <locale.h>
#include <string.h>
#include "processing.h"

#define TMP_NAME "q_values.tmp"   /* временный файл для расчёта медианы */

/**
 * Разбор аргументов командной строки.
 * Формат: program [имя_файла | -] [-q0 N] [-smax N] [-limit N] [-log имя] [-brief]
 * "-" означает чтение данных из stdin (тогда меню не показывается,
 * а настройки задаются только аргументами).
 *
 * @return 1 при успехе, 0 при ошибке в аргументах
 */
static int parse_args(int argc, char* argv[], Settings* cfg, char* filename, int* use_stdin) {
    int i;
    char* opt;
    char* val;
    char* end;
    double d;

    for (i = 1; i < argc; i++) {
        opt = argv[i];

        if (strcmp(opt, "-") == 0) {
            *use_stdin = 1;
        }
        else if (strcmp(opt, "-brief") == 0) {
            cfg->brief = 1;
        }
        else if (strcmp(opt, "-q0") == 0 || strcmp(opt, "-smax") == 0 ||
                 strcmp(opt, "-limit") == 0 || strcmp(opt, "-log") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Ошибка: у параметра %s нет значения\n", opt);
                return 0;
            }
            val = argv[++i];

            if (strcmp(opt, "-log") == 0) {
                strncpy(cfg->log_name, val, NAME_LEN - 1);
                cfg->log_name[NAME_LEN - 1] = '\0';
                continue;
            }

            d = strtod(val, &end);
            if (*val == '\0' || *end != '\0') {
                fprintf(stderr, "Ошибка: \"%s\" не число (параметр %s)\n", val, opt);
                return 0;
            }
            if (strcmp(opt, "-q0") == 0) {
                cfg->q0 = d;
            }
            else if (strcmp(opt, "-smax") == 0) {
                if (d <= 0.0) {
                    fprintf(stderr, "Ошибка: Smax должен быть > 0\n");
                    return 0;
                }
                cfg->smax = d;
            }
            else {
                if (d < 1.0) {
                    fprintf(stderr, "Ошибка: лимит должен быть >= 1\n");
                    return 0;
                }
                cfg->limit = (int)d;
            }
        }
        else if (opt[0] == '-') {
            fprintf(stderr, "Ошибка: неизвестный параметр %s\n", opt);
            return 0;
        }
        else {
            strncpy(filename, opt, NAME_LEN - 1);
            filename[NAME_LEN - 1] = '\0';
        }
    }
    return 1;
}

/**
 * Один полный запуск обработки: открытие источника, лог, обработка, итоги.
 *
 * @return 0 при успехе, 1 при ошибке
 */
static int run_session(const char* filename, int use_stdin, const Settings* cfg) {
    FILE* in;
    FILE* logf;
    FILE* tmp;
    Stats st;
    RunResult res;
    double median;
    int ret;

    ret = 0;
    in = NULL;
    memset(&st, 0, sizeof(st));

    if (use_stdin) {
        in = stdin;
        printf("\nЧтение данных из stdin (Ctrl+D / Ctrl+Z для завершения)...\n");
    }
    else {
        in = fopen(filename, "r");
        if (!in) {
            fprintf(stderr, "Ошибка: не удалось открыть файл \"%s\"\n", filename);
            return 1;
        }
        printf("\nЧтение данных из файла \"%s\"...\n", filename);
    }

    tmp = fopen(TMP_NAME, "w+b");
    if (!tmp) {
        fprintf(stderr, "Ошибка: не удалось создать временный файл %s\n", TMP_NAME);
        if (!use_stdin) fclose(in);
        return 1;
    }

    logf = fopen(cfg->log_name, "w");
    if (!logf) {
        fprintf(stderr, "Предупреждение: не удалось создать %s\n", cfg->log_name);
    }
    else {
        fprintf(logf, "--- Лог обработки цифрового двойника ---\n");
        fprintf(logf, "Q0 = %.2f, Smax = %.2f\n\n", cfg->q0, cfg->smax);
    }

    res = process_stream(in, cfg, logf, tmp, &st);

    if (!use_stdin) fclose(in);

    if (res.input_error || res.io_error) ret = 1;

    if (res.processed == 0) {
        fprintf(stderr, "Нет данных для обработки.\n");
        if (logf) fclose(logf);
        fclose(tmp);
        remove(TMP_NAME);
        return ret;
    }

    finalize_stats(&st);
    if (!res.io_error && compute_median_from_file(tmp, st.count, &median)) {
        st.median = median;
    }
    else {
        fprintf(stderr, "Предупреждение: медиана не вычислена, показано среднее.\n");
        st.median = st.mean;
    }
    fclose(tmp);
    remove(TMP_NAME);

    print_stats(&st);
    if (res.skipped > 0) {
        printf("Пропущено некорректных значений (X < 0): %d\n", res.skipped);
    }
    printf("\nИтоговое состояние процесса: %s\n", res.alarm ? "ТРЕВОГА" : "НОРМА");

    if (logf) {
        fprintf(logf, "\n--- Итог ---\n");
        fprintf(logf, "Измерений: %d (пропущено: %d)\n", res.processed, res.skipped);
        fprintf(logf, "Состояние: %s\n", res.alarm ? "ТРЕВОГА" : "НОРМА");
        fclose(logf);
        printf("Подробный лог сохранён в %s\n", cfg->log_name);
    }

    return ret;
}

/**
 * Читает пункт меню из stdin.
 *
 * @return номер пункта, -1 при нечисловом вводе, -2 при конце ввода
 */
static int read_choice(void) {
    char buf[32];
    int c;

    if (!fgets(buf, sizeof(buf), stdin)) return -2;
    if (sscanf(buf, "%d", &c) != 1) return -1;
    return c;
}

/**
 * Печатает главное меню и текущие параметры.
 */
static void print_menu(const char* filename, const Settings* cfg) {
    printf("\n=========== ГЛАВНОЕ МЕНЮ ===========\n");
    printf("Источник: файл \"%s\"\n", filename);
    printf("Q0 = %.2f, Smax = %.2f, лимит = %d, вывод: %s, лог: %s\n",
        cfg->q0, cfg->smax, cfg->limit, cfg->brief ? "краткий" : "построчный", cfg->log_name);
    printf("  1 - Настроить Q0 и Smax\n");
    printf("  2 - Выбрать источник данных (файл)\n");
    printf("  3 - Дополнительные настройки (лог, формат вывода, лимит)\n");
    printf("  4 - Запустить обработку\n");
    printf("  5 - Повторить с другими настройками (Q0/Smax + запуск)\n");
    printf("  0 - Выход\n");
    printf("Ваш выбор: ");
}

/**
 * Выбор файла-источника.
 */
static void choose_source(char* filename) {
    char buf[NAME_LEN];
    int c;

    printf("\nИсточник данных:\n");
    printf("  1 - файл input.txt\n");
    printf("  2 - указать имя файла\n");
    printf("(stdin: запуск программы с аргументом \"-\", см. README)\n");
    printf("Ваш выбор: ");
    c = read_choice();

    if (c == 1) {
        strcpy(filename, "input.txt");
    }
    else if (c == 2) {
        printf("Введите имя файла: ");
        if (fgets(buf, sizeof(buf), stdin)) {
            buf[strcspn(buf, "\r\n")] = '\0';
            if (buf[0] != '\0') strcpy(filename, buf);
        }
    }
    else {
        fprintf(stderr, "Источник не изменён.\n");
    }
}

/**
 * Главная функция: приветствие, разбор аргументов, меню или потоковый режим.
 */
int main(int argc, char* argv[]) {
    Settings cfg;
    char filename[NAME_LEN];
    int use_stdin;
    int choice;
    int running;

    setlocale(LC_ALL, "");

    cfg = default_settings();
    strcpy(filename, "input.txt");
    use_stdin = 0;
    running = 1;

    printf("=== ЦИФРОВОЙ ДВОЙНИК ЭНЕРГЕТИЧЕСКОЙ УСТАНОВКИ ===\n");
    printf("Вариант A30. Контроль процесса по накопленному отклонению.\n");

    if (!parse_args(argc, argv, &cfg, filename, &use_stdin)) {
        return 1;
    }

    /* stdin занят данными, поэтому меню не нужно: настройки только из аргументов */
    if (use_stdin) {
        return run_session(filename, 1, &cfg);
    }

    while (running) {
        print_menu(filename, &cfg);
        choice = read_choice();

        switch (choice) {
        case 1:
            cfg = input_settings(cfg);
            break;
        case 2:
            choose_source(filename);
            break;
        case 3:
            cfg = input_extra_settings(cfg);
            break;
        case 4:
            run_session(filename, 0, &cfg);
            break;
        case 5:
            cfg = input_settings(cfg);
            run_session(filename, 0, &cfg);
            break;
        case 0:
        case -2:
            running = 0;
            break;
        default:
            fprintf(stderr, "Неизвестный пункт меню.\n");
            break;
        }
    }

    printf("\nЗавершение работы.\n");
    return 0;
}
