#pragma once
//******************************************************************************
// Секция include
//******************************************************************************
#include <stdint.h>
#include "esp_err.h"
#include "PID.h" 
//******************************************************************************
// Секция определения констант
//******************************************************************************
#define DEFAULT_PARAM_STA_WIFI_SSID         ""
#define DEFAULT_PARAM_STA_WIFI_PASS         ""
#define DEFAULT_PARAM_AP_WIFI_SSID          "distiller_control"
#define DEFAULT_PARAM_AP_WIFI_PASS          "123456789"
#define MIN_WIFI_PASS_LEN 8
//******************************************************************************
// Секция определения типов
//******************************************************************************
typedef struct 
{
    char ssid[64];
    char pass[64];
} parameters_wifi_settings_t;

typedef struct 
{
    uint16_t zero_lvl;
    double ref_voltage;
    double ref_ESR;
} parameters_meas_220V_settings_t;

typedef enum 
{
    PARAMETERS_POSITION_FLOW_DIRECTION_ANGLE_1,
    PARAMETERS_POSITION_FLOW_DIRECTION_ANGLE_2,
    PARAMETERS_POSITION_FLOW_DIRECTION_ANGLE_3
} parameters_position_flow_direction_e;

// Параметры режима 1: дробная перегонка (сырец -> спирт)
typedef struct
{
    float P_heat_start;             // Стартовая мощность разогрева, %
    float T_col_start;              // Температура колонны для перехода к головам, °C
    float P_heads_base;             // Мощность после разогрева, %
    float P_heads_step;             // Шаг увеличения мощности голов, %
    float Time_heads_interval;      // Интервал шага мощности, сек
    float T_heads_stable;           // Цель стабилизации колонны, °C
    float T_heads_band;             // Полоса стабилизации вокруг цели, °C
    float Time_heads_stable;        // Время удержания в полосе, сек
    float T_body_end;               // Температура куба — конец тела, °C
    float T_body_jump_max;          // Макс. скачок куба за окно, °C
    float Time_body_jump_window;    // Окно контроля скачков, сек
    float P_tails;                  // Мощность хвостов, % (0 = оставить текущую)
    float T_tails_min;              // Нижняя граница конца хвостов, °C
    float T_tails_max;              // Верхняя граница / жёсткий стоп, °C
} spirit_rectification_params_t;

// Параметры режима 2: перегон браги (спирт-сырец)
typedef struct
{
    float P_heat_start;             // Мощность разогрева, %
    float dT_vapor;                 // Порог роста температуры колонны, °C
    float dt_vapor;                 // Окно детекции паров, сек
    float P_pot_distill;            // Рабочая мощность дистилляции, %
    float T_end_pot;                // Финальная температура, °C
    float T_end_source;             // 0 = куб, 1 = колонна
} wash_distillation_params_t;

// Параметры режима 3: автоклав
typedef struct
{
    float T_auto_target;            // Целевая температура, °C
    float Timer_hold;               // Выдержка, сек
    float plateau_dT;               // Порог «температура не растёт», °C
    float plateau_dt;               // Окно фиксации плато, сек
    float hysteresis;               // Гистерезис удержания, °C
    float P_heat_max;               // Мощность разогрева, %
} autoclave_mode_params_t;

// Параметры автоуправления вентилятором радиатора
// Ступени идут от горячего к холодному: T1 > T2 > T3 > T4 > T5
typedef struct
{
    float cooldown_s;               // Удержание скорости после снижения температуры, сек
    float T1;                       // Порог 1, °C
    float P1;                       // Скорость на пороге 1, %
    float T2;
    float P2;
    float T3;
    float P3;
    float T4;
    float P4;
    float T5;
    float P5;
} radiator_fan_params_t;
//******************************************************************************
// Секция определения глобальных переменных
//******************************************************************************

//******************************************************************************
// Секция прототипов глобальных функций
//******************************************************************************
void parameters_init(void);

esp_err_t load_wifi_sta_settings(parameters_wifi_settings_t *out);
esp_err_t save_wifi_sta_settings(const parameters_wifi_settings_t *in);
esp_err_t load_wifi_ap_settings(parameters_wifi_settings_t *out);
esp_err_t save_wifi_ap_settings(parameters_wifi_settings_t *in);
esp_err_t set_default_wifi_ap_settings();

esp_err_t load_column_rom_temperature_sensor(uint8_t *out_rom);
esp_err_t save_column_rom_temperature_sensor(const uint8_t *in_rom);
esp_err_t load_kube_rom_temperature_sensor(uint8_t *out_rom);
esp_err_t save_kube_rom_temperature_sensor(const uint8_t *in_rom);

esp_err_t load_calibration_220V(parameters_meas_220V_settings_t *calib);
esp_err_t save_calibration_220V(const parameters_meas_220V_settings_t *calib);

esp_err_t load_external_flow_direction(parameters_position_flow_direction_e position, uint16_t *angle);
esp_err_t save_external_flow_direction(parameters_position_flow_direction_e position, uint16_t angle);

esp_err_t load_autoclave_mode_pid_parameters(PID_t *pid);
esp_err_t save_autoclave_mode_pid_parameters(const PID_t *pid);

void get_default_spirit_rectification_params(spirit_rectification_params_t *out);
esp_err_t load_spirit_rectification_params(spirit_rectification_params_t *out);
esp_err_t save_spirit_rectification_params(const spirit_rectification_params_t *in);

void get_default_wash_distillation_params(wash_distillation_params_t *out);
esp_err_t load_wash_distillation_params(wash_distillation_params_t *out);
esp_err_t save_wash_distillation_params(const wash_distillation_params_t *in);

void get_default_autoclave_mode_params(autoclave_mode_params_t *out);
esp_err_t load_autoclave_mode_params(autoclave_mode_params_t *out);
esp_err_t save_autoclave_mode_params(const autoclave_mode_params_t *in);

void get_default_radiator_fan_params(radiator_fan_params_t *out);
esp_err_t load_radiator_fan_params(radiator_fan_params_t *out);
esp_err_t save_radiator_fan_params(const radiator_fan_params_t *in);
//******************************************************************************
// Секция определения макросов
//******************************************************************************

//******************************************************************************
// ENF OF FILE
//******************************************************************************