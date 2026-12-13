#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <locale.h>

#define MAX_TICKS 20

/*
 * Спецификация: get_comp_id
 * Вход: code — строковый идентификатор компонента ("DBS", "IOP", "SRV").
 * Выход: внутренний индекс компонента (0, 1, 2) или -1 при неизвестном коде.
 */
int get_comp_id(const char* code) {
    if (strcmp(code, "DBS") == 0) return 0;
    if (strcmp(code, "IOP") == 0) return 1;
    if (strcmp(code, "SRV") == 0) return 2;
    return -1;
}

/*
 * Спецификация: read_data
 * Вход: input — строка телеметрии; data — матрица значений; max_t — указатель на максимальный такт.
 * Выход: заполняет матрицу data корректными значениями X из [0, 100] и обновляет max_t.
 */
void read_data(const char* input, double data[3][MAX_TICKS + 1], int* max_t) {
    char buf[1024];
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
            printf("Пропущена запись с неизвестным компонентом: %s\n", code);
        }
        else if (*end_t != '\0' || *end_v != '\0' || t < 1 || t > MAX_TICKS || val < 0.0 || val > 100.0) {
            printf("Пропущена некорректная запись для компонента: %s\n", code);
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

/*
 * Спецификация: calc_q
 * Вход: prev_x — значение X[i-k]; curr_x — значение X[i]; q_out — указатель на результат Q.
 * Выход: 1 при успешном расчете Q, 0 при недопустимом делении (prev_x <= 0).
 */
int calc_q(double prev_x, double curr_x, double* q_out) {
    if (prev_x <= 0.0) {
        return 0;
    }
    *q_out = 100.0 * (curr_x - prev_x) / prev_x;
    return 1;
}

/*
 * Спецификация: check_control
 * Вход: q — темп прироста Q[i]; l_thresh — порог L; d_div — делитель D.
 * Выход: 1 при превышении |Q|/D порога L (отклонение), 0 — норма (или при D <= 0).
 */
int check_control(double q, double l_thresh, double d_div) {
    if (d_div <= 0.0) return 0;
    double z = fabs(q) / d_div;
    return (z > l_thresh) ? 1 : 0;
}

/*
 * Спецификация: check_incident
 * Вход: states — массив состояний трех компонентов (0 — норма, 1 — отклонение).
 * Выход: 1 при наличии отклонения хотя бы у одного компонента (S_DBS || S_IOP || S_SRV), иначе 0.
 */
int check_incident(const int states[3]) {
    return (states[0] || states[1] || states[2]) ? 1 : 0;
}

/*
 * Спецификация: run_analysis
 * Вход: input — строка данных; k_shift — сдвиг k; l_thresh — порог L; d_div — делитель D.
 * Выход: выполняет полный цикл расчета по тактам и выводит таблицу состояний в консоль.
 */
void run_analysis(const char* input, int k_shift, double l_thresh, double d_div) {
    double data[3][MAX_TICKS + 1];
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j <= MAX_TICKS; j++) {
            data[i][j] = -1.0;
        }
    }

    printf("\n== РЕЗУЛЬТАТЫ АНАЛИЗА (k = %d, L = %.2f, D = %.1f) ==\n", k_shift, l_thresh, d_div);
    int max_t = 0;
    read_data(input, data, &max_t);
    printf("\n");

    int incidents = 0;
    const char* names[3] = { "DBS", "IOP", "SRV" };

    for (int t = 1; t <= max_t; t++) {
        int states[3] = { 0, 0, 0 };
        for (int c = 0; c < 3; c++) {
            if (t > k_shift && data[c][t] >= 0.0 && data[c][t - k_shift] >= 0.0) {
                double q = 0.0;
                if (calc_q(data[c][t - k_shift], data[c][t], &q)) {
                    states[c] = check_control(q, l_thresh, d_div);
                }
            }
        }

        int incident = check_incident(states);
        if (incident) incidents++;

        printf("Такт t = %d: ", t);
        for (int c = 0; c < 3; c++) {
            printf("%s: %s ", names[c], states[c] ? "отклонение" : "норма");
        }
        printf("=> Статус: %s\n", incident ? "ФИКСАЦИЯ ИНЦИДЕНТА" : "инцидента нет");
    }

    printf("\nИТОГ: количество инцидентов: %d\n\n", incidents);
}

/*
 * Спецификация: main
 * Точка входа программы: настройка русской локали и интерактивное меню управления режимами.
 */
int main(void) {
    setlocale(LC_ALL, "Russian");

    int k_shift = 3;
    double l_thresh = 1.5;
    double d_div = 20.0;
    const char* default_test = "IOP,2,53.6,SRV,4,31.6,SRV,3,32.4,DBS,2,46.0,ZZZ,2,76.0,DBS,4,47.0,SRV,2,33.1,IOP,1,55.6,DBS,1,45.5,SRV,5,30.9,DBS,5,52.9,SRV,1,33.9,ZZZ,5,79.0,IOP,5,53.0,IOP,3,57.0,IOP,4,55.0,DBS,3,46.5";

    int choice = 0;
    char input[1024];

    while (1) {
        printf("=== Система контроля облачной инфраструктуры (Вариант 23) ===\n");
        printf("Текущие параметры: сдвиг k = %d, порог L = %.2f, делитель D = %.1f\n", k_shift, l_thresh, d_div);
        printf("1. Запустить анализ на тестовом наборе\n");
        printf("2. Ввести свою строку телеметрии\n");
        printf("3. Настроить параметры режима (k, L, D)\n");
        printf("0. Выход\n");
        printf("Выберите пункт меню: ");

        if (scanf("%d", &choice) != 1) {
            while (getchar() != '\n');
            printf("Ошибка ввода. Повторите попытку.\n\n");
            continue;
        }
        while (getchar() != '\n');

        if (choice == 0) {
            break;
        }
        else if (choice == 1) {
            run_analysis(default_test, k_shift, l_thresh, d_div);
        }
        else if (choice == 2) {
            printf("Введите строку телеметрии:\n> ");
            if (fgets(input, sizeof(input), stdin) != NULL) {
                input[strcspn(input, "\r\n")] = '\0';
                run_analysis(input, k_shift, l_thresh, d_div);
            }
        }
        else if (choice == 3) {
            printf("Введите новый сдвиг k (от 1 до 10): ");
            int new_k;
            if (scanf("%d", &new_k) == 1 && new_k >= 1 && new_k <= 10) {
                k_shift = new_k;
            }
            else {
                printf("Некорректное значение k.\n");
            }
            while (getchar() != '\n');

            printf("Введите новый порог L (> 0): ");
            double new_l;
            if (scanf("%lf", &new_l) == 1 && new_l > 0.0) {
                l_thresh = new_l;
            }
            else {
                printf("Некорректное значение L.\n");
            }
            while (getchar() != '\n');

            printf("Введите новый делитель D (> 0): ");
            double new_d;
            if (scanf("%lf", &new_d) == 1 && new_d > 0.0) {
                d_div = new_d;
            }
            else {
                printf("Некорректное значение D.\n");
            }
            while (getchar() != '\n');
            printf("Параметры обновлены.\n\n");
        }
        else {
            printf("Неизвестный пункт меню.\n\n");
        }
    }

    return 0;
}
