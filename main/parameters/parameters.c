//******************************************************************************
//include
//******************************************************************************
#include "parameters.h"

#include "nvs.h"
#include "nvs_flash.h"
#include "esp_log.h"
#include "esp_err.h" 
//******************************************************************************
// Macros
//******************************************************************************
#define LOG_ROM(prefix, rom) \
    ESP_LOGI(TAG, prefix " ROM = %02x %02x %02x %02x %02x %02x %02x %02x", \
             rom[0], rom[1], rom[2], rom[3], rom[4], rom[5], rom[6], rom[7])

//******************************************************************************
// Cinstants
//******************************************************************************
#define KEY_STA_SSID                        "1"
#define KEY_STA_PASS                        "2"
#define KEY_AP_SSID                         "3"
#define KEY_AP_PASS                         "4"

#define KEY_COLUMN_TEMP_SENSOR_ROM          "5"
#define KEY_KUBE_TEMP_SENSOR_ROM            "6"

#define KEY_CALIBRATION_220V                "7"

#define KEY_FLOW_DIRECTION_ANGLE_1          "8"
#define KEY_FLOW_DIRECTION_ANGLE_2          "9"
#define KEY_FLOW_DIRECTION_ANGLE_3          "A"

#define KEY_AUTOCLAVE_MODE_PID              "B"
#define KEY_SPIRIT_RECT_PARAMS              "C"
#define KEY_WASH_DISTILL_PARAMS             "D"
#define KEY_AUTOCLAVE_MODE_PARAMS           "E"
#define KEY_RADIATOR_FAN_PARAMS             "F"
//******************************************************************************
// Type
//******************************************************************************
typedef struct 
{
    const char *type;
    const char *key_ssid;
    const char *key_pass;
    const char *def_ssid;
    const char *def_pass;
} wifi_config_desc_t;
//******************************************************************************
// Variables
//******************************************************************************
//------------------------------------------------------------------------------
// Global
//------------------------------------------------------------------------------

//------------------------------------------------------------------------------
// Local Variable
//------------------------------------------------------------------------------
static const char *TAG = "[parameters]";
//------------------------------------------------------------------------------
// Local Class
//------------------------------------------------------------------------------

//******************************************************************************
// Function prototype
//******************************************************************************
esp_err_t load_wifi_settings(const wifi_config_desc_t *cfg, parameters_wifi_settings_t *out);
esp_err_t save_wifi_settings(const wifi_config_desc_t *cfg, const parameters_wifi_settings_t *in);

//******************************************************************************
// Function
//******************************************************************************
void parameters_init(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) 
    {
        ESP_LOGW(TAG, "NVS partition is full or has new version, erasing...");
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_LOGI(TAG, "NVS initialized successfully");
}

