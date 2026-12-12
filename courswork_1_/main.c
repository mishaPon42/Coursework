#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <locale.h>

#define MAX_TICKS 50

int get_comp_id(const char* code) {
    if (strcmp(code, "DBS") == 0) return 0;
    if (strcmp(code, "IOP") == 0) return 1;
    if (strcmp(code, "SRV") == 0) return 2;
    return -1;
}

void init_data(double data[3][MAX_TICKS + 1]) {
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j <= MAX_TICKS; j++) {
            data[i][j] = -1.0;
        }
    }
}

void read_data(const char* input, double data[3][MAX_TICKS + 1], int* max_t) {
    char buf[2048];
    strncpy(buf, input, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    char* token = strtok(buf, ",");
    while (token != NULL) {
        char code[16];
        strncpy(code, token, sizeof(code) - 1);
        code[sizeof(code) - 1] = '\0';

        char* t_str = strtok(NULL, ",");
        char* v_str = strtok(NULL, ",");
        if (!t_str || !v_str) break;

        char* end_t;
        char* end_v;
        long t = strtol(t_str, &end_t, 10);
        double val = strtod(v_str, &end_v);

        int id = get_comp_id(code);
        if (id == -1) {
            printf("[Предупреждение] Пропущен неизвестный компонент: %s\n", code);
        }
        else if (*end_t != '\0' || *end_v != '\0' || t < 1 || t > MAX_TICKS || val < 0.0 || val > 100.0) {
            printf("[Предупреждение] Пропущена некорректная запись для компонента: %s\n", code);
        }
        else {
            data[id][t] = val;
            if ((int)t > *max_t) {
                *max_t = (int)t;
            }
        }
        token = strtok(NULL, ",");
    }
}

int calc_q(double prev_x, double curr_x, double* q_out) {
    if (prev_x < 0.0 || curr_x < 0.0) {
        return -1;
    }
    if (fabs(prev_x) < 1e-9) {
        return 0;
    }
    *q_out = 100.0 * (curr_x - prev_x) / prev_x;
    return 1;
}

int check_control(double q, double d_div, double l_thresh) {
    if (fabs(d_div) < 1e-9) {
        return 0;
    }
    double z = fabs(q) / d_div;
    return (z > l_thresh) ? 1 : 0;
}

int check_incident(const int states[3]) {
    return (states[0] || states[1] || states[2]) ? 1 : 0;
}

void print_results(double data[3][MAX_TICKS + 1], int max_t, int k, double d_div, double l_thresh) {
    int incidents = 0;

    printf("\n== РЕЗУЛЬТАТЫ КОНТРОЛЯ (k = %d, L = %.2f, D = %.2f) ==\n", k, l_thresh, d_div);

    if (max_t == 0) {
        printf("Нет корректных данных для обработки.\n");
        return;
    }

    printf("+------+----------------------+----------------------+----------------------+------------------+\n");
    printf("| Такт |         DBS          |         IOP          |         SRV          |      Статус      |\n");
    printf("+------+----------------------+----------------------+----------------------+------------------+\n");

    for (int t = 1; t <= max_t; t++) {
        int states[3] = { 0, 0, 0 };
        char cells[3][32];

        for (int c = 0; c < 3; c++) {
            if (t <= k) {
                snprintf(cells[c], sizeof(cells[c]), "нет истории (t<=k)");
            }
            else {
                double q = 0.0;
                int status = calc_q(data[c][t - k], data[c][t], &q);

                if (status == -1) {
                    snprintf(cells[c], sizeof(cells[c]), "пропуск данных");
                }
                else if (status == 0) {
                    snprintf(cells[c], sizeof(cells[c]), "ошибка: X[t-%d]=0", k);
                }
                else {
                    states[c] = check_control(q, d_div, l_thresh);
                    snprintf(cells[c], sizeof(cells[c]), "%s (%+.1f%%)", states[c] ? "ОТКЛ." : "норма", q);
                }
            }
        }

        int incident = check_incident(states);
        if (incident) incidents++;

        printf("|  %-3d | %-20s | %-20s | %-20s | %-16s |\n",
            t, cells[0], cells[1], cells[2], incident ? "ИНЦИДЕНТ!" : "инцидента нет");
    }

    printf("+------+----------------------+----------------------+----------------------+------------------+\n");
    printf("ИТОГ: зафиксировано инцидентов: %d\n", incidents);
}

int main(void) {
    setlocale(LC_ALL, "Russian");

    double data[3][MAX_TICKS + 1];
    char input[2048];
    const char* default_test = "IOP,2,53.6,SRV,4,31.6,SRV,3,32.4,DBS,2,46.0,ZZZ,2,76.0,DBS,4,47.0,SRV,2,33.1,IOP,1,55.6,DBS,1,45.5,SRV,5,30.9,DBS,5,52.9,SRV,1,33.9,ZZZ,5,79.0,IOP,5,53.0,IOP,3,57.0,IOP,4,55.0,DBS,3,46.5";

    int k = 3;
    double l_thresh = 1.5;
    double d_div = 20.0;
    int choice = -1;

    do {
        printf("\n=== Система контроля облачной инфраструктуры (Вариант 23) ===\n");
        printf("Текущие параметры: сдвиг k = %d | порог L = %.2f | делитель D = %.2f\n", k, l_thresh, d_div);
        printf("1. Запустить на тестовом наборе\n");
        printf("2. Ввести строку телеметрии вручную\n");
        printf("3. Изменить параметры контроля (k, L, D)\n");
        printf("0. Выход\n");
        printf("Выберите действие: ");

        if (scanf("%d", &choice) != 1) {
            while (getchar() != '\n');
            choice = -1;
            continue;
        }
        while (getchar() != '\n');

        if (choice == 1) {
            init_data(data);
            int max_t = 0;
            printf("\n");
            read_data(default_test, data, &max_t);
            print_results(data, max_t, k, d_div, l_thresh);
        }
        else if (choice == 2) {
            init_data(data);
            int max_t = 0;
            printf("\nВведите строку телеметрии (формат Код,Такт,Значение,...):\n> ");
            if (fgets(input, sizeof(input), stdin) != NULL) {
                input[strcspn(input, "\r\n")] = '\0';
                printf("\n");
                read_data(input, data, &max_t);
                print_results(data, max_t, k, d_div, l_thresh);
            }
        }
        else if (choice == 3) {
            int new_k;
            double new_l, new_d;

            printf("Введите сдвиг k (от 1 до %d): ", MAX_TICKS - 1);
            if (scanf("%d", &new_k) == 1 && new_k >= 1 && new_k < MAX_TICKS) k = new_k;
            else printf("Некорректное значение k.\n");
            while (getchar() != '\n');

            printf("Введите критический порог L (> 0): ");
            if (scanf("%lf", &new_l) == 1 && new_l > 0.0) l_thresh = new_l;
            else printf("Некорректное значение L.\n");
            while (getchar() != '\n');

            printf("Введите делитель D (> 0): ");
            if (scanf("%lf", &new_d) == 1 && new_d > 0.0) d_div = new_d;
            else printf("Некорректное значение D.\n");
            while (getchar() != '\n');
        }
    } while (choice != 0);

    return 0;
}
