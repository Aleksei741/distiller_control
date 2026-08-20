//******************************************************************************
//include
//******************************************************************************
#include "mode_params_handler.h"

#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdbool.h>

#include "esp_log.h"
#include "esp_err.h"

#include "distiller_control.h"
#include "parameters.h"
//******************************************************************************
// Constants
//******************************************************************************

//******************************************************************************
// Type
//******************************************************************************
typedef struct
{
    const char *name;
    size_t offset;
} param_field_t;
//******************************************************************************
// Variables
//******************************************************************************
//------------------------------------------------------------------------------
// Global
//------------------------------------------------------------------------------

//------------------------------------------------------------------------------
// Local Variable
//------------------------------------------------------------------------------
static const char *TAG = "[mode_params_handler]";

static const param_field_t spirit_fields[] =
{
    { "P_heat_start",          offsetof(spirit_rectification_params_t, P_heat_start) },
    { "T_col_start",           offsetof(spirit_rectification_params_t, T_col_start) },
    { "P_heads_base",          offsetof(spirit_rectification_params_t, P_heads_base) },
    { "P_heads_step",          offsetof(spirit_rectification_params_t, P_heads_step) },
    { "Time_heads_interval",   offsetof(spirit_rectification_params_t, Time_heads_interval) },
    { "T_heads_stable",        offsetof(spirit_rectification_params_t, T_heads_stable) },
    { "T_heads_band",          offsetof(spirit_rectification_params_t, T_heads_band) },
    { "Time_heads_stable",     offsetof(spirit_rectification_params_t, Time_heads_stable) },
    { "T_body_end",            offsetof(spirit_rectification_params_t, T_body_end) },
    { "T_body_jump_max",       offsetof(spirit_rectification_params_t, T_body_jump_max) },
    { "Time_body_jump_window", offsetof(spirit_rectification_params_t, Time_body_jump_window) },
    { "P_tails",               offsetof(spirit_rectification_params_t, P_tails) },
    { "T_tails_min",           offsetof(spirit_rectification_params_t, T_tails_min) },
    { "T_tails_max",           offsetof(spirit_rectification_params_t, T_tails_max) },
};

static const param_field_t wash_fields[] =
{
    { "P_heat_start",  offsetof(wash_distillation_params_t, P_heat_start) },
    { "dT_vapor",      offsetof(wash_distillation_params_t, dT_vapor) },
    { "dt_vapor",      offsetof(wash_distillation_params_t, dt_vapor) },
    { "P_pot_distill", offsetof(wash_distillation_params_t, P_pot_distill) },
    { "T_end_pot",     offsetof(wash_distillation_params_t, T_end_pot) },
    { "T_end_source",  offsetof(wash_distillation_params_t, T_end_source) },
};

static const param_field_t autoclave_fields[] =
{
    { "T_auto_target", offsetof(autoclave_mode_params_t, T_auto_target) },
    { "Timer_hold",    offsetof(autoclave_mode_params_t, Timer_hold) },
    { "plateau_dT",    offsetof(autoclave_mode_params_t, plateau_dT) },
    { "plateau_dt",    offsetof(autoclave_mode_params_t, plateau_dt) },
    { "hysteresis",    offsetof(autoclave_mode_params_t, hysteresis) },
    { "P_heat_max",    offsetof(autoclave_mode_params_t, P_heat_max) },
};

static const param_field_t fan_fields[] =
{
    { "cooldown_s", offsetof(radiator_fan_params_t, cooldown_s) },
    { "T1",         offsetof(radiator_fan_params_t, T1) },
    { "P1",         offsetof(radiator_fan_params_t, P1) },
    { "T2",         offsetof(radiator_fan_params_t, T2) },
    { "P2",         offsetof(radiator_fan_params_t, P2) },
    { "T3",         offsetof(radiator_fan_params_t, T3) },
    { "P3",         offsetof(radiator_fan_params_t, P3) },
    { "T4",         offsetof(radiator_fan_params_t, T4) },
    { "P4",         offsetof(radiator_fan_params_t, P4) },
    { "T5",         offsetof(radiator_fan_params_t, T5) },
    { "P5",         offsetof(radiator_fan_params_t, P5) },
};
//------------------------------------------------------------------------------
// Local Class
//------------------------------------------------------------------------------

//******************************************************************************
// Function prototype
//******************************************************************************
static bool set_float_field(void *obj, const param_field_t *fields, size_t count, const char *name, float value);
static bool parse_mode(const char *name, dc_parametes_e *out_param, size_t *out_size,
                       const param_field_t **out_fields, size_t *out_count);