//------------------------------------------------------------------------------
// Parameters wifi 
//------------------------------------------------------------------------------
//------------------------------------------------------------------------------
esp_err_t load_wifi_settings(const wifi_config_desc_t *cfg, parameters_wifi_settings_t *out)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("dc", NVS_READONLY, &h);

    if (err != ESP_OK) 
    {
        ESP_LOGE(TAG, "load_wifi_%s_settings: nvs_open. default SSID=%s, PASS=%s", 
            cfg->type, cfg->def_ssid, cfg->def_pass);

        strncpy(out->ssid, cfg->def_ssid, sizeof(out->ssid));
        out->ssid[sizeof(out->ssid)-1] = '\0';

        strncpy(out->pass, cfg->def_pass, sizeof(out->pass));
        out->pass[sizeof(out->pass)-1] = '\0';

        save_wifi_settings(cfg, out);
        return ESP_OK;
    }

    size_t s1 = sizeof(out->ssid);
    size_t s2 = sizeof(out->pass);

    if (nvs_get_str(h, cfg->key_ssid, out->ssid, &s1) != ESP_OK) 
    {
        ESP_LOGE(TAG, "load_wifi_%s_settings: nvs_get_str. default SSID=%s", 
            cfg->type, cfg->def_ssid);

        strncpy(out->ssid, cfg->def_ssid, sizeof(out->ssid));
        out->ssid[sizeof(out->ssid)-1] = '\0';
    }

    if (nvs_get_str(h, cfg->key_pass, out->pass, &s2) != ESP_OK) 
    {
        ESP_LOGE(TAG, "load_wifi_%s_settings: nvs_get_str. default PASS=%s", 
            cfg->type, cfg->def_pass);
            
        strncpy(out->pass, cfg->def_pass, sizeof(out->pass));
        out->pass[sizeof(out->pass)-1] = '\0';
    }

    ESP_LOGI(TAG, "load_wifi_%s_settings. SSID=%s, PASS=%s", 
        cfg->type, out->ssid, out->pass);

    nvs_close(h);
    return ESP_OK;
}
//------------------------------------------------------------------------------
esp_err_t save_wifi_settings(const wifi_config_desc_t *cfg, const parameters_wifi_settings_t *in)
{
    nvs_handle_t h;
    nvs_open("dc", NVS_READWRITE, &h);
    nvs_set_str(h, cfg->key_ssid, in->ssid);
    nvs_set_str(h, cfg->key_pass, in->pass);
    nvs_commit(h);
    nvs_close(h);

    ESP_LOGI(TAG, "save_wifi_%s_settings. SSID=%s, PASS=%s", 
        cfg->type, in->ssid, in->pass);

    return ESP_OK;
}
//------------------------------------------------------------------------------

//------------------------------------------------------------------------------
esp_err_t load_wifi_sta_settings(parameters_wifi_settings_t *out)
{
    const wifi_config_desc_t WIFI_STA_CFG = 
    {
        .type="sta",
        .key_ssid = KEY_STA_SSID,
        .key_pass = KEY_STA_PASS,
        .def_ssid = DEFAULT_PARAM_STA_WIFI_SSID,
        .def_pass = DEFAULT_PARAM_STA_WIFI_PASS
    };

    return load_wifi_settings(&WIFI_STA_CFG, out);
}
//------------------------------------------------------------------------------
esp_err_t save_wifi_sta_settings(const parameters_wifi_settings_t *in)
{
    const wifi_config_desc_t WIFI_STA_CFG = 
    {
        .type="sta",
        .key_ssid = KEY_STA_SSID,
        .key_pass = KEY_STA_PASS,
        .def_ssid = "",
        .def_pass = ""
    };

    return save_wifi_settings(&WIFI_STA_CFG, in);
}
//------------------------------------------------------------------------------
esp_err_t load_wifi_ap_settings(parameters_wifi_settings_t *out)
{
    const wifi_config_desc_t WIFI_AP_CFG = 
    {
        .type="ap",
        .key_ssid = KEY_AP_SSID,
        .key_pass = KEY_AP_PASS,
        .def_ssid = DEFAULT_PARAM_AP_WIFI_SSID,
        .def_pass = DEFAULT_PARAM_AP_WIFI_PASS
    };

    esp_err_t err = load_wifi_settings(&WIFI_AP_CFG, out);
    if (err != ESP_OK) return err;

    if (strlen(out->pass) < MIN_WIFI_PASS_LEN) 
    {
        ESP_LOGW(TAG, "load_wifi_ap_settings: Password too short, use default: %s", 
            DEFAULT_PARAM_AP_WIFI_PASS);
        strncpy(out->pass, DEFAULT_PARAM_AP_WIFI_PASS, sizeof(out->pass));
    }

    return err;
}
//------------------------------------------------------------------------------
esp_err_t save_wifi_ap_settings(parameters_wifi_settings_t *in)
{
    const wifi_config_desc_t WIFI_STA_CFG = 
    {
        .type="ap",
        .key_ssid = KEY_AP_SSID,
        .key_pass = KEY_AP_PASS,
        .def_ssid = "",
        .def_pass = ""
    };

    if(in && strlen(in->pass) < MIN_WIFI_PASS_LEN) 
    {
        ESP_LOGW(TAG, "save_wifi_ap_settings: Password too short, not saving.");
        strncpy(in->pass, DEFAULT_PARAM_AP_WIFI_PASS, sizeof(in->pass));
    }

    return save_wifi_settings(&WIFI_STA_CFG, in);
}
//------------------------------------------------------------------------------
esp_err_t set_default_wifi_ap_settings()
{
    parameters_wifi_settings_t wifi_ap_default;
    strcpy(wifi_ap_default.pass, DEFAULT_PARAM_AP_WIFI_PASS);
    strcpy(wifi_ap_default.ssid, DEFAULT_PARAM_AP_WIFI_SSID);
    ESP_LOGI(TAG, "set_default_wifi_ap_settings. SSID=%s, PASS=%s", 
        wifi_ap_default.ssid, wifi_ap_default.pass);
    return save_wifi_ap_settings(&wifi_ap_default);
}

