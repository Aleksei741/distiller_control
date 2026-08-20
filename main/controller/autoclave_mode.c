//******************************************************************************
//include
//******************************************************************************
#include "autoclave_mode.h"
#include <math.h>
#include <string.h>
#include <ten_ctrl.h>
#include <parameters.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
//******************************************************************************
// Constants
//******************************************************************************
#define PLATEAU_SAMPLES 60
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
static char *TAG = "[autoclave_mode]";
static PID_t pid_controller;
static SemaphoreHandle_t g_mutex = NULL;
static bool was_active = false;
static autoclave_stage_e stage = AUTOCLAVE_STAGE_IDLE;
static autoclave_mode_params_t params;
static float working_setpoint = 0.0f;
static float current_power = 0.0f;
static uint32_t stage_start_ms = 0;
static uint32_t hold_end_ms = 0;
static uint32_t flags = 0;
static uint32_t pid_last_ticks = 0;
static float last_hyst_power = 0.0f;

static float plateau_buf[PLATEAU_SAMPLES];
static uint8_t plateau_n = 0;
static uint8_t plateau_i = 0;
static uint32_t plateau_last_ms = 0;
//------------------------------------------------------------------------------
// Local Class
//------------------------------------------------------------------------------

//******************************************************************************
// Function prototype
//******************************************************************************
static bool autoclave_mode_init(void);
static uint8_t clamp_power(float p);
static void apply_heater(dc_status_t *status, float power);
static void enter_stage(autoclave_stage_e next, uint32_t now);
static void clamp_params(autoclave_mode_params_t *p);
static void plateau_reset(void);
static bool plateau_detected(float t, uint32_t now, const autoclave_mode_params_t *p);
static void enter_hold(uint32_t now, float setpoint, bool from_plateau, float timer_hold_s);
static float hold_power(float t, float dt, const autoclave_mode_params_t *p);
//******************************************************************************
// Function
//******************************************************************************
void autoclave_mode_reset(void)
{
    was_active = false;
    stage = AUTOCLAVE_STAGE_IDLE;
    current_power = 0.0f;
    flags = 0;
    working_setpoint = 0.0f;
    hold_end_ms = 0;
    last_hyst_power = 0.0f;
    pid_last_ticks = 0;
    plateau_reset();
    PID_Reset(&pid_controller);
    heater_set_power(0);
}
//------------------------------------------------------------------------------
void autoclave_mode_set_need_temperature(float p)
{
    if(!autoclave_mode_init())
        return;

    if(p > 130.0f) p = 130.0f;
    if(p < 0.0f) p = 0.0f;

    autoclave_mode_params_t tmp;
    bool need_save = false;
    if(xSemaphoreTake(g_mutex, portMAX_DELAY))
    {
        params.T_auto_target = p;
        memcpy(&tmp, &params, sizeof(tmp));
        if((stage == AUTOCLAVE_STAGE_HEAT || stage == AUTOCLAVE_STAGE_HOLD) &&
           ((flags & DC_STATUS_FLAG_PLATEAU) == 0))
        {
            working_setpoint = p;
        }
        need_save = true;
        xSemaphoreGive(g_mutex);
    }

    if(need_save)
        save_autoclave_mode_params(&tmp);
    ESP_LOGI(TAG, "Set autoclave target temperature to: %.2f C", p);
}
//------------------------------------------------------------------------------
void autoclave_mode_set_parameters_pid(const PID_t *pid)
{
    if(pid == NULL)
        return;

    if(!autoclave_mode_init())
        return;

    PID_t tmp;
    bool need_save = false;
    if(xSemaphoreTake(g_mutex, portMAX_DELAY))
    {
        memcpy(&pid_controller.param, &pid->param, sizeof(pid_controller.param));
        memcpy(&tmp, &pid_controller, sizeof(tmp));
        need_save = true;
        xSemaphoreGive(g_mutex);
    }

    if(need_save)
        save_autoclave_mode_pid_parameters(&tmp);
    ESP_LOGI(TAG, "Set autoclave mode PID parameters");
}
//------------------------------------------------------------------------------
void autoclave_mode_get_pid(PID_t *pid)
{
    if(pid == NULL)
        return;

    if(!autoclave_mode_init())
        return;

    if(xSemaphoreTake(g_mutex, portMAX_DELAY))
    {
        memcpy(pid, &pid_controller, sizeof(PID_t));
        xSemaphoreGive(g_mutex);
    }
}
//------------------------------------------------------------------------------
void autoclave_mode_get_params(autoclave_mode_params_t *out)
{
    if(out == NULL)
        return;

    if(!autoclave_mode_init())
        return;

    if(xSemaphoreTake(g_mutex, portMAX_DELAY))
    {
        memcpy(out, &params, sizeof(autoclave_mode_params_t));
        xSemaphoreGive(g_mutex);
    }
}
//------------------------------------------------------------------------------
void autoclave_mode_set_params(const autoclave_mode_params_t *in)
{
    if(in == NULL)
        return;

    if(!autoclave_mode_init())
        return;

    autoclave_mode_params_t tmp;
    memcpy(&tmp, in, sizeof(tmp));
    clamp_params(&tmp);

    if(xSemaphoreTake(g_mutex, portMAX_DELAY))
    {
        memcpy(&params, &tmp, sizeof(params));
        if((stage == AUTOCLAVE_STAGE_HEAT || stage == AUTOCLAVE_STAGE_HOLD) &&
           ((flags & DC_STATUS_FLAG_PLATEAU) == 0))
        {
            working_setpoint = params.T_auto_target;
        }
        xSemaphoreGive(g_mutex);
    }

    save_autoclave_mode_params(&tmp);
    ESP_LOGI(TAG, "Autoclave parameters saved T_auto_target=%.1f Timer_hold=%.0f",
        tmp.T_auto_target, tmp.Timer_hold);
}
//------------------------------------------------------------------------------
void autoclave_mode_process(dc_status_t* status)
{
    if(status == NULL)
        return;

    if(status->mode != DC_MODE_AUTOCLAVE)
    {
        if(was_active)
        {
            heater_set_power(0);
            was_active = false;
            stage = AUTOCLAVE_STAGE_IDLE;
            current_power = 0.0f;
            flags = 0;
            plateau_reset();
            PID_Reset(&pid_controller);
        }
        return;
    }

    if(!autoclave_mode_init())
        return;

    uint32_t now = pdTICKS_TO_MS(xTaskGetTickCount());
    autoclave_mode_params_t p;
    float pid_dt = 10.0f;

    if(xSemaphoreTake(g_mutex, portMAX_DELAY))
    {
        memcpy(&p, &params, sizeof(p));
        pid_dt = PID_GetDt(&pid_controller);
        xSemaphoreGive(g_mutex);
    }
    else
        return;

    if(!was_active)
    {
        was_active = true;
        flags = 0;
        plateau_reset();
        PID_Reset(&pid_controller);
        pid_last_ticks = now;
        last_hyst_power = 0.0f;
        working_setpoint = p.T_auto_target;
        enter_stage(AUTOCLAVE_STAGE_HEAT, now);
        ESP_LOGI(TAG, "Start HEAT, target=%.1f hold=%.0fs", p.T_auto_target, p.Timer_hold);
    }

    float t = status->temperature_kube;

    switch(stage)
    {
        case AUTOCLAVE_STAGE_HEAT:
            apply_heater(status, p.P_heat_max);
            status->working_setpoint = p.T_auto_target;

            if(t >= p.T_auto_target)
            {
                enter_hold(now, p.T_auto_target, false, p.Timer_hold);
                ESP_LOGI(TAG, "HEAT -> HOLD at target %.1f", p.T_auto_target);
            }
            else if(plateau_detected(t, now, &p))
            {
                enter_hold(now, t, true, p.Timer_hold);
                ESP_LOGI(TAG, "HEAT -> HOLD plateau at %.2f (target was %.1f)", t, p.T_auto_target);
            }
            break;

        case AUTOCLAVE_STAGE_HOLD:
        {
            float dt = 0.1f;
            uint32_t timePeriod = (uint32_t)(pid_dt * 1000.0f);
            if(timePeriod < 100)
                timePeriod = 100;

            if((now - pid_last_ticks) >= timePeriod)
            {
                dt = (now - pid_last_ticks) / 1000.0f;
                pid_last_ticks = now;
                if(xSemaphoreTake(g_mutex, portMAX_DELAY))
                {
                    current_power = hold_power(t, dt, &p);
                    xSemaphoreGive(g_mutex);
                }
            }
            apply_heater(status, current_power);
            status->working_setpoint = working_setpoint;

            if(now >= hold_end_ms)
            {
                flags |= DC_STATUS_FLAG_FINISHED;
                enter_stage(AUTOCLAVE_STAGE_DONE, now);
                apply_heater(status, 0.0f);
                ESP_LOGI(TAG, "HOLD -> DONE");
            }
            break;
        }

        case AUTOCLAVE_STAGE_DONE:
            apply_heater(status, 0.0f);
            flags |= DC_STATUS_FLAG_FINISHED;
            status->working_setpoint = working_setpoint;
            break;

        default:
            apply_heater(status, 0.0f);
            break;
    }

    status->stage = (uint8_t)stage;
    status->stage_elapsed_ms = now - stage_start_ms;
    if(stage == AUTOCLAVE_STAGE_HOLD && hold_end_ms > now)
        status->stage_remain_ms = hold_end_ms - now;
    else
        status->stage_remain_ms = 0;
    status->flags = flags;
}

