//******************************************************************************
//include
//******************************************************************************
#include "spirit_rectification_mode.h"
#include <math.h>
#include <string.h>
#include <ten_ctrl.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
//******************************************************************************
// Constants
//******************************************************************************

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
static char *TAG = "[spirit_rectification]";

static SemaphoreHandle_t g_mutex = NULL;
static bool was_active = false;
static spirit_stage_e stage = SPIRIT_STAGE_IDLE;
static spirit_rectification_params_t params;
static float current_power = 0.0f;
static uint32_t stage_start_ms = 0;
static uint32_t last_heads_step_ms = 0;
static uint32_t heads_stable_since_ms = 0;
static uint32_t body_window_start_ms = 0;
static float body_window_t_kube = 0.0f;
static bool body_jump = false;
static uint32_t flags = 0;
//------------------------------------------------------------------------------
// Local Class
//------------------------------------------------------------------------------

//******************************************************************************
// Function prototype
//******************************************************************************
static bool spirit_rectification_mode_init(void);
static uint8_t clamp_power(float p);
static void apply_heater(dc_status_t *status, float power);
static void enter_stage(spirit_stage_e next, uint32_t now);
static void clamp_params(spirit_rectification_params_t *p);
//******************************************************************************
// Function
//******************************************************************************
void spirit_rectification_mode_reset(void)
{
    was_active = false;
    stage = SPIRIT_STAGE_IDLE;
    current_power = 0.0f;
    flags = 0;
    heads_stable_since_ms = 0;
    body_jump = false;
    heater_set_power(0);
}
//------------------------------------------------------------------------------
void spirit_rectification_mode_get_params(spirit_rectification_params_t *out)
{
    if(out == NULL)
        return;

    if(!spirit_rectification_mode_init())
        return;

    if(xSemaphoreTake(g_mutex, portMAX_DELAY))
    {
        memcpy(out, &params, sizeof(spirit_rectification_params_t));
        xSemaphoreGive(g_mutex);
    }
}
//------------------------------------------------------------------------------
void spirit_rectification_mode_set_params(const spirit_rectification_params_t *in)
{
    if(in == NULL)
        return;

    if(!spirit_rectification_mode_init())
        return;

    spirit_rectification_params_t tmp;
    memcpy(&tmp, in, sizeof(tmp));
    clamp_params(&tmp);

    if(xSemaphoreTake(g_mutex, portMAX_DELAY))
    {
        memcpy(&params, &tmp, sizeof(params));
        xSemaphoreGive(g_mutex);
    }

    save_spirit_rectification_params(&tmp);
    ESP_LOGI(TAG, "Parameters saved");
}
//------------------------------------------------------------------------------
void spirit_rectification_mode_process(dc_status_t* status)
{
    if(status == NULL)
        return;

    if(status->mode != DC_MODE_SPIRIT_RECTIFICATION)
    {
        if(was_active)
        {
            heater_set_power(0);
            was_active = false;
            stage = SPIRIT_STAGE_IDLE;
            current_power = 0.0f;
            flags = 0;
        }
        return;
    }

    if(!spirit_rectification_mode_init())
        return;

    uint32_t now = pdTICKS_TO_MS(xTaskGetTickCount());
    spirit_rectification_params_t p;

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
        enter_stage(SPIRIT_STAGE_HEAT, now);
        current_power = p.P_heat_start;
        ESP_LOGI(TAG, "Start HEAT, power=%.1f T_col_start=%.1f", current_power, p.T_col_start);
    }

    switch(stage)
    {
        case SPIRIT_STAGE_HEAT:
            apply_heater(status, current_power);
            status->working_setpoint = p.T_col_start;
            if(status->temperature_column >= p.T_col_start)
            {
                current_power = p.P_heads_base;
                last_heads_step_ms = now;
                heads_stable_since_ms = 0;
                enter_stage(SPIRIT_STAGE_HEADS, now);
                ESP_LOGI(TAG, "HEAT -> HEADS, power=%.1f T_col=%.2f",
                    current_power, status->temperature_column);
            }
            break;

        case SPIRIT_STAGE_HEADS:
        {
            uint32_t interval_ms = (uint32_t)(p.Time_heads_interval * 1000.0f);
            if(interval_ms < 1000)
                interval_ms = 1000;

            if((now - last_heads_step_ms) >= interval_ms)
            {
                last_heads_step_ms = now;
                if(status->temperature_column < (p.T_heads_stable - p.T_heads_band))
                {
                    current_power += p.P_heads_step;
                    if(current_power > 100.0f)
                        current_power = 100.0f;
                    ESP_LOGI(TAG, "HEADS step power=%.1f T_col=%.2f",
                        current_power, status->temperature_column);
                }
            }

            apply_heater(status, current_power);
            status->working_setpoint = p.T_heads_stable;

            bool in_band = fabsf(status->temperature_column - p.T_heads_stable) <= p.T_heads_band;
            bool overshot = status->temperature_column > (p.T_heads_stable + p.T_heads_band);
            if(in_band || overshot)
            {
                if(heads_stable_since_ms == 0)
                    heads_stable_since_ms = now;
                else if((now - heads_stable_since_ms) >= (uint32_t)(p.Time_heads_stable * 1000.0f))
                {
                    body_window_start_ms = now;
                    body_window_t_kube = status->temperature_kube;
                    body_jump = false;
                    enter_stage(SPIRIT_STAGE_BODY, now);
                    ESP_LOGI(TAG, "HEADS -> BODY, hold power=%.1f T_col=%.2f",
                        current_power, status->temperature_column);
                }
            }
            else
                heads_stable_since_ms = 0;
            break;
        }

        case SPIRIT_STAGE_BODY:
        {
            uint32_t jump_ms = (uint32_t)(p.Time_body_jump_window * 1000.0f);
            if(jump_ms < 1000)
                jump_ms = 1000;

            if((now - body_window_start_ms) >= jump_ms)
            {
                float dT = status->temperature_kube - body_window_t_kube;
                if(dT > p.T_body_jump_max)
                {
                    body_jump = true;
                    flags |= DC_STATUS_FLAG_TEMP_JUMP;
                    current_power -= 5.0f;
                    if(current_power < 10.0f)
                        current_power = 10.0f;
                    ESP_LOGW(TAG, "BODY jump dT=%.2f, power->%.1f", dT, current_power);
                }
                else
                {
                    body_jump = false;
                    flags &= ~DC_STATUS_FLAG_TEMP_JUMP;
                }
                body_window_start_ms = now;
                body_window_t_kube = status->temperature_kube;
            }

            apply_heater(status, current_power);
            status->working_setpoint = p.T_body_end;

            if((status->temperature_kube >= p.T_body_end) && !body_jump)
            {
                if(p.P_tails > 0.0f)
                    current_power = p.P_tails;
                enter_stage(SPIRIT_STAGE_TAILS, now);
                ESP_LOGI(TAG, "BODY -> TAILS, power=%.1f T_kube=%.2f",
                    current_power, status->temperature_kube);
            }
            break;
        }

        case SPIRIT_STAGE_TAILS:
            apply_heater(status, current_power);
            status->working_setpoint = p.T_tails_min;
            if((status->temperature_kube >= p.T_tails_min) ||
               (status->temperature_kube >= p.T_tails_max))
            {
                current_power = 0.0f;
                flags |= DC_STATUS_FLAG_FINISHED;
                enter_stage(SPIRIT_STAGE_DONE, now);
                apply_heater(status, 0.0f);
                ESP_LOGI(TAG, "TAILS -> DONE, T_kube=%.2f", status->temperature_kube);
            }
            break;

        case SPIRIT_STAGE_DONE:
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
static bool spirit_rectification_mode_init(void)
{
    if(g_mutex != NULL)
        return true;

    g_mutex = xSemaphoreCreateMutex();
    if(g_mutex == NULL)
    {
        ESP_LOGE(TAG, "Failed to create mutex");
        return false;
    }

    if(load_spirit_rectification_params(&params) != ESP_OK)
    {
        ESP_LOGW(TAG, "Using default spirit rectification parameters");
        get_default_spirit_rectification_params(&params);
        save_spirit_rectification_params(&params);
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
    uint8_t p = clamp_power(power);
    current_power = (float)p;
    status->ten_power = current_power;
    heater_set_power(p);
}
//------------------------------------------------------------------------------
static void enter_stage(spirit_stage_e next, uint32_t now)
{
    stage = next;
    stage_start_ms = now;
}
//------------------------------------------------------------------------------
static void clamp_params(spirit_rectification_params_t *p)
{
    if(p->P_heat_start < 0.0f) p->P_heat_start = 0.0f;
    if(p->P_heat_start > 100.0f) p->P_heat_start = 100.0f;
    if(p->P_heads_base < 0.0f) p->P_heads_base = 0.0f;
    if(p->P_heads_base > 100.0f) p->P_heads_base = 100.0f;
    if(p->P_heads_step < 0.1f) p->P_heads_step = 0.1f;
    if(p->P_heads_step > 50.0f) p->P_heads_step = 50.0f;
    if(p->Time_heads_interval < 1.0f) p->Time_heads_interval = 1.0f;
    if(p->T_heads_band < 0.1f) p->T_heads_band = 0.1f;
    if(p->Time_heads_stable < 1.0f) p->Time_heads_stable = 1.0f;
    if(p->T_body_jump_max < 0.1f) p->T_body_jump_max = 0.1f;
    if(p->Time_body_jump_window < 1.0f) p->Time_body_jump_window = 1.0f;
    if(p->P_tails < 0.0f) p->P_tails = 0.0f;
    if(p->P_tails > 100.0f) p->P_tails = 100.0f;
    if(p->T_tails_max < p->T_tails_min) p->T_tails_max = p->T_tails_min;
}
//------------------------------------------------------------------------------