//------------------------------------------------------------------------------
// Parameters temperature sensor
//------------------------------------------------------------------------------
//------------------------------------------------------------------------------
esp_err_t load_column_rom_temperature_sensor(uint8_t *out_rom)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("dc", NVS_READONLY, &h);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "load_column_rom_temperature_sensor: nvs_open failed err: %d", err);
        return err;
    }

    size_t required_size = 8;
    err = nvs_get_blob(h, KEY_COLUMN_TEMP_SENSOR_ROM, out_rom, &required_size);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "load_column_rom_temperature_sensor: no saved ROM err: %d", err);
        nvs_close(h);
        return err;
    }

    LOG_ROM("Loaded COLUMN", out_rom);

    nvs_close(h);
    return ESP_OK;
}
//------------------------------------------------------------------------------
esp_err_t save_column_rom_temperature_sensor(const uint8_t *in_rom)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("dc", NVS_READWRITE, &h);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save_column_rom_temperature_sensor: nvs_open failed err: %d", err);
        return err;
    }

    err = nvs_set_blob(h, KEY_COLUMN_TEMP_SENSOR_ROM, in_rom, 8);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save_column_rom_temperature_sensor: nvs_set_blob failed err: %d", err);
        nvs_close(h);
        return err;
    }

    err = nvs_commit(h);
    nvs_close(h);

    LOG_ROM("Saved COLUMN", in_rom);

    return err;
}
//------------------------------------------------------------------------------
esp_err_t load_kube_rom_temperature_sensor(uint8_t *out_rom)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("dc", NVS_READONLY, &h);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "load_kube_rom_temperature_sensor: nvs_open failed err: %d", err);
        return err;
    }

    size_t required_size = 8;
    err = nvs_get_blob(h, KEY_KUBE_TEMP_SENSOR_ROM, out_rom, &required_size);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "load_kube_rom_temperature_sensor: no saved ROM err: %d", err);
        nvs_close(h);
        return err;
    }

    LOG_ROM("Loaded KUBE", out_rom);

    nvs_close(h);
    return ESP_OK;
}
//------------------------------------------------------------------------------
esp_err_t save_kube_rom_temperature_sensor(const uint8_t *in_rom)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("dc", NVS_READWRITE, &h);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save_kube_rom_temperature_sensor: nvs_open failed err: %d", err);
        return err;
    }

    err = nvs_set_blob(h, KEY_KUBE_TEMP_SENSOR_ROM, in_rom, 8);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save_kube_rom_temperature_sensor: nvs_set_blob failed err: %d", err);
        nvs_close(h);
        return err;
    }

    err = nvs_commit(h);
    nvs_close(h);

    LOG_ROM("Saved KUBE", in_rom);

    return err;
}

