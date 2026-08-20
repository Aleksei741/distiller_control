//******************************************************************************
//include
//******************************************************************************
#include "radiator_fan.h"
#include <string.h>
#include "esp_log.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
//******************************************************************************
// Constants
//******************************************************************************
#define FAN_GPIO        23
#define FAN_LEDC_TIMER  LEDC_TIMER_0
#define FAN_LEDC_CHANNEL LEDC_CHANNEL_0
#define FAN_PWM_FREQ_HZ 25000
#define FAN_PWM_RESOLUTION LEDC_TIMER_8_BIT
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
static const char *TAG = "[radiator_fan]";
static SemaphoreHandle_t g_mutex = NULL;
static radiator_fan_params_t params;
static bool manual_mode = false;
static uint8_t manual_speed = 0;
static uint32_t time_temperature_1 = 0;
static uint32_t time_temperature_2 = 0;
static uint32_t time_temperature_3 = 0;
static uint32_t time_temperature_4 = 0;
static uint32_t time_temperature_5 = 0;
//------------------------------------------------------------------------------
// Local Class
//------------------------------------------------------------------------------

//******************************************************************************
// Function prototype
//******************************************************************************
static bool fan_module_init(void);
static void fan_set_speed_percent(uint8_t percent);
static uint8_t clamp_percent(float p);
static void clamp_params(radiator_fan_params_t *p);
static uint8_t fan_auto_speed(float radiator_temperature, const radiator_fan_params_t *p);
//******************************************************************************
// Function
//******************************************************************************
void init_fan(void)
{
    ledc_channel_config_t ledc_channel = 
    {
        .gpio_num = FAN_GPIO,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = FAN_LEDC_CHANNEL,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = FAN_LEDC_TIMER,
        .duty = 0,
        .hpoint = 0
    };

    ledc_timer_config_t ledc_timer = 
    {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = FAN_LEDC_TIMER,
        .duty_resolution = FAN_PWM_RESOLUTION,
        .freq_hz = FAN_PWM_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK
    };

    ESP_ERROR_CHECK(ledc_timer_config(&ledc_timer));
    ESP_ERROR_CHECK(ledc_channel_config(&ledc_channel));

    fan_module_init();
    fan_set_speed_percent(0);
}
//------------------------------------------------------------------------------
uint8_t fan_process(float radiator_temperature)
{
    if(!fan_module_init())
        return 0;

    radiator_fan_params_t p;
    bool manual;
    uint8_t speed;

    if(xSemaphoreTake(g_mutex, portMAX_DELAY))
    {
        memcpy(&p, &params, sizeof(p));
        manual = manual_mode;
        speed = manual_speed;
        xSemaphoreGive(g_mutex);
    }
    else
        return 0;

    if(manual)
        fan_set_speed_percent(speed);
    else
    {
        speed = fan_auto_speed(radiator_temperature, &p);
        fan_set_speed_percent(speed);
    }

    return speed;
}
//------------------------------------------------------------------------------
bool fan_is_manual(void)
{
    bool manual = false;
    if(!fan_module_init())
        return false;

    if(xSemaphoreTake(g_mutex, portMAX_DELAY))
    {
        manual = manual_mode;
        xSemaphoreGive(g_mutex);
    }
    return manual;
}
//------------------------------------------------------------------------------
void fan_set_manual(bool manual)
{
    if(!fan_module_init())
        return;

    if(xSemaphoreTake(g_mutex, portMAX_DELAY))
    {
        manual_mode = manual;
        xSemaphoreGive(g_mutex);
    }
    ESP_LOGI(TAG, "Fan mode: %s", manual ? "manual" : "auto");
}
//------------------------------------------------------------------------------
void fan_set_manual_speed(uint8_t percent)
{
    if(!fan_module_init())
        return;

    if(percent > 100)
        percent = 100;

    if(xSemaphoreTake(g_mutex, portMAX_DELAY))
    {
        manual_speed = percent;
        manual_mode = true;
        xSemaphoreGive(g_mutex);
    }
    ESP_LOGI(TAG, "Fan manual speed: %d%%", percent);
}
//------------------------------------------------------------------------------
void fan_get_params(radiator_fan_params_t *out)
{
    if(out == NULL)
        return;
    if(!fan_module_init())
        return;

    if(xSemaphoreTake(g_mutex, portMAX_DELAY))
    {
        memcpy(out, &params, sizeof(radiator_fan_params_t));
        xSemaphoreGive(g_mutex);
    }
}
//------------------------------------------------------------------------------
void fan_set_params(const radiator_fan_params_t *in)
{
    if(in == NULL)
        return;
    if(!fan_module_init())
        return;

    radiator_fan_params_t tmp;
    memcpy(&tmp, in, sizeof(tmp));
    clamp_params(&tmp);

    if(xSemaphoreTake(g_mutex, portMAX_DELAY))
    {
        memcpy(&params, &tmp, sizeof(params));
        xSemaphoreGive(g_mutex);
    }

    save_radiator_fan_params(&tmp);
    ESP_LOGI(TAG, "Fan parameters saved");
}

