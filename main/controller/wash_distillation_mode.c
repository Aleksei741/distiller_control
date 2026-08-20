//******************************************************************************
//include
//******************************************************************************
#include "wash_distillation_mode.h"
#include <string.h>
#include <ten_ctrl.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
//******************************************************************************
// Constants
//******************************************************************************
#define VAPOR_SAMPLES 20
//******************************************************************************
// Type
//******************************************************************************

//******************************************************************************
// Variables
//******************************************************************************
//------------------------------------------------------------------------------
// Global
//------------------------------------------------------------------------------

//------------------------------------------------------------------------------
// Local Variable
//------------------------------------------------------------------------------
static char *TAG = "[wash_distillation]";

static SemaphoreHandle_t g_mutex = NULL;
static bool was_active = false;
static wash_stage_e stage = WASH_STAGE_IDLE;
static wash_distillation_params_t params;
static float current_power = 0.0f;
static uint32_t stage_start_ms = 0;
static uint32_t flags = 0;

static float vapor_buf[VAPOR_SAMPLES];
static uint8_t vapor_n = 0;
static uint8_t vapor_i = 0;
static uint32_t vapor_last_ms = 0;
//------------------------------------------------------------------------------
// Local Class
//------------------------------------------------------------------------------

//******************************************************************************
// Function prototype
//******************************************************************************
static bool wash_distillation_mode_init(void);
static uint8_t clamp_power(float p);
static void apply_heater(dc_status_t *status, float power);
static void enter_stage(wash_stage_e next, uint32_t now);
static void clamp_params(wash_distillation_params_t *p);
static void vapor_reset(void);
static bool vapor_detected(float t_col, uint32_t now, const wash_distillation_params_t *p);
//******************************************************************************
// Function
//******************************************************************************
void wash_distillation_mode_reset(void)
{
    was_active = false;
    stage = WASH_STAGE_IDLE;
    current_power = 0.0f;
    flags = 0;
    vapor_reset();
    heater_set_power(0);
}
//------------------------------------------------------------------------------
void wash_distillation_mode_get_params(wash_distillation_params_t *out)
{
    if(out == NULL)
        return;

    if(!wash_distillation_mode_init())
        return;

    if(xSemaphoreTake(g_mutex, portMAX_DELAY))
    {
        memcpy(out, &params, sizeof(wash_distillation_params_t));
        xSemaphoreGive(g_mutex);
    }
}
//------------------------------------------------------------------------------
void wash_distillation_mode_set_params(const wash_distillation_params_t *in)
{
    if(in == NULL)
        return;

    if(!wash_distillation_mode_init())
        return;

    wash_distillation_params_t tmp;
    memcpy(&tmp, in, sizeof(tmp));
    clamp_params(&tmp);

    if(xSemaphoreTake(g_mutex, portMAX_DELAY))
    {
        memcpy(&params, &tmp, sizeof(params));
        xSemaphoreGive(g_mutex);
    }

    save_wash_distillation_params(&tmp);
    ESP_LOGI(TAG, "Parameters saved");
}
//------------------------------------------------------------------------------
void wash_distillation_mode_process(dc_status_t* status)
{
    if(status == NULL)
        return;

    if(status->mode != DC_MODE_WASH_DISTILLATION)
    {
        if(was_active)
        {
            heater_set_power(0);
            was_active = false;
            stage = WASH_STAGE_IDLE;
            current_power = 0.0f;
            flags = 0;
            vapor_reset();
        }
        return;
    }

    if(!wash_distillation_mode_init())
        return;

    uint32_t now = pdTICKS_TO_MS(xTaskGetTickCount());
    wash_distillation_params_t p;

    if(xSemaphoreTake(g_mutex, portMAX_DELAY))
    {
        memcpy(&p, &params, sizeof(p));
        xSemaphoreGive(g_mutex);
    }
    else
        return;

    if(!was_active)
    {
        was_active = true;
        flags = 0;
        vapor_reset();
        current_power = p.P_heat_start;
        enter_stage(WASH_STAGE_HEAT, now);
        ESP_LOGI(TAG, "Start HEAT, power=%.1f", current_power);
    }

    float t_end_meas = (p.T_end_source >= 0.5f) ?
        status->temperature_column : status->temperature_kube;

    switch(stage)
    {
        case WASH_STAGE_HEAT:
            apply_heater(status, current_power);
            status->working_setpoint = 0.0f;
            if(vapor_detected(status->temperature_column, now, &p))
            {
                current_power = p.P_pot_distill;
                enter_stage(WASH_STAGE_DISTILL, now);
                ESP_LOGI(TAG, "HEAT -> DISTILL, power=%.1f T_col=%.2f",
                    current_power, status->temperature_column);
            }
            break;

        case WASH_STAGE_DISTILL:
            apply_heater(status, current_power);
            status->working_setpoint = p.T_end_pot;
            if(t_end_meas >= p.T_end_pot)
            {
                current_power = 0.0f;
                flags |= DC_STATUS_FLAG_FINISHED;
                enter_stage(WASH_STAGE_DONE, now);
                apply_heater(status, 0.0f);
                ESP_LOGI(TAG, "DISTILL -> DONE, T_end=%.2f", t_end_meas);
            }
            break;

        case WASH_STAGE_DONE:
            apply_heater(status, 0.0f);
            flags |= DC_STATUS_FLAG_FINISHED;
            status->working_setpoint = 0.0f;
            break;

        default:
            apply_heater(status, 0.0f);
            break;
    }

    status->stage = (uint8_t)stage;
    status->stage_elapsed_ms = now - stage_start_ms;
    status->stage_remain_ms = 0;
    status->flags = flags;
}