//------------------------------------------------------------------------------
//------------------------------------------------------------------------------
// Measure 220 V
//------------------------------------------------------------------------------
esp_err_t load_calibration_220V(parameters_meas_220V_settings_t *calib)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("dc", NVS_READONLY, &h);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "load_calibration_220V: nvs_open failed err: %d", err);
        return err;
    }

    size_t required_size = sizeof(parameters_meas_220V_settings_t);
    err = nvs_get_blob(h, KEY_CALIBRATION_220V, calib, &required_size);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "load_calibration_220V: no saved calibration data err: %d", err);
        nvs_close(h);
        return err;
    }

    ESP_LOGI(TAG, "load_calibration_220V: zero_lvl: %d, ref_voltage: %f, ref_ESR: %f", 
        calib->zero_lvl, calib->ref_voltage, calib->ref_ESR);

    nvs_close(h);
    return ESP_OK;
}
//------------------------------------------------------------------------------
esp_err_t save_calibration_220V(const parameters_meas_220V_settings_t *calib)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("dc", NVS_READWRITE, &h);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save_calibration_220V: nvs_open failed err: %d", err);
        return err;
    }

    err = nvs_set_blob(h, KEY_CALIBRATION_220V, calib, sizeof(parameters_meas_220V_settings_t));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save_calibration_220V: nvs_set_blob failed err: %d", err);
        nvs_close(h);
        return err;
    }

    err = nvs_commit(h);
    nvs_close(h);
    
    ESP_LOGI(TAG, "save_calibration_220V: zero_lvl: %d, ref_voltage: %f, ref_ESR: %f", 
        calib->zero_lvl, calib->ref_voltage, calib->ref_ESR);

    return err;
}

//------------------------------------------------------------------------------
//------------------------------------------------------------------------------
// External flow direction
//------------------------------------------------------------------------------
esp_err_t load_external_flow_direction(parameters_position_flow_direction_e position, uint16_t *angle)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("dc", NVS_READONLY, &h);
    char* KEY = KEY_FLOW_DIRECTION_ANGLE_1;

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "load_external_flow_direction: nvs_open failed err: %d", err);
        return err;
    }

    if(position == PARAMETERS_POSITION_FLOW_DIRECTION_ANGLE_1)
        KEY = KEY_FLOW_DIRECTION_ANGLE_1;
    else if(position == PARAMETERS_POSITION_FLOW_DIRECTION_ANGLE_2)
        KEY = KEY_FLOW_DIRECTION_ANGLE_2;  
    else if(position == PARAMETERS_POSITION_FLOW_DIRECTION_ANGLE_3)
        KEY = KEY_FLOW_DIRECTION_ANGLE_3;
    else
        return ESP_ERR_INVALID_ARG;
        
    size_t required_size = 2;
    err = nvs_get_blob(h, KEY, angle, &required_size);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "load_external_flow_direction: no saved angle flow direction err: %d", err);
        nvs_close(h);
        return err;
    }

    ESP_LOGI(TAG, "load_external_flow_direction: position: %d angle: %d", position, *angle);

    nvs_close(h);
    return ESP_OK;
}
//------------------------------------------------------------------------------
esp_err_t save_external_flow_direction(parameters_position_flow_direction_e position, const uint16_t angle)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("dc", NVS_READWRITE, &h);
    char* KEY = KEY_FLOW_DIRECTION_ANGLE_1;

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save_external_flow_direction: nvs_open failed err: %d", err);
        return err;
    }

    if(position == PARAMETERS_POSITION_FLOW_DIRECTION_ANGLE_1)
        KEY = KEY_FLOW_DIRECTION_ANGLE_1;
    else if(position == PARAMETERS_POSITION_FLOW_DIRECTION_ANGLE_2)
        KEY = KEY_FLOW_DIRECTION_ANGLE_2;  
    else if(position == PARAMETERS_POSITION_FLOW_DIRECTION_ANGLE_3)
        KEY = KEY_FLOW_DIRECTION_ANGLE_3;
    else
        return ESP_ERR_INVALID_ARG;

    err = nvs_set_blob(h, KEY, &angle, sizeof(uint16_t));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save_external_flow_direction: nvs_set_blob failed err: %d", err);
        nvs_close(h);
        return err;
    }

    err = nvs_commit(h);
    nvs_close(h);
    
    ESP_LOGI(TAG, "save_external_flow_direction: position: %d angle: %d", position, angle);

    return err;
}

