#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <locale.h>

#define MAX_TICKS 10
#define K_SHIFT 3
#define L_THRESH 1.5
#define D_DIV 20.0

/*
 * Спецификация: get_comp_id
 * Вход: code — строковый код компонента ("DBS", "IOP", "SRV").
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
 * Вход: input — строка телеметрии; data — матрица значений; max_t — указатель на макс. такт.
 * Выход: заполняет матрицу data валидными значениями X из [0, 100] и обновляет max_t.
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
 * Вход: q — темп прироста Q[i].
 * Выход: 1 при превышении нормированным отклонением |Q|/D порога L (отклонение), 0 — норма.
 */
int check_control(double q) {
    double z = fabs(q) / D_DIV;
    return (z > L_THRESH) ? 1 : 0;
}

/*
 * Спецификация: main
 * Точка входа: настройка локали, ввод телеметрии, расчет показателей и вывод отчета.
 */
int main(void) {
    setlocale(LC_ALL, "Russian");

    double data[3][MAX_TICKS + 1];
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j <= MAX_TICKS; j++) {
            data[i][j] = -1.0;
        }
    }

    char input[1024];
    const char* default_test = "IOP,2,53.6,SRV,4,31.6,SRV,3,32.4,DBS,2,46.0,ZZZ,2,76.0,DBS,4,47.0,SRV,2,33.1,IOP,1,55.6,DBS,1,45.5,SRV,5,30.9,DBS,5,52.9,SRV,1,33.9,ZZZ,5,79.0,IOP,5,53.0,IOP,3,57.0,IOP,4,55.0,DBS,3,46.5";

    printf("=== Система контроля облачной инфраструктуры (Вариант 23) ===\n");
    printf("Введите строку телеметрии (или нажмите Enter для запуска теста):\n> ");

    if (fgets(input, sizeof(input), stdin) != NULL) {
        input[strcspn(input, "\r\n")] = '\0';
    }
    if (strlen(input) == 0) {
        strcpy(input, default_test);
    }

    printf("\n== РЕЗУЛЬТАТЫ ПРОГРАММЫ (КТ1) ==\n");
    int max_t = 0;
    read_data(input, data, &max_t);
    printf("\n");

    int incidents = 0;
    const char* names[3] = { "DBS", "IOP", "SRV" };

    for (int t = 1; t <= max_t; t++) {
        int states[3] = { 0, 0, 0 };
        for (int c = 0; c < 3; c++) {
            if (t > K_SHIFT && data[c][t] >= 0.0 && data[c][t - K_SHIFT] >= 0.0) {
                double q = 0.0;
                if (calc_q(data[c][t - K_SHIFT], data[c][t], &q)) {
                    states[c] = check_control(q);
                }
            }
        }

        int incident = (states[0] || states[1] || states[2]) ? 1 : 0;
        if (incident) incidents++;

        printf("Такт t = %d: ", t);
        for (int c = 0; c < 3; c++) {
            printf("%s: %s ", names[c], states[c] ? "отклонение" : "норма");
        }
        printf("=> Статус: %s\n", incident ? "ФИКСАЦИЯ ИНЦИДЕНТА" : "инцидента нет");
    }

    printf("\nИТОГ: количество инцидентов: %d\n", incidents);
    return 0;
}