//******************************************************************************
// Function
//******************************************************************************
esp_err_t get_mode_params_handler(httpd_req_t *req)
{
    char query[128] = {0};
    char name_mode[32] = {0};
    dc_parametes_e dc_param;
    size_t blob_size = 0;
    const param_field_t *fields = NULL;
    size_t field_count = 0;

    if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Bad query");
        return ESP_FAIL;
    }

    if (httpd_query_key_value(query, "mode", name_mode, sizeof(name_mode)) != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing mode");
        return ESP_FAIL;
    }

    if(!parse_mode(name_mode, &dc_param, &blob_size, &fields, &field_count))
    {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid mode");
        return ESP_FAIL;
    }

    uint8_t buf[128] = {0};
    if(blob_size > sizeof(buf))
    {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Params too large");
        return ESP_FAIL;
    }

    if(!get_dc_parameters(dc_param, buf))
    {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to get params");
        return ESP_FAIL;
    }

    (void)fields;
    (void)field_count;

    httpd_resp_set_type(req, "application/octet-stream");
    httpd_resp_set_hdr(req, "Connection", "close");
    httpd_resp_send(req, (const char *)buf, blob_size);
    return ESP_OK;
}
//------------------------------------------------------------------------------
esp_err_t set_mode_params_handler(httpd_req_t *req)
{
    char query[160] = {0};
    char name_mode[32] = {0};
    char name_parameter[40] = {0};
    char str_value[32] = {0};
    dc_parametes_e dc_param;
    size_t blob_size = 0;
    const param_field_t *fields = NULL;
    size_t field_count = 0;

    if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Bad query");
        return ESP_FAIL;
    }

    if (httpd_query_key_value(query, "mode", name_mode, sizeof(name_mode)) != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing mode");
        return ESP_FAIL;
    }
    if (httpd_query_key_value(query, "parameter", name_parameter, sizeof(name_parameter)) != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing parameter");
        return ESP_FAIL;
    }
    if (httpd_query_key_value(query, "value", str_value, sizeof(str_value)) != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing value");
        return ESP_FAIL;
    }

    if(!parse_mode(name_mode, &dc_param, &blob_size, &fields, &field_count))
    {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid mode");
        return ESP_FAIL;
    }

    uint8_t buf[128] = {0};
    if(blob_size > sizeof(buf))
    {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Params too large");
        return ESP_FAIL;
    }

    if(!get_dc_parameters(dc_param, buf))
    {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to get params");
        return ESP_FAIL;
    }

    float value = (float)strtod(str_value, NULL);
    if(!set_float_field(buf, fields, field_count, name_parameter, value))
    {
        ESP_LOGE(TAG, "Unknown parameter %s for mode %s", name_parameter, name_mode);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid parameter");
        return ESP_FAIL;
    }

    if(!set_dc_parameters(dc_param, buf))
    {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to set params");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Set %s.%s = %.3f", name_mode, name_parameter, value);

    httpd_resp_set_type(req, "application/octet-stream");
    httpd_resp_set_hdr(req, "Connection", "close");
    httpd_resp_send(req, NULL, 0);
    return ESP_OK;
}

//------------------------------------------------------------------------------
//------------------------------------------------------------------------------
// Local Function
//------------------------------------------------------------------------------
static bool set_float_field(void *obj, const param_field_t *fields, size_t count, const char *name, float value)
{
    for(size_t i = 0; i < count; i++)
    {
        if(strcmp(fields[i].name, name) == 0)
        {
            *(float *)((uint8_t *)obj + fields[i].offset) = value;
            return true;
        }
    }
    return false;
}
//------------------------------------------------------------------------------
static bool parse_mode(const char *name, dc_parametes_e *out_param, size_t *out_size,
                       const param_field_t **out_fields, size_t *out_count)
{
    if(strcmp(name, "spirit") == 0)
    {
        *out_param = DC_PARAM_SPIRIT_RECTIFICATION;
        *out_size = sizeof(spirit_rectification_params_t);
        *out_fields = spirit_fields;
        *out_count = sizeof(spirit_fields) / sizeof(spirit_fields[0]);
        return true;
    }
    if(strcmp(name, "wash") == 0)
    {
        *out_param = DC_PARAM_WASH_DISTILLATION;
        *out_size = sizeof(wash_distillation_params_t);
        *out_fields = wash_fields;
        *out_count = sizeof(wash_fields) / sizeof(wash_fields[0]);
        return true;
    }
    if(strcmp(name, "autoclave") == 0)
    {
        *out_param = DC_PARAM_AUTOCLAVE_MODE;
        *out_size = sizeof(autoclave_mode_params_t);
        *out_fields = autoclave_fields;
        *out_count = sizeof(autoclave_fields) / sizeof(autoclave_fields[0]);
        return true;
    }
    if(strcmp(name, "fan") == 0)
    {
        *out_param = DC_PARAM_RADIATOR_FAN;
        *out_size = sizeof(radiator_fan_params_t);
        *out_fields = fan_fields;
        *out_count = sizeof(fan_fields) / sizeof(fan_fields[0]);
        return true;
    }
    return false;
}
//------------------------------------------------------------------------------