//------------------------------------------------------------------------------
//------------------------------------------------------------------------------
// Autoclave mode PID parameters
//------------------------------------------------------------------------------
esp_err_t load_autoclave_mode_pid_parameters(PID_t *pid)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("dc", NVS_READONLY, &h);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "load_autoclave_mode_pid_parameters: nvs_open failed err: %d", err);
        return err;
    }

    size_t required_size = sizeof(PID_t);
    err = nvs_get_blob(h, KEY_AUTOCLAVE_MODE_PID, pid, &required_size);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "load_autoclave_mode_pid_parameters: no saved angle flow direction err: %d", err);
        nvs_close(h);
        return err;
    }

    ESP_LOGI(TAG, "PID: Kp=%f Ki=%f Kd=%f | out=[%f..%f] | int=[%f..%f] | d_filt=%f",
        pid->param.Kp, pid->param.Ki, pid->param.Kd,
        pid->param.out_min, pid->param.out_max,
        pid->param.integr_min, pid->param.integr_max,
        pid->param.d_filter
    );

    nvs_close(h);
    return ESP_OK;
}
//------------------------------------------------------------------------------
esp_err_t save_autoclave_mode_pid_parameters(const PID_t *pid)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("dc", NVS_READWRITE, &h);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save_autoclave_mode_pid_parameters: nvs_open failed err: %d", err);
        return err;
    }

    err = nvs_set_blob(h, KEY_AUTOCLAVE_MODE_PID, pid, sizeof(PID_t));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save_autoclave_mode_pid_parameters: nvs_set_blob failed err: %d", err);
        nvs_close(h);
        return err;
    }

    err = nvs_commit(h);
    nvs_close(h);
    
    ESP_LOGI(TAG, "PID: Kp=%f Ki=%f Kd=%f | out=[%f..%f] | int=[%f..%f] | d_filt=%f",
        pid->param.Kp, pid->param.Ki, pid->param.Kd,
        pid->param.out_min, pid->param.out_max,
        pid->param.integr_min, pid->param.integr_max,
        pid->param.d_filter
    );

    return err;
}