//------------------------------------------------------------------------------
//------------------------------------------------------------------------------
// Local Function
//------------------------------------------------------------------------------
static bool autoclave_mode_init(void)
{
    if(g_mutex != NULL)
        return true;

    g_mutex = xSemaphoreCreateMutex();
    if(g_mutex == NULL)
    {
        ESP_LOGE(TAG, "Failed to create mutex");
        return false;
    }

    if(load_autoclave_mode_params(&params) != ESP_OK)
    {
        ESP_LOGW(TAG, "Using default autoclave parameters");
        get_default_autoclave_mode_params(&params);
        save_autoclave_mode_params(&params);
    }
    clamp_params(&params);

    if(load_autoclave_mode_pid_parameters(&pid_controller) != ESP_OK)
    {
        ESP_LOGW(TAG, "Using default PID parameters for autoclave mode");
        PID_Init(&pid_controller, 100.0f, 40.0f, 0.0f);
        PID_SetOutputLimits(&pid_controller, 0.0f, 100.0f);
        PID_SetIntegralLimits(&pid_controller, -50.0f, 50.0f);
        PID_SetDFilter(&pid_controller, 0.1f);
        PID_SetDt(&pid_controller, 10.0f);
    }
    PID_Reset(&pid_controller);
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
static void enter_stage(autoclave_stage_e next, uint32_t now)
{
    stage = next;
    stage_start_ms = now;
}
//------------------------------------------------------------------------------
static void clamp_params(autoclave_mode_params_t *p)
{
    if(p->T_auto_target < 0.0f) p->T_auto_target = 0.0f;
    if(p->T_auto_target > 130.0f) p->T_auto_target = 130.0f;
    if(p->Timer_hold < 1.0f) p->Timer_hold = 1.0f;
    if(p->plateau_dT < 0.05f) p->plateau_dT = 0.05f;
    if(p->plateau_dt < 10.0f) p->plateau_dt = 10.0f;
    if(p->hysteresis < 0.0f) p->hysteresis = 0.0f;
    if(p->P_heat_max < 0.0f) p->P_heat_max = 0.0f;
    if(p->P_heat_max > 100.0f) p->P_heat_max = 100.0f;
}
//------------------------------------------------------------------------------
static void plateau_reset(void)
{
    plateau_n = 0;
    plateau_i = 0;
    plateau_last_ms = 0;
    memset(plateau_buf, 0, sizeof(plateau_buf));
}
//------------------------------------------------------------------------------
static bool plateau_detected(float t, uint32_t now, const autoclave_mode_params_t *p)
{
    uint32_t period_ms = (uint32_t)((p->plateau_dt / (float)PLATEAU_SAMPLES) * 1000.0f);
    if(period_ms < 1000)
        period_ms = 1000;

    if(plateau_last_ms != 0 && (now - plateau_last_ms) < period_ms)
        return false;

    plateau_last_ms = now;
    plateau_buf[plateau_i] = t;
    plateau_i = (uint8_t)((plateau_i + 1) % PLATEAU_SAMPLES);
    if(plateau_n < PLATEAU_SAMPLES)
        plateau_n++;

    if(plateau_n < PLATEAU_SAMPLES)
        return false;

    float mn = plateau_buf[0];
    float mx = plateau_buf[0];
    for(int i = 1; i < PLATEAU_SAMPLES; i++)
    {
        if(plateau_buf[i] < mn) mn = plateau_buf[i];
        if(plateau_buf[i] > mx) mx = plateau_buf[i];
    }

    if((mx - mn) <= p->plateau_dT && t < (p->T_auto_target - 0.3f))
        return true;

    return false;
}
//------------------------------------------------------------------------------
static void enter_hold(uint32_t now, float setpoint, bool from_plateau, float timer_hold_s)
{
    working_setpoint = setpoint;
    if(from_plateau)
        flags |= DC_STATUS_FLAG_PLATEAU;
    else
        flags &= ~DC_STATUS_FLAG_PLATEAU;

    uint32_t hold_ms = (uint32_t)(timer_hold_s * 1000.0f);
    hold_end_ms = now + hold_ms;
    pid_last_ticks = now;
    last_hyst_power = current_power;
    PID_Reset(&pid_controller);
    enter_stage(AUTOCLAVE_STAGE_HOLD, now);
}
//------------------------------------------------------------------------------
static float hold_power(float t, float dt, const autoclave_mode_params_t *p)
{
    bool pid_enabled =
        (fabsf(pid_controller.param.Kp) > 0.0001f) ||
        (fabsf(pid_controller.param.Ki) > 0.0001f) ||
        (fabsf(pid_controller.param.Kd) > 0.0001f);

    if(pid_enabled)
        return PID_calc(&pid_controller, working_setpoint, t, dt);

    float hyst = p->hysteresis;
    if(hyst < 0.1f)
        hyst = 0.1f;

    if(t < (working_setpoint - hyst))
        last_hyst_power = p->P_heat_max;
    else if(t > (working_setpoint + hyst))
        last_hyst_power = 0.0f;

    return last_hyst_power;
}
//------------------------------------------------------------------------------