//------------------------------------------------------------------------------
//------------------------------------------------------------------------------
// Local Function
//------------------------------------------------------------------------------
static bool fan_module_init(void)
{
    if(g_mutex != NULL)
        return true;

    g_mutex = xSemaphoreCreateMutex();
    if(g_mutex == NULL)
    {
        ESP_LOGE(TAG, "Failed to create mutex");
        return false;
    }

    if(load_radiator_fan_params(&params) != ESP_OK)
    {
        ESP_LOGW(TAG, "Using default radiator fan parameters");
        get_default_radiator_fan_params(&params);
        save_radiator_fan_params(&params);
    }
    clamp_params(&params);
    return true;
}
//------------------------------------------------------------------------------
static uint8_t clamp_percent(float p)
{
    if(p < 0.0f) p = 0.0f;
    if(p > 100.0f) p = 100.0f;
    return (uint8_t)(p + 0.5f);
}
//------------------------------------------------------------------------------
static void clamp_params(radiator_fan_params_t *p)
{
    if(p->cooldown_s < 0.0f) p->cooldown_s = 0.0f;
    if(p->cooldown_s > 3600.0f) p->cooldown_s = 3600.0f;
    p->P1 = (float)clamp_percent(p->P1);
    p->P2 = (float)clamp_percent(p->P2);
    p->P3 = (float)clamp_percent(p->P3);
    p->P4 = (float)clamp_percent(p->P4);
    p->P5 = (float)clamp_percent(p->P5);
}
//------------------------------------------------------------------------------
static uint8_t fan_auto_speed(float radiator_temperature, const radiator_fan_params_t *p)
{
    uint32_t cooldown_ms = (uint32_t)(p->cooldown_s * 1000.0f);
    uint32_t time_now = pdTICKS_TO_MS(xTaskGetTickCount());

    if (radiator_temperature >= p->T1)
        time_temperature_1 = time_now + cooldown_ms;
    if (radiator_temperature >= p->T2)
        time_temperature_2 = time_now + cooldown_ms;
    if (radiator_temperature >= p->T3)
        time_temperature_3 = time_now + cooldown_ms;
    if (radiator_temperature >= p->T4)
        time_temperature_4 = time_now + cooldown_ms;
    if (radiator_temperature >= p->T5)
        time_temperature_5 = time_now + cooldown_ms;

    if ((int32_t)(time_now - time_temperature_1) < 0)
        return clamp_percent(p->P1);
    if ((int32_t)(time_now - time_temperature_2) < 0)
        return clamp_percent(p->P2);
    if ((int32_t)(time_now - time_temperature_3) < 0)
        return clamp_percent(p->P3);
    if ((int32_t)(time_now - time_temperature_4) < 0)
        return clamp_percent(p->P4);
    if ((int32_t)(time_now - time_temperature_5) < 0)
        return clamp_percent(p->P5);

    return 0;
}
//------------------------------------------------------------------------------
static void fan_set_speed_percent(uint8_t percent)
{
    static uint8_t last = 0xFF;
    if(last == percent)
        return;
    last = percent;

    if (percent > 100) percent = 100;

    uint32_t max_duty = (1 << FAN_PWM_RESOLUTION) - 1;
    uint32_t duty = (percent * max_duty) / 100;

    ESP_ERROR_CHECK(ledc_set_duty(LEDC_LOW_SPEED_MODE, FAN_LEDC_CHANNEL, duty));
    ESP_ERROR_CHECK(ledc_update_duty(LEDC_LOW_SPEED_MODE, FAN_LEDC_CHANNEL));
}
//------------------------------------------------------------------------------