//------------------------------------------------------------------------------
//------------------------------------------------------------------------------
// Spirit rectification / wash distillation / autoclave parameters
//------------------------------------------------------------------------------
void get_default_spirit_rectification_params(spirit_rectification_params_t *out)
{
    if(out == NULL)
        return;

    out->P_heat_start = 100.0f;
    out->T_col_start = 65.0f;
    out->P_heads_base = 40.0f;
    out->P_heads_step = 2.0f;
    out->Time_heads_interval = 60.0f;
    out->T_heads_stable = 70.0f;
    out->T_heads_band = 1.0f;
    out->Time_heads_stable = 120.0f;
    out->T_body_end = 96.0f;
    out->T_body_jump_max = 2.0f;
    out->Time_body_jump_window = 10.0f;
    out->P_tails = 0.0f;
    out->T_tails_min = 98.0f;
    out->T_tails_max = 100.0f;
}
//------------------------------------------------------------------------------
esp_err_t load_spirit_rectification_params(spirit_rectification_params_t *out)
{
    if(out == NULL)
        return ESP_ERR_INVALID_ARG;

    nvs_handle_t h;
    esp_err_t err = nvs_open("dc", NVS_READONLY, &h);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "load_spirit_rectification_params: nvs_open failed err: %d", err);
        return err;
    }

    size_t required_size = sizeof(spirit_rectification_params_t);
    err = nvs_get_blob(h, KEY_SPIRIT_RECT_PARAMS, out, &required_size);
    nvs_close(h);

    if (err != ESP_OK) {
        ESP_LOGW(TAG, "load_spirit_rectification_params: no saved data err: %d", err);
        return err;
    }

    ESP_LOGI(TAG, "load_spirit_rectification_params: T_col_start=%.1f P_heads_base=%.1f T_body_end=%.1f",
        out->T_col_start, out->P_heads_base, out->T_body_end);
    return ESP_OK;
}
//------------------------------------------------------------------------------
esp_err_t save_spirit_rectification_params(const spirit_rectification_params_t *in)
{
    if(in == NULL)
        return ESP_ERR_INVALID_ARG;

    nvs_handle_t h;
    esp_err_t err = nvs_open("dc", NVS_READWRITE, &h);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save_spirit_rectification_params: nvs_open failed err: %d", err);
        return err;
    }

    err = nvs_set_blob(h, KEY_SPIRIT_RECT_PARAMS, in, sizeof(spirit_rectification_params_t));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save_spirit_rectification_params: nvs_set_blob failed err: %d", err);
        nvs_close(h);
        return err;
    }

    err = nvs_commit(h);
    nvs_close(h);

    ESP_LOGI(TAG, "save_spirit_rectification_params: T_col_start=%.1f P_heads_base=%.1f T_body_end=%.1f",
        in->T_col_start, in->P_heads_base, in->T_body_end);
    return err;
}
//------------------------------------------------------------------------------
void get_default_wash_distillation_params(wash_distillation_params_t *out)
{
    if(out == NULL)
        return;

    out->P_heat_start = 100.0f;
    out->dT_vapor = 2.0f;
    out->dt_vapor = 20.0f;
    out->P_pot_distill = 70.0f;
    out->T_end_pot = 98.0f;
    out->T_end_source = 0.0f;
}
//------------------------------------------------------------------------------
esp_err_t load_wash_distillation_params(wash_distillation_params_t *out)
{
    if(out == NULL)
        return ESP_ERR_INVALID_ARG;

    nvs_handle_t h;
    esp_err_t err = nvs_open("dc", NVS_READONLY, &h);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "load_wash_distillation_params: nvs_open failed err: %d", err);
        return err;
    }

    size_t required_size = sizeof(wash_distillation_params_t);
    err = nvs_get_blob(h, KEY_WASH_DISTILL_PARAMS, out, &required_size);
    nvs_close(h);

    if (err != ESP_OK) {
        ESP_LOGW(TAG, "load_wash_distillation_params: no saved data err: %d", err);
        return err;
    }

    ESP_LOGI(TAG, "load_wash_distillation_params: P_pot_distill=%.1f T_end_pot=%.1f T_end_source=%.0f",
        out->P_pot_distill, out->T_end_pot, out->T_end_source);
    return ESP_OK;
}
//------------------------------------------------------------------------------
esp_err_t save_wash_distillation_params(const wash_distillation_params_t *in)
{
    if(in == NULL)
        return ESP_ERR_INVALID_ARG;

    nvs_handle_t h;
    esp_err_t err = nvs_open("dc", NVS_READWRITE, &h);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save_wash_distillation_params: nvs_open failed err: %d", err);
        return err;
    }

    err = nvs_set_blob(h, KEY_WASH_DISTILL_PARAMS, in, sizeof(wash_distillation_params_t));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save_wash_distillation_params: nvs_set_blob failed err: %d", err);
        nvs_close(h);
        return err;
    }

    err = nvs_commit(h);
    nvs_close(h);

    ESP_LOGI(TAG, "save_wash_distillation_params: P_pot_distill=%.1f T_end_pot=%.1f T_end_source=%.0f",
        in->P_pot_distill, in->T_end_pot, in->T_end_source);
    return err;
}
//------------------------------------------------------------------------------
void get_default_autoclave_mode_params(autoclave_mode_params_t *out)
{
    if(out == NULL)
        return;

    out->T_auto_target = 115.0f;
    out->Timer_hold = 1800.0f;
    out->plateau_dT = 0.5f;
    out->plateau_dt = 300.0f;
    out->hysteresis = 0.5f;
    out->P_heat_max = 100.0f;
}
//------------------------------------------------------------------------------
esp_err_t load_autoclave_mode_params(autoclave_mode_params_t *out)
{
    if(out == NULL)
        return ESP_ERR_INVALID_ARG;

    nvs_handle_t h;
    esp_err_t err = nvs_open("dc", NVS_READONLY, &h);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "load_autoclave_mode_params: nvs_open failed err: %d", err);
        return err;
    }

    size_t required_size = sizeof(autoclave_mode_params_t);
    err = nvs_get_blob(h, KEY_AUTOCLAVE_MODE_PARAMS, out, &required_size);
    nvs_close(h);

    if (err != ESP_OK) {
        ESP_LOGW(TAG, "load_autoclave_mode_params: no saved data err: %d", err);
        return err;
    }

    ESP_LOGI(TAG, "load_autoclave_mode_params: T_auto_target=%.1f Timer_hold=%.0f plateau_dt=%.0f",
        out->T_auto_target, out->Timer_hold, out->plateau_dt);
    return ESP_OK;
}
//------------------------------------------------------------------------------
esp_err_t save_autoclave_mode_params(const autoclave_mode_params_t *in)
{
    if(in == NULL)
        return ESP_ERR_INVALID_ARG;

    nvs_handle_t h;
    esp_err_t err = nvs_open("dc", NVS_READWRITE, &h);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save_autoclave_mode_params: nvs_open failed err: %d", err);
        return err;
    }

    err = nvs_set_blob(h, KEY_AUTOCLAVE_MODE_PARAMS, in, sizeof(autoclave_mode_params_t));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save_autoclave_mode_params: nvs_set_blob failed err: %d", err);
        nvs_close(h);
        return err;
    }

    err = nvs_commit(h);
    nvs_close(h);

    ESP_LOGI(TAG, "save_autoclave_mode_params: T_auto_target=%.1f Timer_hold=%.0f plateau_dt=%.0f",
        in->T_auto_target, in->Timer_hold, in->plateau_dt);
    return err;
}

