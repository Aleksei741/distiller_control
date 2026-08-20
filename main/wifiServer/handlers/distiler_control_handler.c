//******************************************************************************
//include
//******************************************************************************
#include "distiler_control_handler.h"

#include <stdio.h>              // fopen, fread, fclose
#include <string.h>             // strstr, strcmp, strlen
#include <stdlib.h>

#include "esp_log.h"            // ESP_LOGI, ESP_LOGW, ESP_LOGE
#include "esp_err.h"            // esp_err_t

#include "distiller_control.h"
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
static const char *TAG = "[distiler_control_handlers]";

//******************************************************************************
// Function prototype
//******************************************************************************

//******************************************************************************
// Function
//******************************************************************************
esp_err_t get_status_distiler_control_handler(httpd_req_t *req)
{
    dc_status_t status;

    if (!get_dc_status(&status)) 
    {
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }    

    uint8_t buf[52] = {0};
    uint32_t mode = (uint32_t) status.mode;
    uint32_t fan = (uint32_t) status.fan;
    uint32_t stage = (uint32_t) status.stage;
    uint32_t fan_manual = (uint32_t) status.fan_manual;
    memcpy(&buf[0],  &mode,                       sizeof(uint32_t));
    memcpy(&buf[4],  &status.temperature_column,  sizeof(float));
    memcpy(&buf[8],  &status.temperature_kube,    sizeof(float));
    memcpy(&buf[12], &status.temperature_radiator,sizeof(float));
    memcpy(&buf[16], &status.ten_power,           sizeof(float));
    memcpy(&buf[20], &status.voltage_220V,        sizeof(float));
    memcpy(&buf[24], &fan,                        sizeof(uint32_t));
    memcpy(&buf[28], &stage,                      sizeof(uint32_t));
    memcpy(&buf[32], &status.stage_elapsed_ms,    sizeof(uint32_t));
    memcpy(&buf[36], &status.stage_remain_ms,     sizeof(uint32_t));
    memcpy(&buf[40], &status.working_setpoint,    sizeof(float));
    memcpy(&buf[44], &status.flags,               sizeof(uint32_t));
    memcpy(&buf[48], &fan_manual,                 sizeof(uint32_t));

    httpd_resp_set_type(req, "application/octet-stream");
    httpd_resp_set_hdr(req, "Connection", "close");
    httpd_resp_send(req, (const char *)buf, sizeof(buf));

    return ESP_OK;
}
//------------------------------------------------------------------------------
esp_err_t set_ten_power_handler(httpd_req_t *req)
{
    char query[128] = {0};
    char str_index[32] = {0};
    uint32_t power = 0;

    // Прочитать query
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK) 
    {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Bad query");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Ten power query: %s", query);

    // Извлечь power
    if (httpd_query_key_value(query, "power", str_index, sizeof(str_index)) != ESP_OK) 
    {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing firts_index");
        return ESP_FAIL;
    }
    power = strtoul(str_index, NULL, 10);
    send_dc_command(DC_COMMAND_SET_TEN_POWER, &power);

    httpd_resp_set_hdr(req, "Connection", "close"); 
    httpd_resp_send(req, NULL, 0); // отправка пустого тела

    return ESP_OK;
}
//------------------------------------------------------------------------------
esp_err_t set_cube_temperature_handler(httpd_req_t *req)
{
    char query[128] = {0};
    char str_index[32] = {0};
    float temperature = 0;

    // Прочитать query
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK) 
    {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "set_cube_temperature_handler Bad query");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "set_cube_temperature_handler Cube temperature query: %s", query);

    // Извлечь temperature
    if (httpd_query_key_value(query, "temperature", str_index, sizeof(str_index)) != ESP_OK) 
    {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "set_cube_temperature_handler Missing temperature");
        return ESP_FAIL;
    }
    temperature = (float)strtod(str_index, NULL);
    send_dc_command(DC_COMMAND_SET_CUBE_TEMPERATURE, &temperature);

    httpd_resp_set_hdr(req, "Connection", "close"); 
    httpd_resp_send(req, NULL, 0); // отправка пустого тела

    return ESP_OK;
}
//------------------------------------------------------------------------------
esp_err_t set_mode_distiler_control_handler(httpd_req_t *req)
{
    char query[128] = {0};
    char str_index[32] = {0};
    uint32_t mode = 0;

    // Прочитать query
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK) 
    {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Bad query");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "set_mode_distiler_control_handler query: %s", query);

    // Извлечь mode
    if (httpd_query_key_value(query, "mode", str_index, sizeof(str_index)) != ESP_OK) 
    {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing mode");
        return ESP_FAIL;
    }
    mode = strtoul(str_index, NULL, 10);
    send_dc_command(DC_COMMAND_SET_MODE, &mode);

    httpd_resp_set_hdr(req, "Connection", "close"); 
    httpd_resp_send(req, NULL, 0); // отправка пустого тела

    return ESP_OK;
}
//------------------------------------------------------------------------------
esp_err_t set_fan_handler(httpd_req_t *req)
{
    char query[128] = {0};
    char str_value[32] = {0};

    if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK) 
    {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Bad query");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Fan query: %s", query);

    if (httpd_query_key_value(query, "power", str_value, sizeof(str_value)) == ESP_OK) 
    {
        uint32_t power = strtoul(str_value, NULL, 10);
        send_dc_command(DC_COMMAND_SET_FAN_POWER, &power);
    }

    if (httpd_query_key_value(query, "manual", str_value, sizeof(str_value)) == ESP_OK) 
    {
        uint32_t manual = strtoul(str_value, NULL, 10);
        send_dc_command(DC_COMMAND_SET_FAN_MANUAL, &manual);
    }

    httpd_resp_set_hdr(req, "Connection", "close"); 
    httpd_resp_send(req, NULL, 0);
    return ESP_OK;
}
//------------------------------------------------------------------------------