//------------------------------------------------------------------------------
//------------------------------------------------------------------------------
// Local Function
//------------------------------------------------------------------------------
static bool wash_distillation_mode_init(void)
{
    if(g_mutex != NULL)
        return true;

    g_mutex = xSemaphoreCreateMutex();
    if(g_mutex == NULL)
    {
        ESP_LOGE(TAG, "Failed to create mutex");
        return false;
    }

    if(load_wash_distillation_params(&params) != ESP_OK)
    {
        ESP_LOGW(TAG, "Using default wash distillation parameters");
        get_default_wash_distillation_params(&params);
        save_wash_distillation_params(&params);
    }
    clamp_params(&params);
    return true;
}
//------------------------------------------------------------------------------
static uint8_t clamp_power(float p)
{
    if(p < 0.0f) p = 0.0f;
    if(p > 100.0f) p = 100.0f;
    return (uint8_t)(p + 0.5f);
}
//------------------------------------------------------------------------------
static void apply_heater(dc_status_t *status, float power)
{
    uint8_t pw = clamp_power(power);
    current_power = (float)pw;
    status->ten_power = current_power;
    heater_set_power(pw);
}
//------------------------------------------------------------------------------
static void enter_stage(wash_stage_e next, uint32_t now)
{
    stage = next;
    stage_start_ms = now;
}
//------------------------------------------------------------------------------
static void clamp_params(wash_distillation_params_t *p)
{
    if(p->P_heat_start < 0.0f) p->P_heat_start = 0.0f;
    if(p->P_heat_start > 100.0f) p->P_heat_start = 100.0f;
    if(p->dT_vapor < 0.1f) p->dT_vapor = 0.1f;
    if(p->dt_vapor < 1.0f) p->dt_vapor = 1.0f;
    if(p->P_pot_distill < 0.0f) p->P_pot_distill = 0.0f;
    if(p->P_pot_distill > 100.0f) p->P_pot_distill = 100.0f;
    if(p->T_end_source < 0.0f) p->T_end_source = 0.0f;
    if(p->T_end_source > 1.0f) p->T_end_source = 1.0f;
}
//------------------------------------------------------------------------------
static void vapor_reset(void)
{
    vapor_n = 0;
    vapor_i = 0;
    vapor_last_ms = 0;
    memset(vapor_buf, 0, sizeof(vapor_buf));
}
//------------------------------------------------------------------------------
static bool vapor_detected(float t_col, uint32_t now, const wash_distillation_params_t *p)
{
    uint32_t period_ms = (uint32_t)((p->dt_vapor / (float)VAPOR_SAMPLES) * 1000.0f);
    if(period_ms < 200)
        period_ms = 200;

    if(vapor_last_ms != 0 && (now - vapor_last_ms) < period_ms)
        return false;

    vapor_last_ms = now;
    vapor_buf[vapor_i] = t_col;
    vapor_i = (uint8_t)((vapor_i + 1) % VAPOR_SAMPLES);
    if(vapor_n < VAPOR_SAMPLES)
        vapor_n++;

    if(vapor_n < VAPOR_SAMPLES)
        return false;

    float t_ago = vapor_buf[vapor_i];
    float dT = t_col - t_ago;
    if(dT >= p->dT_vapor && t_col > 25.0f)
    {
        ESP_LOGI(TAG, "Vapor detected dT=%.2f T_col=%.2f", dT, t_col);
        return true;
    }
    return false;
}
//------------------------------------------------------------------------------