//------------------------------------------------------------------------------
//------------------------------------------------------------------------------
// Radiator fan parameters
//------------------------------------------------------------------------------
void get_default_radiator_fan_params(radiator_fan_params_t *out)
{
    if(out == NULL)
        return;

    out->cooldown_s = 90.0f;
    out->T1 = 50.0f;
    out->P1 = 100.0f;
    out->T2 = 45.0f;
    out->P2 = 90.0f;
    out->T3 = 40.0f;
    out->P3 = 80.0f;
    out->T4 = 35.0f;
    out->P4 = 70.0f;
    out->T5 = 30.0f;
    out->P5 = 60.0f;
}
//------------------------------------------------------------------------------
esp_err_t load_radiator_fan_params(radiator_fan_params_t *out)
{
    if(out == NULL)
        return ESP_ERR_INVALID_ARG;

    nvs_handle_t h;
    esp_err_t err = nvs_open("dc", NVS_READONLY, &h);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "load_radiator_fan_params: nvs_open failed err: %d", err);
        return err;
    }

    size_t required_size = sizeof(radiator_fan_params_t);
    err = nvs_get_blob(h, KEY_RADIATOR_FAN_PARAMS, out, &required_size);
    nvs_close(h);

    if (err != ESP_OK) {
        ESP_LOGW(TAG, "load_radiator_fan_params: no saved data err: %d", err);
        return err;
    }

    ESP_LOGI(TAG, "load_radiator_fan_params: cooldown=%.0fs T1=%.1f P1=%.0f T5=%.1f P5=%.0f",
        out->cooldown_s, out->T1, out->P1, out->T5, out->P5);
    return ESP_OK;
}
//------------------------------------------------------------------------------
esp_err_t save_radiator_fan_params(const radiator_fan_params_t *in)
{
    if(in == NULL)
        return ESP_ERR_INVALID_ARG;

    nvs_handle_t h;
    esp_err_t err = nvs_open("dc", NVS_READWRITE, &h);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save_radiator_fan_params: nvs_open failed err: %d", err);
        return err;
    }

    err = nvs_set_blob(h, KEY_RADIATOR_FAN_PARAMS, in, sizeof(radiator_fan_params_t));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save_radiator_fan_params: nvs_set_blob failed err: %d", err);
        nvs_close(h);
        return err;
    }

    err = nvs_commit(h);
    nvs_close(h);

    ESP_LOGI(TAG, "save_radiator_fan_params: cooldown=%.0fs T1=%.1f P1=%.0f T5=%.1f P5=%.0f",
        in->cooldown_s, in->T1, in->P1, in->T5, in->P5);
    return err;
}
