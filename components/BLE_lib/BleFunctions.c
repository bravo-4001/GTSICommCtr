#include <stdio.h>
#include <string.h>
#include "nvs_flash.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "host/ble_hs.h"
#include "host/ble_gatt.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "BLE.h"
#include "../components/WiFi_lib/WiFi.h"
#include "../../main/main.h"
#include "../components/CAN_lib/CAN.h"
#include "../components/I2C_lib/I2CFunctions.h"
// #define DEVICE_NAME "ESP32_BLE_RnDLab2"


// #define BLE_TAG "BLE_WIFI_INV"

// BLE UUID Definitions
#define UUID_DECLARE_WIFI(uuid16) \
    ((const ble_uuid_t *) (&(ble_uuid128_t) BLE_UUID128_INIT( \
    0x45, 0x23, 0xe1, 0xd1, 0x6f, 0x0a, 0x9e, 0xbc, \
    0xf1, 0x42, 0x3b, 0x4d, uuid16, uuid16 >> 8, 0x00, 0x00)))

#define UUID_DECLARE_INV(uuid16) \
    ((const ble_uuid_t *) (&(ble_uuid128_t) BLE_UUID128_INIT( \
    0xc6, 0x69, 0x3a, 0x03, 0x08, 0xa1, 0xa7, 0x89, \
    0x6f, 0x47, 0x26, 0x8c, uuid16, uuid16 >> 8, 0x00, 0x00)))

#define UUID_DECLARE_FIRST_TIME(uuid16) \
    ((const ble_uuid_t *) (&(ble_uuid128_t) BLE_UUID128_INIT( \
    /* 00000002-4d3b-42f1-bc9e-0a6fd1e12345 (little-endian bytes) */ \
    0x45, 0x23, 0xE1, 0xD1, 0x6F, 0x0A, 0x9E, 0xBC, \
    0xF1, 0x42, 0x3B, 0x4D, uuid16, (uuid16) >> 8, 0x00, 0x00)))

// Define Services and Characteristics
#define firstTimeService 0x0002
#define FIRST_TIME_CHAR 0x0020
#define WIFI_SERVICE 0x0001
#define Inverter_Read_Service 0x0012
#define Fault_data_service 0x0018
#define View_live_parameters 0x0013
#define View_inverter_status 0x0014
#define DATA_EXCHANGE_CHR 0x0011
#define INVERTER_CONFIG_SERVICE_UUID 0x0002
#define STARTUP_SETTINGS_CHAR_UUID 0x0003
#define TRIP_SETTINGS_CHAR_UUID 0x0004
#define INVERTER_MODE_CHAR_UUID 0x0005
#define MPPT_MODE_UUID 0x0006
#define DATETIME_MODE_UUID 0x0007
#define CLEAR_ENERGY_DATA_UUID 0X0008
#define CLEAR_FAULT_FIFO_UUID 0X0009
#define SET_RESTART_TIMER_UUID 0X000a
#define ON_OFF_SETTINGS_UUID 0x000d
#define SET_SERIAL_NUMBER_UUID 0x000b
#define CALIBRATION_UUID 0x000c
#define Zero_Export_Control_UUID 0x000e
#define Set_inverter_installation_date_UUID 0x000f
#define Fault_data_chr 0x0019
#define energy_data_service 0x0015
#define energy_data_characteristic 0x0016
#define power_data_characteristic 0x0017
#define SET_FIRST_TIME_DATA 0x01

void ble_app_advertise(void);

// Wi-Fi Scan Configuration
#define WIFI_SCAN_LIST_SIZE 30
wifi_ap_record_t ap_records[WIFI_SCAN_LIST_SIZE];
uint8_t valid_ssid_indices[WIFI_SCAN_LIST_SIZE];
int valid_ssid_count = 0;
bool wifi_scan_done = false;
uint8_t ssid_read_index = 0;
bool ssid_read_done = false;
// char selected_ssid[38] = {0};
// char selected_pass[38] = {0};
bool ssid_selection_done = false;
static char write_buffer[40];
uint16_t ap_count = 0;
static EventGroupHandle_t wifi_event_group;
// bool wifi_connected = false;
bool wifi_scan_requested = false;
bool wifi_reconnect_requested=false;
bool internet_check_requested = false;

// BLE Handles
uint16_t conn_handle = BLE_HS_CONN_HANDLE_NONE;
uint16_t rw_char_val_handle; // Wi-Fi data exchange characteristic handle
static uint16_t startup_settings_val_handle = 0; // Inverter startup settings handle
static uint16_t trip_settings_val_handle = 0; // Inverter trip settings handle
static uint16_t inverter_mode_val_handle = 0; // Inverter mode settings handle
static uint16_t mppt_mode_val_handle = 0;//MPPT MODE settings handle
static uint16_t date_time_val_handle=0;//date and time val handle 
static uint16_t clear_energy_data_val_handle=0;//clear energy data val handle
static uint16_t clear_fault_fifo_val_handle=0;//clear fault fifo val handle 
static uint16_t set_restart_timer_val_handle=0;//set restart timer val handle
static uint16_t on_off_settings_val_handle=0;//on off settings val handle 
static uint16_t set_serial_number_val_handle = 0;//set serial number val handle
static uint16_t calibration_val_handle=0;//calibration val handle 
static uint16_t zero_export_control_val_handle=0;//zero export control
static uint16_t Set_inverter_installation_date_val_handle=0;
static uint16_t serial_number_val_handle;
static uint16_t View_live_parameters_val_handle=0;
static uint16_t View_inverter_status_val_handle=0;
static uint16_t fault_data_val_handle=0;
static uint16_t firstTimeConfigure_handle=0;
static uint16_t energy_data_val_handle=0;
static uint16_t power_data_val_handle=0;
static uint8_t payload[185] = {0};
bool indicate_enabled = false;

// Startup Settings 
uint16_t grid_lower_start = 180;
uint16_t grid_upper_start = 260;
uint16_t pv_lower_start = 120;
uint16_t pv_upper_start = 500;
float residual_current_trip_multiplier = 1.00f;//(1.0-2.0)
uint16_t imd_res1 = 75;
uint16_t imd_res2 = 100;

// Inverter trip parameters
static uint16_t grid_under_voltage = 180;
static uint16_t grid_over_voltage = 250;
static float grid_lower_frequency = 44.0f;
static float grid_upper_frequency = 52.0f;
static uint16_t pv_overvoltage = 400;
static uint16_t dclink_over_voltage = 400;
static uint16_t pv_software_over_current = 10;
static uint16_t pv_hardware_over_current = 10;
static uint16_t grid_software_over_current = 10;
static uint16_t grid_hardware_over_current = 10;
static uint16_t pv_inductor_thermal_trip = 50;
static uint16_t heatsink_thermal_trip = 75;//(75-130)
static uint16_t grid_inductor_thermal_trip = 75;
static uint32_t pv_low_power_trip = 0;
static uint8_t rcmu_trip_enabled = 0; // 0 = Disabled, 1 = Enabled

//Inverter Mode Settings
// uint8_t unity_power_factor = 0;       // uint8_t (0 or 1)
uint32_t active_power = 1000;         // 100 – 1,000,000
int32_t reactive_power = 0;           // -1,000,000 to +1,000,000
float fixed_power_factor = 0.00f;      // -1.0 to +1.0

bool ble_connected=false;
// TLV Type Definitions
#define TLV_TYPE_INVERTER_MODE_SETTINGS 0x03

// Mode Definitions
typedef enum {
    MODE_UPF = 1,              
     // Unity Power Factor mode
    MODE_ACTIVE_POWER = 2,      // Active Power Control mode
    MODE_REACTIVE_POWER = 3,    // Reactive Power Control mode
    MODE_FIXED_POWER_FACTOR = 4 // Fixed Power Factor mode
} InverterMode;

uint8_t inverter_mode = MODE_UPF; // Default value

// MPPT Mode Settings
static uint8_t mppt_mode = 1; // Range: 1 to 10, default 1
static uint8_t pv_inputs = 10;// 1 to 10

//RESTART TIMER
static uint8_t restart_timer=30;

//Serial Number
          // 1 or 3
uint8_t pv_string_setting = 5;             // 1–20
uint8_t mppt_setting = 2;                  // 1–10
float power_setting = 100.5f;              // 1–999.9 (multiplied by 10 when sending)
uint8_t manufacturing_month = 5;           // 1–12
uint16_t manufacturing_year = 2025;        // e.g. 2024
uint32_t inverter_number = 1234;         // 000001–999999

// Construct the serial number from in-memory values and store it in a character array
char serial_number[MAX_SERIAL_NUMBER_LENGTH] = "\0";  // 27 chars + 1 null terminator


//calibration settings
float grid_voltage_multiplier = 1.00f;             // nominal 1.00
float grid_current_multiplier = 1.00f;             // nominal 1.00
float pv_voltage = 1.00f;               // nominal 1.00
int8_t pv_voltage_offset = 0;           // nominal 0 V
float pv_current = 1.00f;               // nominal 1.00
float pv_current_offset = 0.00f;        // nominal 0.00 A
float dc_link_voltage_multiplier = 1.00f;  // nominal 1.00
int8_t dc_voltage_offset = 0;           // nominal 0 V
float positive_dc_link_voltage_multiplier = 1.00f; // nominal 1.00
int8_t positive_dc_voltage_offset = 0;  // nominal 0 V
float negative_dc_link_voltage_multiplier = 1.00f; // nominal 1.00
int8_t negative_dc_voltage_offset = 0;  // nominal 0 V
float zec_current_multiplier=0.90f; //0.9-1.1 
float rcmu_current_offset=-1.00f;//-1.0 to 1.0

//ON OFF Settings Variable
static uint8_t on_off_settings=0;

//Zero Export Settings Variable
static uint8_t zeroexport_settings=1;

// Function to send indication with success/failure status
static void send_status_indication(uint16_t conn_handle, uint16_t val_handle, uint8_t command, bool success) {
    if (conn_handle == BLE_HS_CONN_HANDLE_NONE) {
        ESP_LOGE(BLE_TAG, "No active connection to send indication for command 0x%02x", command);
        return;
    }
    uint8_t ind_data[2];
    ind_data[0] = command;
    ind_data[1] = success ? 1 : 0;
    struct os_mbuf *om = ble_hs_mbuf_from_flat(ind_data, sizeof(ind_data));
    if (om == NULL) {
        ESP_LOGE(BLE_TAG, "Failed to allocate memory for indication for command 0x%02x", command);
        return;
    }
    
    int rc = ble_gattc_indicate_custom(conn_handle, val_handle, om);
    if (rc != 0) {
        ESP_LOGE(BLE_TAG, "Failed to send indication for command 0x%02x, error: %d", command, rc);
        //  os_mbuf_free_chain(om);
        
    } else {
        ESP_LOGI(BLE_TAG, "Sent indication for command 0x%02x with status %d", command, ind_data[1]);
    }
}


// Helper to decode little-endian bytes to uint16_t
uint16_t decode_le_uint16(const uint8_t *data, uint8_t len) {
    if (len == 1) {
        return data[0];
    } else if (len == 2) {
        return (uint16_t)data[0] | ((uint16_t)data[1] << 8);
    }
    return 0; // invalid length
}

// Helper to encode uint16_t into little-endian bytes, returns bytes used (1 or 2)
uint8_t encode_le_uint16(uint16_t val, uint8_t *buffer) {
    if (val <= 0xFF) {
        buffer[0] = (uint8_t)val;
        return 1;
    } else {
        buffer[0] = (uint8_t)(val & 0xFF);
        buffer[1] = (uint8_t)(val >> 8);
        return 2;
    }
}

uint32_t decode_le_uint32(const uint8_t *data, uint8_t len) {
    uint32_t val = 0;
    for (int i = 0; i < len; i++) {
        val |= ((uint32_t)data[i]) << (8 * i);
    }
    return val;
}

uint8_t encode_le_uint32(uint32_t val, uint8_t *buf) {
    buf[0] = val & 0xFF;
    buf[1] = (val >> 8) & 0xFF;
    buf[2] = (val >> 16) & 0xFF;
    buf[3] = (val >> 24) & 0xFF;

    // Determine the minimal length by checking for leading zeros
    if (val <= 0xFF) return 1;          // 1 byte if value fits in 8 bits
    if (val <= 0xFFFF) return 2;        // 2 bytes if value fits in 16 bits
    if (val <= 0xFFFFFF) return 3;      // 3 bytes if value fits in 24 bits
    return 4;                           // 4 bytes otherwise
}


// Helper function to append length-value pair
static void append_lv_uint8(struct os_mbuf *om, uint8_t value) {
    uint8_t tmp[4];
    uint8_t len = encode_le_uint32((uint32_t)value, tmp);
    os_mbuf_append(om, &len, 1);
    os_mbuf_append(om, tmp, len);
}

static void append_lv_uint16(struct os_mbuf *om, uint16_t value) {
    uint8_t data[2];
    uint8_t len = encode_le_uint16(value, data);
    os_mbuf_append(om, &len, 1);
    os_mbuf_append(om, data, len);
}

static void append_lv_uint32(struct os_mbuf *om, uint32_t value) {
    uint8_t data[4];
    uint8_t len = encode_le_uint32(value, data);
    os_mbuf_append(om, &len, 1);
    os_mbuf_append(om, data, len);
}

bool wifi_status_requested=false;
bool internet_status=false;
// Wi-Fi Data Exchange Characteristic Access
static int rw_char_access(uint16_t conn_handle, uint16_t attr_handle, struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        int len = OS_MBUF_PKTLEN(ctxt->om);
        len = len < sizeof(write_buffer) ? len : sizeof(write_buffer) - 1;
        os_mbuf_copydata(ctxt->om, 0, len, write_buffer);
        write_buffer[len] = '\0';
        ESP_LOGI(BLE_TAG, "Client Wrote (%d bytes):", len);
        for (int i = 0; i < len; i++) {
            ESP_LOGI(BLE_TAG, "0x%02X ", write_buffer[i]);
        }
        uint8_t command_byte = write_buffer[0];
        if (command_byte == 0x05) {
            wifi_status_requested=true;
            // ble_gattc_indicate_custom(conn_handle, rw_char_val_handle, om);
        } else if (command_byte == 0x01) {
            wifi_scan_requested = true;
             
        } else if (command_byte == 0x02 && len >= 2) {
            if (ssid_read_done) {
                uint8_t requested_index = write_buffer[1];
                if (requested_index < valid_ssid_count) {
                    int real_index = valid_ssid_indices[requested_index - 1];
                    wifi_ap_record_t *ap = &ap_records[real_index];
                    strncpy(selected_ssid, (char *)ap->ssid, MAX_SSID_LENGTH-1);
                    ESP_LOGI(BLE_TAG, "Selected SSID [%d]: %s", requested_index, selected_ssid);
                    update_wifi_params();
                    ssid_selection_done = true;
                } else {
                    ESP_LOGW(BLE_TAG, "Invalid SSID index received: %d", requested_index);
                }
            }
        } else if (command_byte == 0x03 && len >= 2) {
            if (ssid_selection_done && strlen(selected_ssid) > 0 && len > 1) {
                strncpy(selected_pass, &write_buffer[1], MAX_PASSWORD_LENGTH-1);

                ESP_LOGI(BLE_TAG, "Received Password: %s", selected_pass);
                update_wifi_params();
               
                wifi_reconnect_requested=true;
            } else {
                ESP_LOGW(BLE_TAG, "SSID not selected or valid_password missing!");
            }
        }
        else if(command_byte == 0x06){
                ESP_LOGI(BLE_TAG, "INTERNET CHECK STATUS REQUESTED");
                internet_status=true;      
       }
        return 0;
    } else if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        if (wifi_scan_done && ssid_read_index < ap_count) {
            int idx = valid_ssid_indices[ssid_read_index];
            wifi_ap_record_t *ap = &ap_records[idx];
            size_t ssid_len = strlen((char *)ap->ssid);
            uint8_t data[30] = {0};
            memcpy(&data[0], ap->ssid, ssid_len);
            int rc = os_mbuf_append(ctxt->om, data, 1 + ssid_len);
            if (rc == 0) {
                ssid_read_index++;
                ssid_read_done = true;
                return 0;
            } else {
                return BLE_ATT_ERR_INSUFFICIENT_RES;
            }
        } else {
            uint8_t data[1] = {0};
            int rc = os_mbuf_append(ctxt->om, data, 1);
            return rc == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
        }
    }
    return BLE_ATT_ERR_UNLIKELY;
}

#define UPDATE_IF_CHANGED(field, new_val, flag_field, flag_name) \
    if ((field) != (new_val)) { \
        field = (new_val);  \
        updateParams.source = SRC_BLE;\
        if (updateParams.configurationParam.flag_field == 0) { \
            updateParams.configurationParam.flag_field = 1; \
            ESP_LOGI(BLE_TAG, "FLAG CHANGED: " flag_name); \
            change_count++;\
        } \
        ESP_LOGI(BLE_TAG, #field " updated to %d", (int)(new_val)); \
    }

 #define UPDATE_IF_FLOAT_CHANGED(field, new_val, flag_field, flag_name) \
    if (fabs((field) - (new_val)) > 0.001f) { \
        field = (new_val); \
           updateParams.source = SRC_BLE;\
        if (updateParams.configurationParam.flag_field == 0) { \
            updateParams.configurationParam.flag_field = 1; \
            ESP_LOGI(BLE_TAG, "FLAG CHANGED: " flag_name); \
            change_count++; \
        } \
        ESP_LOGI(BLE_TAG, #field " updated to %f", (float)(new_val)); \
    }
           
void handle_ble_change(int change_count) {
    if (change_count > 0) {
        updateParams.count += change_count;
        ESP_LOGI(BLE_TAG, "Total %d changes applied from BLE", change_count);
        ESP_LOGI(BLE_TAG, "Total %d changes applied from BLE", updateParams.count);
    } else {
        ESP_LOGI(BLE_TAG, "No change detected in incoming BLE write");
    }
}



static int startup_settings_access(uint16_t conn_handle, uint16_t attr_handle,
struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {

    ESP_LOGI(BLE_TAG, "Received TLV Write:");
    const uint8_t *data = ctxt->om->om_data;
    uint16_t data_len = OS_MBUF_PKTLEN(ctxt->om);

    if (data_len < 1 || data[0] != 0x01) {
        ESP_LOGW(BLE_TAG, "Invalid type or empty data");
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    }

    int offset = 1; // skip type byte
    uint16_t temp_values[7];

    for (int i = 0; i < 7; i++) {
        if (offset >= data_len) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;

        uint8_t len = data[offset++];
        if (len == 0 || len > 2 || offset + len > data_len)
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;

        temp_values[i] = decode_le_uint16(&data[offset], len);
        offset += len;
    }

    // Define valid ranges
    const uint16_t min_values[7] = {180, 250, 50, 350, 100, 1000, 1000};
    const uint16_t max_values[7] = {210, 280, 250, 999, 200, 10000, 10000};

    // Validate all before applying
    for (int i = 0; i < 7; i++) {
        if (temp_values[i] < min_values[i] || temp_values[i] > max_values[i]) {
            ESP_LOGW(BLE_TAG, "Invalid value at index %d: %d (range %d-%d)",
                     i, temp_values[i], min_values[i], max_values[i]);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
    }

    // All values are valid – apply only if changed
    uint8_t change_count = 0;
    
    UPDATE_IF_CHANGED(core0params.startupSettings.gridLowerStart, (uint8_t)temp_values[0], gridLowerStart, "gridLowerStart");
    UPDATE_IF_CHANGED(core0params.startupSettings.gridUpperStart, temp_values[1], gridUpperStart, "gridUpperStart");
    UPDATE_IF_CHANGED(core0params.startupSettings.pvLowerStart, (uint8_t)temp_values[2], pvLowerStart, "pvLowerStart");
    UPDATE_IF_CHANGED(core0params.startupSettings.pvUpperStart, temp_values[3], pvUpperStart, "pvUpperStart");

    float new_residual = temp_values[4] / 100.0f;
    float new_risop    = temp_values[5] / 100.0f;
    float new_rison    = temp_values[6] / 100.0f;

    UPDATE_IF_FLOAT_CHANGED(core0params.startupSettings.residualCurrentTripMultiplier, new_residual, residualCurrentScale, "residualCurrentTripMultiplier");
    UPDATE_IF_FLOAT_CHANGED(core0params.startupSettings.Risop, new_risop, risoPUpper, "Risop");
    UPDATE_IF_FLOAT_CHANGED(core0params.startupSettings.Rison, new_rison, risoNUpper, "Rison");

    handle_ble_change(change_count);
    send_status_indication(conn_handle, attr_handle, 0x01, true);
    return 0;
}

    // --- READ OP ---
    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        ESP_LOGI(BLE_TAG, "Received TLV Read:");
        struct os_mbuf *om = ctxt->om;

        // Type byte
        uint8_t type = 0x01;
        os_mbuf_append(om, &type, 1);

        // Prepare values
        uint16_t values[7] = {
            core0params.startupSettings.gridLowerStart,
            core0params.startupSettings.gridUpperStart,
            core0params.startupSettings.pvLowerStart,
            core0params.startupSettings.pvUpperStart,
            (uint16_t)(core0params.startupSettings.residualCurrentTripMultiplier * 100.0f),
            (uint16_t)(core0params.startupSettings.Risop * 100.0f),
            (uint16_t)(core0params.startupSettings.Rison * 100.0f)
        };

        for (int i = 0; i < 7; i++) {
            uint8_t encoded[2];
            uint8_t len = encode_le_uint16(values[i], encoded);
            os_mbuf_append(om, &len, 1);
            os_mbuf_append(om, encoded, len);
        }


        ESP_LOGI(BLE_TAG, "Read Startup Settings: GridLS=%d, GridUS=%d, PVLS=%d, PVUS=%d, Residual=%.2f, Risop=%.2f, Rison=%.2f",

                 core0params.startupSettings.gridLowerStart,
                 core0params.startupSettings.gridUpperStart,
                 core0params.startupSettings.pvLowerStart,
                 core0params.startupSettings.pvUpperStart,
                 core0params.startupSettings.residualCurrentTripMultiplier,
                 core0params.startupSettings.Risop,
                 core0params.startupSettings.Rison);
        return 0;
    }

    send_status_indication(conn_handle, attr_handle, 0x01, false);
    return BLE_ATT_ERR_UNLIKELY;
}

static int trip_settings_access(uint16_t conn_handle, uint16_t attr_handle,
                                struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {

        ESP_LOGI(BLE_TAG, "Received TLV Write for TRIP settings");
        const uint8_t *data = ctxt->om->om_data;
        uint16_t data_len = OS_MBUF_PKTLEN(ctxt->om);

        if (data_len < 1) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        if (data[0] != 0x02) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;

        int offset = 1;

        uint16_t temp_values_fixed[13];
        float temp_grid_lower_frequency = 0.0f;
        float temp_grid_upper_frequency = 0.0f;
        uint32_t temp_pv_low_power_trip = 0;
        uint8_t temp_rcmu_trip_enabled = 0;

        for (int i = 0; i < 13; i++) {
            if (offset >= data_len) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
            uint8_t len = data[offset++];

            if (len == 0 || len > 2 || offset + len > data_len)
                return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;

            uint16_t val = decode_le_uint16(&data[offset], len);
            offset += len;

            if (i == 2) {
                temp_grid_lower_frequency = val / 10.0f;
            } else if (i == 3) {
                temp_grid_upper_frequency = val / 10.0f;
            } else {
                temp_values_fixed[i] = val;
            }
        }

        if (offset >= data_len) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        uint8_t len = data[offset++];
        if (len == 0 || len > 4 || offset + len > data_len)
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        temp_pv_low_power_trip = decode_le_uint32(&data[offset], len);
        offset += len;

        if (offset >= data_len) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        len = data[offset++];
        if (len != 1 || offset + len > data_len)
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        temp_rcmu_trip_enabled = data[offset++];

        const uint16_t min_values[13] = {
            180, 250, 440, 520, 400, 400, 10, 10, 10, 10, 50, 75, 75
        };
        const uint16_t max_values[13] = {
            210, 280, 470, 650, 999, 500, 100, 100, 100, 100, 100, 130, 130
        };

        for (int i = 0; i < 13; i++) {
            if (i == 2 || i == 3) continue;
            if (temp_values_fixed[i] < min_values[i] || temp_values_fixed[i] > max_values[i]) {
                ESP_LOGE(BLE_TAG, "Parameter %d out of range: %d (min %d, max %d)",
                         i + 1, temp_values_fixed[i], min_values[i], max_values[i]);
                return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
            }
        }

        if (temp_grid_lower_frequency < 44.0f || temp_grid_lower_frequency > 50.0f ||
            temp_grid_upper_frequency < 52.0f || temp_grid_upper_frequency > 65.0f) {
            ESP_LOGE(BLE_TAG, "Grid frequency out of range: LF=%.2f, UF=%.2f",
                     temp_grid_lower_frequency, temp_grid_upper_frequency);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        if (temp_pv_low_power_trip > 1000000) {
            ESP_LOGE(BLE_TAG, "PV Low Power Trip out of range: %lu", temp_pv_low_power_trip);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        if (temp_rcmu_trip_enabled > 1) {
            ESP_LOGE(BLE_TAG, "RCMU Trip value invalid: %d", temp_rcmu_trip_enabled);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

       uint8_t change_count=0;

    UPDATE_IF_CHANGED(core0params.tripSettings.gridUnderVoltage, temp_values_fixed[0], gridUndervoltage, "gridUnderVoltage");
    UPDATE_IF_CHANGED(core0params.tripSettings.gridUpperVoltage, temp_values_fixed[1], gridOvervoltage, "gridUpperVoltage");
    UPDATE_IF_FLOAT_CHANGED(core0params.tripSettings.gridLowerFrequency, temp_grid_lower_frequency, gridLowerFreq, "gridLowerFrequency");
    UPDATE_IF_FLOAT_CHANGED(core0params.tripSettings.gridUpperFrequency, temp_grid_upper_frequency, gridUpperFreq, "gridUpperFrequency");
    UPDATE_IF_CHANGED(core0params.tripSettings.pvOverVoltage, temp_values_fixed[4], pvOvervoltage, "pvOverVoltage");
    UPDATE_IF_CHANGED(core0params.tripSettings.dcLinkOverVoltage, temp_values_fixed[5], dcLinkOvervoltage   , "dcLinkOverVoltage");
    UPDATE_IF_CHANGED(core0params.tripSettings.pvSoftwareOverCurrent, temp_values_fixed[6], pvSwOvercurrent , "pvSoftwareOverCurrent");
    UPDATE_IF_CHANGED(core0params.tripSettings.pvHardwareOverCurrent, temp_values_fixed[7], pvHwOvercurrent , "pvHardwareOverCurrent");
    UPDATE_IF_CHANGED(core0params.tripSettings.gridSoftwareOverCurrent, temp_values_fixed[8],  gridSwOvercurrent , "gridSoftwareOverCurrent");
    UPDATE_IF_CHANGED(core0params.tripSettings.gridHardwareOverCurrent, temp_values_fixed[9],  gridHwOvercurrent , "gridHardwareOverCurrent");
    UPDATE_IF_CHANGED(core0params.tripSettings.pvInductorThermalTrip, temp_values_fixed[10], pvInductorThermalTrip, "pvInductorThermalTrip");
    UPDATE_IF_CHANGED(core0params.tripSettings.heatSinkThermalTrip, temp_values_fixed[11], heatsinkThermalTrip , "heatSinkThermalTrip");
    UPDATE_IF_CHANGED(core0params.tripSettings.gridInductorThermalTrip, temp_values_fixed[12], gridInductorThermalTrip, "gridInductorThermalTrip");
    UPDATE_IF_CHANGED(core0params.tripSettings.pvLowPowerTrip, temp_pv_low_power_trip,  pvLowPowerTrip  , "pvLowPowerTrip");
    UPDATE_IF_CHANGED(core0params.tripSettings.rcmuTripControl, temp_rcmu_trip_enabled, rcmuTrip , "rcmuTripControl");
        ESP_LOGI(BLE_TAG,
     "UV:%d, OV:%d, LF:%.2f, UF:%.2f, PVOV:%d, DCOV:%d, PV_SW_OC:%d, PV_HW_OC:%d, Grid_SW_OC:%d, Grid_HW_OC:%d, PV_TT:%d, HS_TT:%d, Grid_TT:%d, PV_LP:%lu, RCMU:%d",
     core0params.tripSettings.gridUnderVoltage, core0params.tripSettings.gridUpperVoltage,
     core0params.tripSettings.gridLowerFrequency, core0params.tripSettings.gridUpperFrequency,
     core0params.tripSettings.pvOverVoltage, core0params.tripSettings.dcLinkOverVoltage,
     core0params.tripSettings.pvSoftwareOverCurrent, core0params.tripSettings.pvHardwareOverCurrent,
     core0params.tripSettings.gridSoftwareOverCurrent, core0params.tripSettings.gridHardwareOverCurrent,
     core0params.tripSettings.pvInductorThermalTrip, core0params.tripSettings.heatSinkThermalTrip,
     core0params.tripSettings.gridInductorThermalTrip, core0params.tripSettings.pvLowPowerTrip,
     core0params.tripSettings.rcmuTripControl); 

        handle_ble_change(change_count);
        send_status_indication(conn_handle, trip_settings_val_handle, 0x02, true);
        return 0;
    }

    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        ESP_LOGI("TRIP_SETTINGS", "Received TLV Read..:");
        struct os_mbuf *om = ctxt->om;

        uint8_t type = 0x02;
        os_mbuf_append(om, &type, 1);

        uint16_t values[13] = {
            core0params.tripSettings.gridUnderVoltage,
            core0params.tripSettings.gridUpperVoltage,
            (uint16_t)(core0params.tripSettings.gridLowerFrequency * 10),
            (uint16_t)(core0params.tripSettings.gridUpperFrequency * 10),
            core0params.tripSettings.pvOverVoltage,
            core0params.tripSettings.dcLinkOverVoltage,
            core0params.tripSettings.pvSoftwareOverCurrent,
            core0params.tripSettings.pvHardwareOverCurrent,
            core0params.tripSettings.gridSoftwareOverCurrent,
            core0params.tripSettings.gridHardwareOverCurrent,
            core0params.tripSettings.pvInductorThermalTrip,
            core0params.tripSettings.heatSinkThermalTrip,
            core0params.tripSettings.gridInductorThermalTrip
        };

        for (int i = 0; i < 13; i++) {
            uint8_t tmp[2];
            uint8_t len = encode_le_uint16(values[i], tmp);
            os_mbuf_append(om, &len, 1);
            os_mbuf_append(om, tmp, len);
        }

        uint8_t tmp32[4];
        uint8_t len32 = encode_le_uint32(core0params.tripSettings.pvLowPowerTrip, tmp32);
        os_mbuf_append(om, &len32, 1);
        os_mbuf_append(om, tmp32, len32);

        uint8_t len8 = 1;
        uint8_t rcmu_value = core0params.tripSettings.rcmuTripControl;  // Copy bit-field to regular variable
        os_mbuf_append(om, &len8, 1);
        os_mbuf_append(om, &rcmu_value, 1);  // Use address of temp variable

        ESP_LOGE(BLE_TAG,
                 "UV:%d, OV:%d, LF:%.2f, UF:%.2f, PVOV:%d, DCOV:%d, PV_SW_OC:%d, PV_HW_OC:%d, Grid_SW_OC:%d, Grid_HW_OC:%d, PV_TT:%d, HS_TT:%d, Grid_TT:%d, PV_LP:%lu, RCMU:%d",
                 core0params.tripSettings.gridUnderVoltage, core0params.tripSettings.gridUpperVoltage,
                 core0params.tripSettings.gridLowerFrequency, core0params.tripSettings.gridUpperFrequency,
                 core0params.tripSettings.pvOverVoltage, core0params.tripSettings.dcLinkOverVoltage,
                 core0params.tripSettings.pvSoftwareOverCurrent, core0params.tripSettings.pvHardwareOverCurrent,
                 core0params.tripSettings.gridSoftwareOverCurrent, core0params.tripSettings.gridHardwareOverCurrent,
                 core0params.tripSettings.pvInductorThermalTrip, core0params.tripSettings.heatSinkThermalTrip,
                 core0params.tripSettings.gridInductorThermalTrip, core0params.tripSettings.pvLowPowerTrip,
                 core0params.tripSettings.rcmuTripControl);

        return 0;
    }

    send_status_indication(conn_handle, trip_settings_val_handle, 0x02, false);
    return BLE_ATT_ERR_UNLIKELY;
}

typedef enum{
   lagging=0,
   leading=1
}fixed_type;

static int inverter_mode_settings_access(uint16_t conn_handle, uint16_t attr_handle, struct ble_gatt_access_ctxt *ctxt, void *arg) {

if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
    const uint8_t *data = ctxt->om->om_data;
    uint16_t data_len = OS_MBUF_PKTLEN(ctxt->om);

    if (data_len < 1 || data[0] != TLV_TYPE_INVERTER_MODE_SETTINGS) {
        ESP_LOGI(BLE_TAG, "Invalid type or length: type=0x%02x, len=%u", data[0], data_len);
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    }

    int offset = 1;
    uint8_t change_count = 0;

    // --- Mode (uint8_t)
    if (offset >= data_len) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    uint8_t len = data[offset++];
    if (len != 1 || offset + len > data_len) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    uint8_t mode = data[offset++];
    if (mode < MODE_UPF || mode > MODE_FIXED_POWER_FACTOR)
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;

    // --- Active Power (uint32_t)
    if (offset >= data_len) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    len = data[offset++];
    if (len == 0 || len > 4 || offset + len > data_len) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    uint32_t active_power = decode_le_uint32(&data[offset], len);
    offset += len;
    if (active_power < 100 || active_power > 1000000) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;

    // --- Reactive Power (int32_t, offset +1,000,000)
    if (offset >= data_len) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    len = data[offset++];
    if (len == 0 || len > 4 || offset + len > data_len) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    uint32_t rp_encoded = decode_le_uint32(&data[offset], len);
    offset += len;
    int32_t reactive_power = (int32_t)rp_encoded - 1000000;
    if (reactive_power < -1000000 || reactive_power > 1000000) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;

    // --- Fixed Power Factor
    if (offset >= data_len) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    len = data[offset++];
    if (len == 0 || len > 2 || offset + len > data_len) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    uint16_t fpf_encoded = decode_le_uint16(&data[offset], len);
    offset += len;
    float fixed_pf = ((int)fpf_encoded - 100) / 100.0f;
    if (fixed_pf < 0.80f || fixed_pf > 1.00f) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;

    // //fixed power factor type
    len=data[offset++];
    uint8_t fixed_type=data[offset++];
    if(fixed_type!=LAGGING_FPF && fixed_type!=LEADING_FPF){
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    }


    UPDATE_IF_CHANGED(core0params.generalConfig.inverterMode, mode, inverterMode, "inverterMode");
    UPDATE_IF_CHANGED(core0params.generalConfig.activePowerControl, active_power, activePowerControl, "activePowerControl");
    UPDATE_IF_CHANGED(core0params.generalConfig.reactivePowerControl, reactive_power, reactivePowerControl, "reactivePowerControl");
    UPDATE_IF_FLOAT_CHANGED(core0params.generalConfig.fixedPowerFactor, fixed_pf, fixedPowerFactor, "fixedPowerFactor");
    UPDATE_IF_CHANGED(core0params.generalConfig.fixedPFType,fixed_type,fixedPFType ,"fixedpftype");

    handle_ble_change(change_count);

    ESP_LOGI(BLE_TAG, "Inverter Mode Updated: Mode=%d, AP=%lu, RP=%ld, FPF=%.2f",
             core0params.generalConfig.inverterMode,
             core0params.generalConfig.activePowerControl,
             core0params.generalConfig.reactivePowerControl,
             core0params.generalConfig.fixedPowerFactor);

    send_status_indication(conn_handle, attr_handle, TLV_TYPE_INVERTER_MODE_SETTINGS, true);
    ESP_LOGI(BLE_TAG, "Inverter RP=%ld,", core0params.generalConfig.reactivePowerControl);
    return 0;
}

    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        struct os_mbuf *om = ctxt->om;

        // Type
        uint8_t type = TLV_TYPE_INVERTER_MODE_SETTINGS;
        os_mbuf_append(om, &type, 1);

        // Mode (uint8_t)
        append_lv_uint8(om, core0params.generalConfig.inverterMode);

        // Active Power (uint32_t)
        append_lv_uint32(om, core0params.generalConfig.activePowerControl);

        // Reactive Power (int32_t offset +1,000,000)
        append_lv_uint32(om, (uint32_t)(core0params.generalConfig.reactivePowerControl + 1000000));

        // Fixed Power Factor (encoded: (fpf * 100) + 100)
        int16_t fpf_encoded = (int16_t)(core0params.generalConfig.fixedPowerFactor * 100.0f + 100);
        append_lv_uint16(om, fpf_encoded);

        append_lv_uint8(om, core0params.generalConfig.fixedPFType);
        ESP_LOGI(BLE_TAG, "Inverter Mode Read: Mode=%d, AP=%lu, RP=%ld, FPF=%.2f,%u",
                 core0params.generalConfig.inverterMode,
                 core0params.generalConfig.activePowerControl,
                 core0params.generalConfig.reactivePowerControl,
                 core0params.generalConfig.fixedPowerFactor,
                 core0params.generalConfig.fixedPFType);

        return 0;
    }

    send_status_indication(conn_handle, attr_handle, TLV_TYPE_INVERTER_MODE_SETTINGS, false);
    return BLE_ATT_ERR_UNLIKELY;
}

// MPPT Mode Settings Access
static int mppt_mode_settings_access(uint16_t conn_handle, uint16_t attr_handle,
struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        ESP_LOGI(BLE_TAG, "Received TLV Write for MPPT Mode:");
        const uint8_t *data = ctxt->om->om_data;
        uint16_t data_len = OS_MBUF_PKTLEN(ctxt->om);

        if (data_len < 1 || data[0] != 0x04) {
            send_status_indication(conn_handle, mppt_mode_val_handle, 0x04, false);
            ESP_LOGW(BLE_TAG, "Invalid type or empty write");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        int offset = 1;
        uint8_t temp_values[2];

        for (int i = 0; i < 2; i++) {
            if (offset >= data_len) {
                ESP_LOGW(BLE_TAG, "Offset out of bounds at param %d", i + 1);
                send_status_indication(conn_handle, mppt_mode_val_handle, 0x04, false);
                return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
            }

            uint8_t len = data[offset++];
            if (offset + len > data_len || len != 1) {
                ESP_LOGW(BLE_TAG, "Invalid length at param %d: %d", i + 1, len);
                send_status_indication(conn_handle, mppt_mode_val_handle, 0x04, false);
                return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
            }

            temp_values[i] = data[offset++];
            if (temp_values[i] < 1 || temp_values[i] > 10) {
                ESP_LOGW(BLE_TAG, "Param %d out of range: %d", i + 1, temp_values[i]);
                send_status_indication(conn_handle, mppt_mode_val_handle, 0x04, false);
                return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
            }
        }



        //ADDED NEW
        uint8_t change_count = 0;

    UPDATE_IF_CHANGED(core0params.generalConfig.mpptMode, temp_values[0], mpptMode, "mpptMode");
    UPDATE_IF_CHANGED(core0params.generalConfig.noOfMPPTTrackers, temp_values[1],  numMpptTrackers  , "noOfMPPTTrackers");

        // // Save to struct
        // core0params.generalConfig.mpptMode = temp_values[0];
        // core0params.generalConfig.noOfMPPTTrackers = temp_values[1];
      
          handle_ble_change(change_count);
        ESP_LOGE(BLE_TAG, "MPPT Mode updated: Mode = %d, Trackers = %d",
                 core0params.generalConfig.mpptMode,
                 core0params.generalConfig.noOfMPPTTrackers);

        send_status_indication(conn_handle, mppt_mode_val_handle, 0x04, true);
        return 0;
    }

    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        ESP_LOGI(BLE_TAG, "Received TLV Read for MPPT Mode:");
        struct os_mbuf *om = ctxt->om;

        uint8_t type = 0x04;
        os_mbuf_append(om, &type, 1);

        // Append mpptMode
        append_lv_uint8(om, core0params.generalConfig.mpptMode);

        // Append noOfMPPTTrackers
        append_lv_uint8(om, core0params.generalConfig.noOfMPPTTrackers);

        ESP_LOGI(BLE_TAG, "MPPT Mode read: Mode = %d, Trackers = %d",
                 core0params.generalConfig.mpptMode,
                 core0params.generalConfig.noOfMPPTTrackers);
        return 0;
    }

    send_status_indication(conn_handle, mppt_mode_val_handle, 0x04, false);
    ESP_LOGI(BLE_TAG, "Unsupported operation for MPPT Mode: %d", ctxt->op);
    return BLE_ATT_ERR_UNLIKELY;
}


// RESTART TIMER


static int restart_timer_settings_access(uint16_t conn_handle, uint16_t attr_handle,struct ble_gatt_access_ctxt *ctxt, void *arg) {

    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        ESP_LOGI(BLE_TAG, "Received TLV Write for Restart Timer:");
        const uint8_t *data = ctxt->om->om_data;
        uint16_t data_len = OS_MBUF_PKTLEN(ctxt->om);

        if (data_len < 1 || data[0] != 0x08) {
            send_status_indication(conn_handle, set_restart_timer_val_handle, 0x08, false);
            ESP_LOGI(BLE_TAG, "Invalid type or empty data");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        int offset = 1;
        if (offset >= data_len) {
            send_status_indication(conn_handle, set_restart_timer_val_handle, 0x08, false);
            ESP_LOGI(BLE_TAG, "offset >= data_len");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        uint8_t len = data[offset++];
        if (offset + len > data_len || len < 1 || len > 2) {
            ESP_LOGI(BLE_TAG, "Invalid length: %d", len);
            send_status_indication(conn_handle, set_restart_timer_val_handle, 0x08, false);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        uint16_t temp_value = decode_le_uint16(&data[offset], len);

        if (temp_value < 5 || temp_value > 50) {
            ESP_LOGE(BLE_TAG, "Restart Timer out of range: %d (min: 5, max: 50)", temp_value);
            send_status_indication(conn_handle, set_restart_timer_val_handle, 0x08, false);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        // Update new structure variable
        // core0params.tripSettings.restartTimer = temp_value;
        uint8_t change_count = 0;

        // Use macro to update value and set flag if changed
         UPDATE_IF_CHANGED(core0params.tripSettings.restartTimer, temp_value, restartTimer, "restartTimer");

        handle_ble_change(change_count);


        ESP_LOGI(BLE_TAG, "Restart Timer updated: %d", core0params.tripSettings.restartTimer);


        send_status_indication(conn_handle, set_restart_timer_val_handle, 0x08, true);
        return 0;
    }

    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        ESP_LOGI(BLE_TAG, "Received TLV Read for Restart Timer:");
        struct os_mbuf *om = ctxt->om;

        uint8_t type = 0x0a;
        os_mbuf_append(om, &type, 1);

        uint8_t tmp[2];
        uint8_t len = encode_le_uint16(core0params.tripSettings.restartTimer, tmp);
        os_mbuf_append(om, &len, 1);
        os_mbuf_append(om, tmp, len);

        ESP_LOGI(BLE_TAG, "Restart Timer read: %d", core0params.tripSettings.restartTimer);

        return 0;
    }

    send_status_indication(conn_handle, set_restart_timer_val_handle, 0x0a, false);
    ESP_LOGI(BLE_TAG, "Unsupported operation for Restart Timer: %d", ctxt->op);
    return BLE_ATT_ERR_UNLIKELY;
}


//SET DATE AND TIME
static int date_time_access(uint16_t conn_handle, uint16_t attr_handle,
                            struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        ESP_LOGI(BLE_TAG, "Received TLV Write for Date/Time:");
        const uint8_t *data = ctxt->om->om_data; // Incoming BLE packet
        uint16_t data_len = OS_MBUF_PKTLEN(ctxt->om); // Length of message

        // Validate packet
        //ensure datalen is 1
        if (data_len < 1) {
            send_status_indication(conn_handle, date_time_val_handle, 0x05, false);
            ESP_LOGE(BLE_TAG, "data_len < 1");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        //ensure type is 05 
        if (data[0] != 0x05) {
            send_status_indication(conn_handle, date_time_val_handle, 0x05, false);
            ESP_LOGE(BLE_TAG, "data[0] != 0x05");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        // Parse Date length
        int offset = 1; // Skip type byte
        if (offset >= data_len) {
            send_status_indication(conn_handle, date_time_val_handle, 0x05, false);
            ESP_LOGE(BLE_TAG, "offset >= data_len for date length");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        uint8_t date_len = data[offset++];//data[1] contains length of the date that will be date len , so extracting the date length 
      

        // Decode Date values (4 bytes)
        if (offset + 4 > data_len) {
            send_status_indication(conn_handle, date_time_val_handle, 0x05, false);
            ESP_LOGE(BLE_TAG, "Insufficient data for Date values");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        uint8_t date_values[4];
        for (int i = 0; i < 4; i++) {
            date_values[i] = data[offset++];//data[2,3,4,5]
        }
       //offset = 6
        // Decode little-endian uint16_t for year
        uint16_t decode_le_uint16(const uint8_t *data) {
            return (uint16_t)data[0] | ((uint16_t)data[1] << 8);
        }

        // Validate Date values
        uint8_t dd = date_values[0];
        uint8_t mm = date_values[1];
        uint16_t yy = decode_le_uint16(&date_values[2]);
        //date_values[2] is giving the address of index 2 so decodee_le_uint16 reads at 2 and 3
        if (dd < 1 || dd > 31) {
            ESP_LOGE(BLE_TAG, "Invalid day: %d (must be 1-31)", dd);
            send_status_indication(conn_handle, date_time_val_handle, 0x05, false);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        if (mm < 1 || mm > 12) {
            ESP_LOGE(BLE_TAG, "Invalid month: %d (must be 1-12)", mm);
            send_status_indication(conn_handle, date_time_val_handle, 0x05, false);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        if (yy > 9999) {
            ESP_LOGE(BLE_TAG, "Invalid year: %d (must be 0-9999)", yy);
            send_status_indication(conn_handle, date_time_val_handle, 0x05, false);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        ESP_LOGI(BLE_TAG, "Parsed Date: %02d:%02d:%04d", dd, mm, yy);
        ESP_LOGI(BLE_TAG, "Day: %d, Month: %d, Year: %d", dd, mm, yy);

        // Parse Time length
        if (offset >= data_len) {
            send_status_indication(conn_handle, date_time_val_handle, 0x05, false);
            ESP_LOGE(BLE_TAG, "offset >= data_len for time length");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        //offset =6
        uint8_t time_len = data[offset++];//data[7] contains length of time 
        if (time_len != 0x03) {
            send_status_indication(conn_handle, date_time_val_handle, 0x05, false);
            ESP_LOGE(BLE_TAG, "Invalid time length: %d (expected 3)", time_len);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        // Decode Time values (3 bytes)
        if (offset + 3 > data_len) {
            send_status_indication(conn_handle, date_time_val_handle, 0x05, false);
            ESP_LOGE(BLE_TAG, "Insufficient data for Time values");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        uint8_t time_values[3];
        for (int i = 0; i < 3; i++) {
            time_values[i] = data[offset++];
        }
             
        // Validate Time values
        uint8_t hh = time_values[0];
        uint8_t min = time_values[1];
        uint8_t ss = time_values[2];
        if (hh > 23) {
            ESP_LOGE(BLE_TAG, "Invalid hour: %d (must be 0-23)", hh);
            send_status_indication(conn_handle, date_time_val_handle, 0x05, false);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        if (mm > 59) {
            ESP_LOGE(BLE_TAG, "Invalid minute: %d (must be 0-59)", mm);
            send_status_indication(conn_handle, date_time_val_handle, 0x05, false);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        if (ss > 59) {
            ESP_LOGE(BLE_TAG, "Invalid second: %d (must be 0-59)", ss);
            send_status_indication(conn_handle, date_time_val_handle, 0x05, false);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        ESP_LOGI(BLE_TAG, "Parsed Time: %02d:%02d:%02d", hh, min, ss);
        ESP_LOGI(BLE_TAG, "hh: %d, min: %d, ss: %d", hh, min, ss);

        // Apply date and time (placeholder for system-specific logic)
        // TODO: Implement logic to set system date/time
        // Example: Update RTC or system clock with dd, mm, yy, hh, mm, ss
        // For now, assume success if validation passes
        setDate(dd, mm, (uint8_t)(yy % 100));  // Pass only 2-digit year to RTC
        setTime(hh, min, ss);

        struct tm current_time;
        readDateTime(&current_time);

        // To set date time from external RTC to internal ESP32 RTC: Update flags (used in core0_task in main file)
        isInvalidTime = false;
        flag.is_external_date_time_set = false;

        ESP_LOGI(BLE_TAG, "Current Time: %02d-%02d-%04d %02d:%02d:%02d",
         current_time.tm_mday,
         current_time.tm_mon + 1,         // Months are 0–11 in struct tm
         current_time.tm_year + 1900,     // Years since 1900
         current_time.tm_hour,
         current_time.tm_min,
         current_time.tm_sec);

        send_status_indication(conn_handle, date_time_val_handle, 0x05, true); // Success indication (0x05 0x01)
        return 0; // Success
    }

    // Read operations not supported
    ESP_LOGI(BLE_TAG, "Read operation not permitted for Date/Time");
    return BLE_ATT_ERR_READ_NOT_PERMITTED;
}

//CLEAR ENERGY DATA
static int clear_energy_data_access(uint16_t conn_handle, uint16_t attr_handle,
                                   struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        ESP_LOGI(BLE_TAG, "Received TLV Write for Clear Energy Data:");
        const uint8_t *data = ctxt->om->om_data; // Incoming BLE packet
        uint16_t data_len = OS_MBUF_PKTLEN(ctxt->om); // Length of message

        // Validate data length and type
        if (data_len < 1) {
            send_status_indication(conn_handle, clear_energy_data_val_handle, 0x06, false);
            ESP_LOGI(BLE_TAG, "data_len < 1");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        if (data[0] != 0x06) {
            send_status_indication(conn_handle, clear_energy_data_val_handle, 0x06, false);
            ESP_LOGI(BLE_TAG, "data[0] != 0x06");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        // Parse TLV
        int offset = 1; // Skip type byte
        if (offset >= data_len) {
            send_status_indication(conn_handle, clear_energy_data_val_handle, 0x06, false);
            ESP_LOGI(BLE_TAG, "offset >= data_len");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        uint8_t len = data[offset++];
        if (offset + len > data_len || len != 1) {
            send_status_indication(conn_handle, clear_energy_data_val_handle, 0x06, false);
            ESP_LOGI(BLE_TAG, "Invalid length: %d", len);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        // Decode value
        uint8_t value = data[offset];
        if (value != 1) {
            ESP_LOGE(BLE_TAG, "Invalid Clear Energy Data value: %d (must be 1)", value);
            send_status_indication(conn_handle, clear_energy_data_val_handle, 0x06, false);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        // Perform clear action for value = 1
        // TODO: Implement energy data clearing logic here

        ESP_LOGI(BLE_TAG, "Clearing energy data");

        send_status_indication(conn_handle, clear_energy_data_val_handle, 0x06, true); // Success indication (0x06 0x01)
        return 0; // Success
    }

    // Read operations not supported
    ESP_LOGI(BLE_TAG, "Read operation not permitted for Clear Energy Data");
    return BLE_ATT_ERR_READ_NOT_PERMITTED;
}

//CLEAR FAULT FIFO DATA
static int clear_fault_fifo_data_access(uint16_t conn_handle, uint16_t attr_handle,struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        ESP_LOGI(BLE_TAG, "Received TLV Write for Clear Energy Data:");
        const uint8_t *data = ctxt->om->om_data; // Incoming BLE packet
        uint16_t data_len = OS_MBUF_PKTLEN(ctxt->om); // Length of message

        // Validate data length and type
        if (data_len < 1) {
            send_status_indication(conn_handle, clear_fault_fifo_val_handle, 0x07, false);
            ESP_LOGI(BLE_TAG, "data_len < 1");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        if (data[0] != 0x07) {
            send_status_indication(conn_handle, clear_fault_fifo_val_handle, 0x07, false);
            ESP_LOGI(BLE_TAG, "data[0] != 0x07");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        // Parse TLV
        int offset = 1; // Skip type byte
        if (offset >= data_len) {
            send_status_indication(conn_handle, clear_fault_fifo_val_handle, 0x07, false);
            ESP_LOGI(BLE_TAG, "offset >= data_len");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        uint8_t len = data[offset++];
        if (offset + len > data_len || len != 1) {
            send_status_indication(conn_handle, clear_fault_fifo_val_handle, 0x07, false);
            ESP_LOGI(BLE_TAG, "Invalid length: %d", len);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        // Decode value
        uint8_t value = data[offset];
        if (value != 1) {
            ESP_LOGE(BLE_TAG, "Invalid fault fifo Data value: %d (must be 1)", value);
            send_status_indication(conn_handle, clear_fault_fifo_val_handle, 0x07, false);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        // Perform clear action for value = 1
        // TODO: Implement energy data clearing logic here
        clear_all_faults();
        ESP_LOGI(BLE_TAG, "Clearing fault fifo data");

        send_status_indication(conn_handle, clear_fault_fifo_val_handle, 0x07, true); // Success indication (0x07 0x01)
        return 0; // Success
    }

    // Read operations not supported
    ESP_LOGI(BLE_TAG, "Read operation not permitted for Clear Energy Data");
    return BLE_ATT_ERR_READ_NOT_PERMITTED;
}

//ON OFF SETTINGS
static int onoff_setting_access(uint16_t conn_handle, uint16_t attr_handle,
                                struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        ESP_LOGI(BLE_TAG, "Received TLV Write for ON/OFF Setting:");
        const uint8_t *data = ctxt->om->om_data;
        uint16_t data_len = OS_MBUF_PKTLEN(ctxt->om);

        if (data_len < 1) {
            send_status_indication(conn_handle, on_off_settings_val_handle, 0x0b, false);
            ESP_LOGI(BLE_TAG, "data_len < 1");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        if (data[0] != 0x0b) {
            send_status_indication(conn_handle, on_off_settings_val_handle, 0x0b, false);
            ESP_LOGI(BLE_TAG, "data[0] != 0x0b");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        int offset = 1;
        if (offset >= data_len) {
            send_status_indication(conn_handle, on_off_settings_val_handle, 0x0b, false);
            ESP_LOGI(BLE_TAG, "offset >= data_len");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        uint8_t len = data[offset++];
        if (offset + len > data_len || len != 1) {
            send_status_indication(conn_handle, on_off_settings_val_handle, 0x0b, false);
            ESP_LOGI(BLE_TAG, "Invalid length: %d", len);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        uint8_t value = data[offset];
        if (value != 0 && value != 1) {
            ESP_LOGE(BLE_TAG, "Invalid ON/OFF value: %d (must be 0 or 1)", value);
            send_status_indication(conn_handle, on_off_settings_val_handle, 0x0b, false);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        // Update the configuration struct
        // core0params.generalConfig.inverterOnOffCommand = value;
        uint8_t change_count = 0;
        UPDATE_IF_CHANGED(core0params.generalConfig.inverterOnOffCommand, value, inverterOnOff, "inverterOnOffCommand");
       
       handle_ble_change(change_count);

        ESP_LOGI(BLE_TAG, "ON/OFF Setting updated: %s", value ? "ON" : "OFF");
        send_status_indication(conn_handle, on_off_settings_val_handle, 0x0b, true);
        return 0;
    }

    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        ESP_LOGI(BLE_TAG, "Received TLV Read for ON/OFF Setting:");
        struct os_mbuf *om = ctxt->om;

        uint8_t type = 0x0b;
        os_mbuf_append(om, &type, 1);

        uint8_t tmp[4];
        uint8_t len = encode_le_uint32((uint32_t)core0params.generalConfig.inverterOnOffCommand, tmp);
        os_mbuf_append(om, &len, 1);
        uint8_t temp_value = core0params.generalConfig.inverterOnOffCommand;
        os_mbuf_append(om, &temp_value, 1);


        ESP_LOGI(BLE_TAG, "ON/OFF Setting read: %s", core0params.generalConfig.inverterOnOffCommand ? "ON" : "OFF");
        return 0;
    }

    send_status_indication(conn_handle, on_off_settings_val_handle, 0x0b, false);
    ESP_LOGI(BLE_TAG, "Unsupported operation for ON/OFF Setting: %d", ctxt->op);
    return BLE_ATT_ERR_UNLIKELY;
}

//ZERO EXPORT CONTROL
static int zero_export_control_access(uint16_t conn_handle, uint16_t attr_handle,struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        ESP_LOGI(BLE_TAG, "Received TLV Write for Zro Export Control");
        const uint8_t *data = ctxt->om->om_data; // Incoming BLE packet
        uint16_t data_len = OS_MBUF_PKTLEN(ctxt->om); // Length of message

        // Validate data length and type
        if (data_len < 1) {
            send_status_indication(conn_handle, zero_export_control_val_handle, 0x0c, false);
            ESP_LOGI(BLE_TAG, "data_len < 1");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        if (data[0] != 0x0c) {
            send_status_indication(conn_handle, zero_export_control_val_handle, 0x0c, false);
            ESP_LOGI(BLE_TAG, "data[0] != 0x0c");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        // Parse TLV
        int offset = 1; // Skip type byte
        if(offset >= data_len) {
            send_status_indication(conn_handle, zero_export_control_val_handle, 0x0c, false);
            ESP_LOGI(BLE_TAG, "offset >= data_len");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        uint8_t len = data[offset++];
        if(offset + len > data_len || len != 1) {
            send_status_indication(conn_handle, zero_export_control_val_handle, 0x0c, false);
            ESP_LOGI(BLE_TAG, "Invalid length: %d", len);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        // Decode value
        uint8_t value = data[offset];
        if (value != 0 && value != 1) {
            ESP_LOGE(BLE_TAG, "Invalid zero export value: %d (must be 0 or 1)", value);
            send_status_indication(conn_handle, zero_export_control_val_handle, 0x0b, false);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

            // Apply only if changed
        uint8_t change_count = 0;
        UPDATE_IF_CHANGED(core0params.generalConfig.zecControl, value, zeroExportControl, "zeroExportControl");

        handle_ble_change(change_count);

        ESP_LOGI(BLE_TAG, "Zero export control settings updated: %s", value ? "ENABLED" : "DISABLED");
        send_status_indication(conn_handle,zero_export_control_val_handle, 0x0c, true); // Success indication (0x01 0x01)
        return 0; // Success
    }

    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        ESP_LOGI(BLE_TAG, "Received TLV Read for Zero Export Control");
        struct os_mbuf *om = ctxt->om;

        // Write type byte
        uint8_t type = 0x0c;
        os_mbuf_append(om, &type, 1);

        // Write length and value
        uint8_t tmp[4];
        uint8_t len = encode_le_uint32((uint32_t)core0params.generalConfig.zecControl, tmp);
        // uint8_t len = 1; // Always 1 byte for ON/OFF
        os_mbuf_append(om, &len, 1);
        uint8_t temp_value = core0params.generalConfig.zecControl;
        os_mbuf_append(om, &temp_value, 1);
        ESP_LOGI(BLE_TAG, "Zero Export Control read: %s", core0params.generalConfig.zecControl ? "enabled" : "disabled");
        return 0; // Success
    }

    // Handle unsupported operations
    send_status_indication(conn_handle, zero_export_control_val_handle, 0x0c, false);
    ESP_LOGI(BLE_TAG, "Unsupported operation for Zero Export Control: %d", ctxt->op);
    return BLE_ATT_ERR_UNLIKELY;
}

//CALIBRATION SETTINGS
static int calibration_settings_access(uint16_t conn_handle, uint16_t attr_handle, struct ble_gatt_access_ctxt *ctxt, void *arg) {

        if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {

        ESP_LOGI(BLE_TAG, "Received Calibration Write");
        const uint8_t *data = ctxt->om->om_data;
        uint16_t data_len = OS_MBUF_PKTLEN(ctxt->om);

        if (data_len < 1 || data[0] != 0x0a) {
            send_status_indication(conn_handle, attr_handle, 0x0a, false);

            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        int offset = 1;
        int16_t raw_values[14];

        for (int i = 0; i < 14; i++) {
            if (offset >= data_len) {
                send_status_indication(conn_handle, attr_handle, 0x0a, false);

                return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
            }

            uint8_t len = data[offset++];

            if (len == 0 || len > 2 || offset + len > data_len) {
                send_status_indication(conn_handle, attr_handle, 0x0a, false);

                return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
            }

            raw_values[i] = (int16_t)decode_le_uint16(&data[offset], len);
            offset += len;
        }

        // Decode and convert to physical values
        float temp_grid_voltage_multiplier    = raw_values[0] / 100.0f;
        float temp_grid_current_multiplier    = raw_values[1] / 100.0f;
        float temp_pv_voltage_multiplier      = raw_values[2] / 100.0f;
        int   temp_pv_voltage_offset          = raw_values[3] - 10;
        float temp_pv_current_multiplier      = raw_values[4] / 100.0f;
        float temp_pv_current_offset          = (raw_values[5] - 100) / 100.0f;
        float temp_dc_voltage_multiplier      = raw_values[6] / 100.0f;
        int   temp_dc_voltage_offset          = raw_values[7] - 10;
        float temp_pos_dc_voltage_multiplier  = raw_values[8] / 100.0f;
        int   temp_pos_dc_voltage_offset      = raw_values[9] - 10;
        float temp_neg_dc_voltage_multiplier  = raw_values[10] / 100.0f;
        int   temp_neg_dc_voltage_offset      = raw_values[11] - 10;
        float temp_rcmu_offset                = (raw_values[12] - 100) / 100.0f;
        float temp_zec_multiplier             = raw_values[13] / 100.0f;

        // Range validation before applying
        bool in_range =
            temp_grid_voltage_multiplier   >= 0.90f && temp_grid_voltage_multiplier   <= 1.10f &&
            temp_grid_current_multiplier   >= 0.90f && temp_grid_current_multiplier   <= 1.10f &&
            temp_pv_voltage_multiplier     >= 0.90f && temp_pv_voltage_multiplier     <= 1.10f &&
            temp_pv_voltage_offset         >= -10   && temp_pv_voltage_offset         <= 10 &&
            temp_pv_current_multiplier     >= 0.90f && temp_pv_current_multiplier     <= 1.10f &&
            temp_pv_current_offset         >= -1.0f && temp_pv_current_offset         <= 1.0f &&
            temp_dc_voltage_multiplier     >= 0.90f && temp_dc_voltage_multiplier     <= 1.10f &&
            temp_dc_voltage_offset         >= -10   && temp_dc_voltage_offset         <= 10 &&
            temp_pos_dc_voltage_multiplier >= 0.90f && temp_pos_dc_voltage_multiplier <= 1.10f &&
            temp_pos_dc_voltage_offset     >= -10   && temp_pos_dc_voltage_offset     <= 10 &&
            temp_neg_dc_voltage_multiplier >= 0.90f && temp_neg_dc_voltage_multiplier <= 1.10f &&
            temp_neg_dc_voltage_offset     >= -10   && temp_neg_dc_voltage_offset     <= 10 &&
            temp_rcmu_offset               >= -1.0f && temp_rcmu_offset               <= 1.0f &&
            temp_zec_multiplier            >= 0.90f && temp_zec_multiplier            <= 1.10f;

        if (!in_range) {
            ESP_LOGE(BLE_TAG, "One or more calibration parameters out of range");
            send_status_indication(conn_handle, attr_handle, 0x0a, false);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        // Apply values
        uint8_t change_count = 0;

        UPDATE_IF_FLOAT_CHANGED(core0params.calSettings.gridVoltageMultiplier, temp_grid_voltage_multiplier,gridVoltageScale,"Grid voltage multiplier");
        UPDATE_IF_FLOAT_CHANGED(core0params.calSettings.gridCurrentMultiplier, temp_grid_current_multiplier,gridCurrentScale,"grid current multiplier");
        UPDATE_IF_FLOAT_CHANGED(core0params.calSettings.pvVoltageMultiplier, temp_pv_voltage_multiplier,pvVoltageScale,"pv voltage multiplier");
        UPDATE_IF_CHANGED(core0params.calSettings.pvVoltageOffset, temp_pv_voltage_offset, pvVoltageOffset,"pv voltage offset");
        UPDATE_IF_FLOAT_CHANGED(core0params.calSettings.pvCurrentMultiplier, temp_pv_current_multiplier, pvCurrentScale,"pv current multiplier");
        UPDATE_IF_FLOAT_CHANGED(core0params.calSettings.pvCurrentOffset, temp_pv_current_offset, pvCurrentOffset, "pv current offset");
        UPDATE_IF_FLOAT_CHANGED(core0params.calSettings.dcLinkVoltageMultiplier, temp_dc_voltage_multiplier, dcLinkVoltageScale, "dc link voltage multiplier");
        UPDATE_IF_CHANGED(core0params.calSettings.dcVoltageOffset, temp_dc_voltage_offset, dcVoltageOffset, "dc voltage offset");
        UPDATE_IF_FLOAT_CHANGED(core0params.calSettings.positiveDcLinkVoltageMultiplier, temp_pos_dc_voltage_multiplier, dcLinkPosVoltageScale ,"positive dc link voltage multiplier");
        UPDATE_IF_CHANGED(core0params.calSettings.positiveDcVoltageOffset, temp_pos_dc_voltage_offset, dcPosVoltageOffset, "positive dc voltage offset");
        UPDATE_IF_FLOAT_CHANGED(core0params.calSettings.negativeDcLinkVoltageMultiplier, temp_neg_dc_voltage_multiplier,dcLinkNegVoltageScale,"negative dc link voltage multiplier");
        UPDATE_IF_CHANGED(core0params.calSettings.negativeDcVoltageOffset, temp_neg_dc_voltage_offset, dcNegVoltageOffset,"negative dc voltage offset");
        UPDATE_IF_FLOAT_CHANGED(core0params.calSettings.residualCurrentOffset, temp_rcmu_offset, residualCurrentOffset,"residual current offset");
        UPDATE_IF_FLOAT_CHANGED(core0params.calSettings.zecCurrentMultiplier, temp_zec_multiplier, zecCurrentScale, "zec current multiplier" );


        handle_ble_change(change_count);

        ESP_LOGI(BLE_TAG, "Calibration updated by BLE. %d parameter(s) changed.", change_count);
        send_status_indication(conn_handle, attr_handle, 0x0a, true);

        return 0;
    }



    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        ESP_LOGI(BLE_TAG, "Received Calibration Read");

        struct os_mbuf *om = ctxt->om;
        uint8_t type = 0x0a;
        os_mbuf_append(om, &type, 1);

        int16_t values[14] = {
            (int16_t)(core0params.calSettings.gridVoltageMultiplier * 100),
            (int16_t)(core0params.calSettings.gridCurrentMultiplier * 100),
            (int16_t)(core0params.calSettings.pvVoltageMultiplier * 100),
            (int16_t)(core0params.calSettings.pvVoltageOffset + 10),
            (int16_t)(core0params.calSettings.pvCurrentMultiplier * 100),
            (int16_t)(core0params.calSettings.pvCurrentOffset * 100 + 100),
            (int16_t)(core0params.calSettings.dcLinkVoltageMultiplier * 100),
            (int16_t)(core0params.calSettings.dcVoltageOffset + 10),
            (int16_t)(core0params.calSettings.positiveDcLinkVoltageMultiplier * 100),
            (int16_t)(core0params.calSettings.positiveDcVoltageOffset + 10),
            (int16_t)(core0params.calSettings.negativeDcLinkVoltageMultiplier * 100),
            (int16_t)(core0params.calSettings.negativeDcVoltageOffset + 10),
            (int16_t)(core0params.calSettings.residualCurrentOffset * 100 + 100),
            (int16_t)(core0params.calSettings.zecCurrentMultiplier * 100)
        };

        for (int i = 0; i < 14; i++) {
            uint8_t tmp[2];
            uint8_t len = encode_le_uint16((uint16_t)values[i], tmp);
            os_mbuf_append(om, &len, 1);
            os_mbuf_append(om, tmp, len);
        }
        ESP_LOGI(BLE_TAG, "Read Calibration Param 1: Grid Voltage Multiplier = %.2f", core0params.calSettings.gridVoltageMultiplier);
        ESP_LOGI(BLE_TAG, "Read Calibration Param 2: Grid Current Multiplier = %.2f", core0params.calSettings.gridCurrentMultiplier);
        ESP_LOGI(BLE_TAG, "Read Calibration Param 3: PV Voltage Multiplier = %.2f", core0params.calSettings.pvVoltageMultiplier);
        ESP_LOGI(BLE_TAG, "Read Calibration Param 4: PV Voltage Offset = %d", core0params.calSettings.pvVoltageOffset);
        ESP_LOGI(BLE_TAG, "Read Calibration Param 5: PV Current Multiplier = %.2f", core0params.calSettings.pvCurrentMultiplier);
        ESP_LOGI(BLE_TAG, "Read Calibration Param 6: PV Current Offset = %.2f", core0params.calSettings.pvCurrentOffset);
        ESP_LOGI(BLE_TAG, "Read Calibration Param 7: DC Link Voltage Multiplier = %.2f", core0params.calSettings.dcLinkVoltageMultiplier);
        ESP_LOGI(BLE_TAG, "Read Calibration Param 8: DC Link Voltage Offset = %d", core0params.calSettings.dcVoltageOffset);
        ESP_LOGI(BLE_TAG, "Read Calibration Param 9: Positive DC Voltage Multiplier = %.2f", core0params.calSettings.positiveDcLinkVoltageMultiplier);
        ESP_LOGI(BLE_TAG, "Read Calibration Param 10: Positive DC Voltage Offset = %d", core0params.calSettings.positiveDcVoltageOffset);
        ESP_LOGI(BLE_TAG, "Read Calibration Param 11: Negative DC Voltage Multiplier = %.2f", core0params.calSettings.negativeDcLinkVoltageMultiplier);
        ESP_LOGI(BLE_TAG, "Read Calibration Param 12: Negative DC Voltage Offset = %d", core0params.calSettings.negativeDcVoltageOffset);
        ESP_LOGI(BLE_TAG, "Read Calibration Param 13: Residual Current Offset = %.2f", core0params.calSettings.residualCurrentOffset);
        ESP_LOGI(BLE_TAG, "Read Calibration Param 14: ZEC Current Multiplier = %.2f", core0params.calSettings.zecCurrentMultiplier);
        ESP_LOGI(BLE_TAG, "Calibration READ completed.");
        return 0;
    }

    send_status_indication(conn_handle, calibration_val_handle, 0x0a, false);
    return BLE_ATT_ERR_UNLIKELY;
}



//SET INSTALLATION DATE
static int installation_date_access(uint16_t conn_handle, uint16_t attr_handle,
                              struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        ESP_LOGI(BLE_TAG, "Received TLV Write for Installation Date:");
        const uint8_t *data = ctxt->om->om_data; // Incoming BLE packet
        uint16_t data_len = OS_MBUF_PKTLEN(ctxt->om); // Length of message

        // Validate packet
        if (data_len < 1) {
            send_status_indication(conn_handle, Set_inverter_installation_date_val_handle, 0x0D, false);
            ESP_LOGE(BLE_TAG, "data_len < 1");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        if (data[0] != 0x0D) {
            send_status_indication(conn_handle, Set_inverter_installation_date_val_handle, 0x0D, false);
            ESP_LOGE(BLE_TAG, "data[0] != 0x0D");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        // Parse date length
        int offset = 1; // Skip type byte
        if (offset >= data_len) {
            send_status_indication(conn_handle, Set_inverter_installation_date_val_handle, 0x0D, false);
            ESP_LOGE(BLE_TAG, "offset >= data_len for date length");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        uint8_t date_len = data[offset++];
        if (date_len != 4) {
            send_status_indication(conn_handle, Set_inverter_installation_date_val_handle, 0x0D, false);
            ESP_LOGE(BLE_TAG, "Invalid date length: %d (expected 4)", date_len);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }

        // Decode date values (4 bytes)
        if (offset + 4 > data_len) {
            send_status_indication(conn_handle,Set_inverter_installation_date_val_handle, 0x0D, false);
            ESP_LOGE(BLE_TAG, "Insufficient data for date values");
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        uint8_t date_values[4];
        for (int i = 0; i < 4; i++) {
            date_values[i] = data[offset++];
        }

        // Validate date values
        uint8_t dd = date_values[0];
        uint8_t mm = date_values[1];
        uint16_t yy = decode_le_uint16(&date_values[2], 2);
        if (dd < 1 || dd > 31) {
            ESP_LOGE(BLE_TAG, "Invalid day: %d (must be 1-31)", dd);
            send_status_indication(conn_handle,Set_inverter_installation_date_val_handle, 0x0D, false);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        if (mm < 1 || mm > 12) {
            ESP_LOGE(BLE_TAG, "Invalid month: %d (must be 1-12)", mm);
            send_status_indication(conn_handle,Set_inverter_installation_date_val_handle, 0x0D, false);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        if (yy > 9999) {
            ESP_LOGE(BLE_TAG, "Invalid year: %d (must be 0-9999)", yy);
            send_status_indication(conn_handle, Set_inverter_installation_date_val_handle, 0x0D, false);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        // // Commit validated values
        energy.delete_date = energy.install_date;
        energy.delete_month = energy.install_month;
        energy.delete_year = energy.install_year;
        energy.install_date = dd;
        energy.install_month = mm;
        energy.install_year = yy;
        energy.updated_install_date = 1;

        update_installation_date();
            
        ESP_LOGI(BLE_TAG, "Updated Installation Date: %02d/%02d/%04d", dd, mm, yy);
        ESP_LOGI(BLE_TAG, "Updated Installation Date: %02d/%02d/%04d", energy.install_date, energy.install_month, energy.install_year);

        send_status_indication(conn_handle,Set_inverter_installation_date_val_handle, 0x0D, true);
        return 0; // Success
    }

    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        ESP_LOGI(BLE_TAG, "Received TLV Read for Installation Date:");
        struct os_mbuf *om = ctxt->om;

        // Write type byte
        uint8_t type = 0x0D;
        os_mbuf_append(om, &type, 1);

        // Write length byte
        uint8_t len = 4;
        os_mbuf_append(om, &len, 1);

        // Write date values
        uint8_t date_values[4];
        date_values[0] = energy.install_date;
        date_values[1] = energy.install_month;
        encode_le_uint16(energy.install_year, &date_values[2]);
        os_mbuf_append(om, date_values, 4);


        ESP_LOGI(BLE_TAG, "Read Installation Date: %02d/%02d/%04d", energy.install_date, energy.install_month, energy.install_year);
        return 0; // Success
    }

    // Handle unsupported operations
    ESP_LOGE(BLE_TAG, "Unsupported operation: %d", ctxt->op);
    send_status_indication(conn_handle, Set_inverter_installation_date_val_handle, 0x0D, false);
    return BLE_ATT_ERR_UNLIKELY;
}

uint8_t inverter_phase;
//GENERATE SERIAL NUMBER
void generate_serial_number(void) {
    // Split power into integer and decimal parts
    // int power_int = (int)core0params.generalConfig.ratedPower;
    if (phase_info_core0!=NOT_RECEIVED) {
        inverter_phase = (phase_info_core0 == THREE_PHASE) ? 3 : 1;
    } else {
        inverter_phase = 2;
    }

    ESP_LOGI(BLE_TAG, "inverter_phase: %d", inverter_phase);
    int power_scaled = (core0params.generalConfig.ratedPower / 100.0f);
    // int power_dec = (int)((core0params.generalConfig.ratedPower - power_int) * 10.0f + 0.5f);  // round to 1 decimal
    // if(core0params.generalConfig.noOfPhases==THREE_PHASE){
    //     inverter_phase=3;
    // }else{
    //     inverter_phase=1;
    // }

    char month_char='A' + (manufacturing_month-1);
    snprintf(serial_number, sizeof(serial_number),
             "ZTD%04d%03u%01u%02u0%1c%02u%05lu",
             power_scaled,core0params.generalConfig.noOfMPPTTrackers,inverter_phase,core0params.generalConfig.mpptMode,
             month_char,
             manufacturing_year % 100,
             (unsigned long)inverter_number);

    ESP_LOGI(BLE_TAG, "Generated Serial Number: %s", serial_number);
}

//char device_name[32];

 
void update_ble_device_name(void) {
   

    // if (flag.is_serial_number_updated) {
    //     // Use generated serial number
    //     // strncpy(device_name, serial_number, sizeof(device_name) - 1);
    //     snprintf(device_name, sizeof(device_name), "%.3s%.8s", serial_number, serial_number + strlen(serial_number) - 8);
    //     device_name[sizeof(device_name) - 1] = '\0'; // Ensure null-termination
    // } else {
    //     // Fallback name
    //     if (core0params.generalConfig.noOfPhases == THREE_PHASE) {
    //         strncpy(device_name, "ZT-3PhInverter", sizeof(device_name) - 1);
    //     } else {
    //         strncpy(device_name, "ZT-1PhInverter", sizeof(device_name) - 1);
    //     }
    //     device_name[sizeof(device_name) - 1] = '\0'; // Null-terminate
    // }

    // Set BLE device name
    ble_svc_gap_device_name_set(FirstTimeConfig.serial_number);

    ESP_LOGI(BLE_TAG, "BLE Device Name Set To: %s", FirstTimeConfig.serial_number);
}
uint8_t phase_setting;
uint8_t newPhaseValue; 
static int set_serial_number_access(uint16_t conn_handle, uint16_t attr_handle,
struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        ESP_LOGI(BLE_TAG, "Received Serial Number TLV Write:");
        const uint8_t *data = ctxt->om->om_data;
        uint16_t data_len = OS_MBUF_PKTLEN(ctxt->om);

        if (data_len < 1 || data[0] != 0x09) {
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        uint8_t change_count=0;
        int offset = 1;

        // 9.1 Phase Setting (1 byte)
        uint8_t len = data[offset++];
        if (offset + len > data_len) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        phase_setting = data[offset];
        newPhaseValue = (phase_setting == 3) ? THREE_PHASE : SINGLE_PHASE;
        UPDATE_IF_CHANGED(core0params.generalConfig.noOfPhases, newPhaseValue, numOfPhases, "phases");
        core0params.generalConfig.noOfPhases = newPhaseValue;
        offset += len;

        // 9.2 PV String Setting (1 byte)
        len = data[offset++];
        if (offset + len > data_len) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        pv_string_setting = data[offset];
        offset += len;

        // 9.3 MPPT Setting (1 byte)
        len = data[offset++];
        if (offset + len > data_len) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        mppt_setting = data[offset];
        offset += len;

        // 9.4 Power Setting (uint16_t, divide by 10)
        len = data[offset++];
        float power_settings = decode_le_uint16(&data[offset], len) / 10.0f;
        uint32_t power_new=power_settings*1000;
        UPDATE_IF_FLOAT_CHANGED(core0params.generalConfig.ratedPower, power_new,inverterRatedPower,"Rated power");
        offset += len;
    

        // 9.5 Manufacturing Month (1 byte)
        len = data[offset++];
        if (offset + len > data_len) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        manufacturing_month = data[offset];
        offset += len;

        // 9.6 Manufacturing Year (uint16_t)
        len = data[offset++];
        if (offset + len > data_len) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        manufacturing_year = decode_le_uint16(&data[offset], len);
        offset += len;

        // 9.7 Inverter Number (uint32_t)
        len = data[offset++];
        if (offset + len > data_len) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        inverter_number = decode_le_uint32(&data[offset], len);
        offset += len;
         
        
        UPDATE_IF_CHANGED(core0params.generalConfig.mpptMode, mppt_setting, mpptMode, "mpptMode");
        UPDATE_IF_CHANGED(core0params.generalConfig.noOfMPPTTrackers, pv_string_setting,  numMpptTrackers  , "noOfMPPTTrackers");

        handle_ble_change(change_count);
        // ESP_LOGI(BLE_TAG, "Phase Setting: %u", core0params.generalConfig.noOfPhases);
        // ESP_LOGI(BLE_TAG, "PV String Setting: %u", pv_string_setting);
        // ESP_LOGI(BLE_TAG, "MPPT Setting: %u", mppt_setting);
        // // ESP_LOGI(BLE_TAG, "Power Setting: %.1f", core0params.generalConfig.ratedPower);
        // ESP_LOGI(BLE_TAG, "Manufacturing Date: %u/%u", manufacturing_month, manufacturing_year);
        // ESP_LOGI(BLE_TAG, "Inverter Number: %lu", inverter_number);

        generate_serial_number();
         update_serial_number();
        update_ble_device_name();
        send_status_indication(conn_handle, set_serial_number_val_handle, 0x09, true);
        return 0;
    }

    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        ESP_LOGI(BLE_TAG, "Serial Number TLV Read");
        struct os_mbuf *om = ctxt->om;
        generate_serial_number();
        uint8_t tmp[4];
        uint8_t len;

        uint8_t type = 0x09;
        os_mbuf_append(om, &type, 1);

        // 9.1 Phase (FIXED: send 1 for SINGLE_PHASE(0), send 3 for THREE_PHASE(1))
        
        //len = 1;
        // tmp[0] = (core0params.generalConfig.noOfPhases == THREE_PHASE) ? 3 : 1;
        // if(core0params.generalConfig.noOfPhases==THREE_PHASE){
        //     inverter_phase=3;
        // }else{
        //     inverter_phase=1;
        // }

        // os_mbuf_append(om, &len, 1);
        // os_mbuf_append(om, &inverter_phase, len);

        // inverter_phase = 3; // HARD CODED
         if (phase_info_core0 != NOT_RECEIVED) {
            if (phase_info_core0 == THREE_PHASE) {
                inverter_phase = 3;
            } else {
                inverter_phase = 1;
            }
            tmp[0] = inverter_phase;
        } else {
            ESP_LOGI(BLE_TAG, "Phase info not received, using default value 2");
            tmp[0] = 2;  // or another reserved value to indicate "missing"
        }
        len = 1;
        os_mbuf_append(om, &len, 1);
        os_mbuf_append(om, tmp, len);


        // // 9.2 PV Strings
        // tmp[0] = pv_string_setting;
        // len = 1;
        // os_mbuf_append(om, &len, 1);
        // os_mbuf_append(om, tmp, len);

        // // 9.3 MPPT
        // tmp[0] = mppt_setting;
        // len = 1;
        // os_mbuf_append(om, &len, 1);
        // os_mbuf_append(om, tmp, len);
                // Append mpptMode
        append_lv_uint8(om, core0params.generalConfig.mpptMode);

        // Append noOfMPPTTrackers
        append_lv_uint8(om, core0params.generalConfig.noOfMPPTTrackers);

        // 9.4 Power * 10
        uint16_t scaled_power = core0params.generalConfig.ratedPower / 100;
        len = encode_le_uint32(scaled_power, tmp);
        os_mbuf_append(om, &len, 1);
        os_mbuf_append(om, tmp, len);
        // len = encode_le_uint16((uint16_t)(power_setting * 10), tmp);
        // os_mbuf_append(om, &len, 1);
        // os_mbuf_append(om, tmp, len); 


        // 9.5 Manufacturing Month
        tmp[0] = manufacturing_month;
        len = 1;
        os_mbuf_append(om, &len, 1);
        os_mbuf_append(om, tmp, len);

       // 9.6 Manufacturing Year
        len = encode_le_uint16(manufacturing_year, tmp);
        os_mbuf_append(om, &len, 1);
        os_mbuf_append(om, tmp, len);
    
        // 9.7 Inverter Number
        len = encode_le_uint32(inverter_number, tmp);
        os_mbuf_append(om, &len, 1);
        os_mbuf_append(om, tmp, len);


        //9.8 serial number
        len=strlen(serial_number);
        os_mbuf_append(om,&len,1);
        os_mbuf_append(om,serial_number,len);


        // ESP_LOGI(BLE_TAG, "Phase Setting: %u", core0params.generalConfig.noOfPhases);
        // ESP_LOGI(BLE_TAG, "PV String Setting: %u", pv_string_setting);
        // ESP_LOGI(BLE_TAG, "MPPT Setting: %u", mppt_setting);
        // ESP_LOGI(BLE_TAG, "Power Setting: %.1f (Sent as: %d)", power_setting, (int)(core0params.generalConfig.ratedPower * 10));
        // ESP_LOGI(BLE_TAG, "Manufacturing Date: %u/%u", manufacturing_month, manufacturing_year);
        // ESP_LOGI(BLE_TAG, "Inverter Number: %lu", inverter_number);

         
        return 0;
    }


    send_status_indication(conn_handle, set_serial_number_val_handle, 0x09, false);
    return BLE_ATT_ERR_UNLIKELY;
}

//INVERTER READ SERVICE

// Enum for fault status


static uint8_t live_date=18;
static uint8_t live_month=06;
static uint32_t live_year=2025;
static uint8_t yy;
static uint8_t live_hh=15;
static uint8_t live_min=46;
static uint8_t live_sec= 9;

static int view_inverter_status_access(uint16_t conn_handle, uint16_t attr_handle,struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        
        ESP_LOGI(BLE_TAG, "Received TLV Read for Inverter Status:");
        struct os_mbuf *om = ctxt->om;
        uint8_t tmp[4]; // Buffer for 32-bit values
        uint8_t len;

        // Type byte
        uint8_t type = 0x02;
        os_mbuf_append(om, &type, 1);

        // PV Present
        append_lv_uint8(om, pecParams.phaseIndependentData.pvStatus);

        // Grid Present

        append_lv_uint8(om, pecParams.phaseIndependentData.gridStatus);

        // Inverter ON

        append_lv_uint8(om, pecParams.phaseIndependentData.inverterStatus);

        // Solar Power Output (scaled)
        append_lv_uint16(om, (uint16_t)(pecParams.solarPower * 10));

        // Grid Power Output (scaled)
        append_lv_uint16(om, (uint16_t)(pecParams.gridPower * 10));

        // Fault Status
        append_lv_uint8(om, pecParams.phaseIndependentData.inverterFault);

        //Can Communication
        append_lv_uint8(om,pecParams.canComm);

        // //APPEND DATE
        // append_lv_uint8(om,live_date);
        // append_lv_uint8(om,live_month);
        // yy=live_year%100;
        // append_lv_uint8(om,yy);
        // // //APPEND TIME
        // append_lv_uint8(om,live_hh);
        // append_lv_uint8(om,live_min);
        // append_lv_uint8(om,live_sec);
        if (!flag.is_date_time_set && !flag.is_external_date_time_set) {
            ESP_LOGW(BLE_TAG, " Invalid date/time: Not set from SNTP or RTC");
                append_lv_uint8(om, 0);  // Day
                append_lv_uint8(om, 0);  // Month
                append_lv_uint8(om, 0);  // Year
                append_lv_uint8(om, 0);  // Hour
                append_lv_uint8(om, 0);  // Min
                append_lv_uint8(om, 0);  // Sec
        // Or set default/error value
        }else {
            time_t now;
            struct tm timeinfo;
            time(&now);
            localtime_r(&now, &timeinfo);

            append_lv_uint8(om, timeinfo.tm_mday);
            append_lv_uint8(om, timeinfo.tm_mon + 1);
            append_lv_uint8(om, (timeinfo.tm_year + 1900) % 100);
            append_lv_uint8(om, timeinfo.tm_hour);
            append_lv_uint8(om, timeinfo.tm_min);
            append_lv_uint8(om, timeinfo.tm_sec);
        }


        // Append date and time to output buffer
 
        // Logging
              ESP_LOGI(BLE_TAG, "Inverter Status read: PV Present: %d, Grid Present: %d, Inverter ON: %d, "
                      "Solar Power: %.3f kW, Grid Power: %.3f kW, Fault: %u",
                 pecParams.phaseIndependentData.pvStatus,
                 pecParams.phaseIndependentData.gridStatus,
                 pecParams.phaseIndependentData.inverterStatus,
                 pecParams.solarPower,
                 pecParams.gridPower,
                 pecParams.phaseIndependentData.inverterFault);


        return 0; // Success
    }

    // Unsupported op
    ESP_LOGI(BLE_TAG, "Unsupported operation for Inverter Status: %d", ctxt->op);
    return BLE_ATT_ERR_WRITE_NOT_PERMITTED;
}



static int view_live_params_access(uint16_t conn_handle, uint16_t attr_handle,
struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        uint8_t num_phases=inverter_phase;
        ESP_LOGI(BLE_TAG, "Number of phases: %d", num_phases);
        ESP_LOGI(BLE_TAG, "Reading Live Parameters (Phases: %d, PV Inputs: %d, ZEC: %s)",phase_setting, pv_inputs, zeroexport_settings ? "enabled" : "disabled");
      
        struct os_mbuf *om = ctxt->om;
        //type
        uint8_t type = 0x01;
        os_mbuf_append(om, &type, 1);
        ESP_LOGI(BLE_TAG, "Appended type byte: 0x%02X", type);

        // Temperatures
        append_lv_uint16(om, (uint16_t)(pecParams.tempPVInd * 10.0f));
        append_lv_uint16(om, (uint16_t)(pecParams.tempGridInd * 10.0f));
        append_lv_uint16(om, (uint16_t)(pecParams.tempHeatSink * 10.0f));


        // RCMU and Resistance (float * 10)
        append_lv_uint32(om, (uint32_t)(pecParams.residualCurrent * 10.0f));
        append_lv_uint32(om, (uint32_t)(pecParams.Risop * 10.0f));
        append_lv_uint32(om, (uint32_t)(pecParams.Rison * 10.0f));

        // Grid V, I, F
        for (int i = 0; i < num_phases; i++) {
            append_lv_uint16(om, (uint16_t)(pecParams.gridVoltages[i] * 10.0f));
            append_lv_uint16(om, (uint16_t)(pecParams.gridCurrents[i] * 10.0f));
            append_lv_uint16(om, (uint16_t)(pecParams.gridFrequencies[i] * 10.0f));
        }

        // DC Link Positive
        if(num_phases==1){
        append_lv_uint16(om, (uint16_t)(pecParams.dcLinkVoltage * 10.0f));
        }
        // DC Link Negative (only if 3-phase)
        if (num_phases == 3) {
            append_lv_uint16(om, (uint16_t)(pecParams.vdcp * 10.0f));
            append_lv_uint16(om, (uint16_t)(pecParams.vdcn * 10.0f));
        }
        
        // Load Currents (if ZEC enabled)
        if (core0params.generalConfig.zecControl) {
            for (int i = 0; i < num_phases; i++) {
                append_lv_uint32(om, (uint32_t)(pecParams.iLoad[i] * 10.0f));  // Assuming same iLoad for all phases; adjust if per-phase
            }
        }

        // PV Voltages and Currents
        for (int i = 0; i < core0params.generalConfig.noOfMPPTTrackers; i++) {
            append_lv_uint32(om, (uint32_t)(pecParams.vpv[i] * 10.0f));
            append_lv_uint16(om, (uint16_t)(pecParams.ipv[i] * 10.0f));
        }

        ESP_LOGI(BLE_TAG, "Live Parameters read successfully");
        return 0;
    }

    ESP_LOGI(BLE_TAG, "Unsupported operation for Live Parameters: %d", ctxt->op);
    return BLE_ATT_ERR_WRITE_NOT_PERMITTED;
}

// typedef enum {
//     NO_FAULT = 0,
//     GRID_OVER_CURRENT = 1,
//     GRID_UNDER_CURRENT = 2,
//     PV_OVER_CURRENT = 3,
//     PV_OVER_VOLTAGE = 4,
//     GRID_UNDER_VOLTAGE = 5,
//     GRID_OVER_VOLTAGE = 6,
//     GRID_UNDER_FREQUENCY = 7,
//     GRID_OVER_FREQUENCY = 8,
//     RES_CURR_FAULT = 9,
//     DC_LINK_OVERVOLTAGE = 10,
//     DC_LINK_UNDERVOLTAGE = 11,
//     SOFTCHARGE_FAILED = 12,
//     GRID_IND_OT1 = 13,
//     GRID_IND_OT2 = 14,
//     PV_IND_OT = 15,
//     HS_OT = 16,
//     PV_LOWER_POWER_TRIP = 17,
//     INV_OFF_SET_BY_SERVER = 18,
//     PV_CURRENT_SENSOR_FAILURE = 19,
//     GridOvercurrentHardware=20,
//     GridUnderCurrentHardware=21,
//     PVOverCurrentHardware=22
// } FaultStatus;

// typedef struct{
//     FaultStatus code;
//     char occurred_at[20];
//     char cleared_at[20];
// }Faultentry;


// #define Max_faults_stored 50
// // Faultentry fault_history[Max_faults_stored]; 
// Faultentry fault_history[]={
//     {
//        .code = 8,
//         .occurred_at = "01-07-2025 16:49:00",
//         .cleared_at = "01-07-2025 16:52:00"
//     },
//     {
//         .code = 8,
//         .occurred_at = "02-07-2025 10:15:00",
//         .cleared_at = "02-07-2025 10:17:00"
//     },
//     {
//         .code = 9,
//         .occurred_at = "03-07-2025 08:30:00",
//         .cleared_at = "03-07-2025 08:33:00"
//     },
//     {
//         .code = 10,
//         .occurred_at = "03-07-2025 08:30:00",
//         .cleared_at = "03-07-2025 08:33:00"
//     },
//     {
//         .code = 10,
//         .occurred_at = "04-07-2025 09:36:00",
//         .cleared_at = "04-07-2025 08:33:00"
//     },
//     {
//         .code = 20,
//         .occurred_at = "05-07-2025 09:36:00",
//         .cleared_at = "05-07-2025 08:33:00"
//     }
// }; 

// // static uint8_t total_faults=3;
// static uint8_t total_faults = sizeof(fault_history) / sizeof(fault_history[0]);
// static int fault_history_access(uint16_t conn_handle, uint16_t attr_handle,struct ble_gatt_access_ctxt *ctxt, void *arg) {
//     if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
//      struct os_mbuf *om=ctxt->om;
//      uint8_t type=0x01;
//      static uint8_t offset=0;
//      static uint8_t max_faults_per_read=4;
//      uint8_t remaining=(total_faults>offset)?(total_faults-offset):0;
//      uint8_t num_to_send=(remaining>=max_faults_per_read)?max_faults_per_read:remaining;
//      os_mbuf_append(om, &type, 1);
//      os_mbuf_append(om,&total_faults,1);
//     //  for(int i=0;i<num_to_send;i++){
//     //         append_lv_uint8(om, (uint8_t)fault_history[i].code);
            
//     //         uint8_t len_1 = strlen(fault_history[i].occurred_at);
//     //         os_mbuf_append(om,&len_1,1);
//     //         os_mbuf_append(om,fault_history[i].occurred_at,len_1);

//     //         uint8_t len=strlen(fault_history[i].cleared_at);
//     //         os_mbuf_append(om,&len,1);
//     //         os_mbuf_append(om,fault_history[i].cleared_at,len);
//     //         ESP_LOGI(BLE_TAG,"TOTAL FAULTS ARE %d",total_faults);
//     //         ESP_LOGI(BLE_TAG,"Fault history is %d, %s, %s",fault_history[i].code,fault_history[i].occurred_at,fault_history[i].cleared_at);    
//     //     }

//     ESP_LOGI(BLE_TAG,"TOTAL FAULTS ARE %d",total_faults);
//     for (uint8_t i = 0; i < num_to_send; i++) {
//         uint8_t index = offset + i;
//         Faultentry *entry = &fault_history[index];

//         // Code
//         // uint8_t code = (uint8_t)entry->code;
//         // os_mbuf_append(om, &code, 1);
//         append_lv_uint8(om, (uint8_t)entry->code);

//         // Occurred at
//         uint8_t len1 = strlen(entry->occurred_at);
//         os_mbuf_append(om, &len1, 1);
//         os_mbuf_append(om, entry->occurred_at, len1);

//         // Cleared at
//         uint8_t len2 = strlen(entry->cleared_at);
//         os_mbuf_append(om, &len2, 1);
//         os_mbuf_append(om, entry->cleared_at, len2);

//         ESP_LOGI(BLE_TAG, "Sent Fault %d: Code=%d, Occurred=%s, Cleared=%s",
//                  index, entry->code, entry->occurred_at, entry->cleared_at);
//     }

//     offset+=num_to_send;//offset=4
//     if(offset>=total_faults){
//         offset=0;
//         ESP_LOGI(BLE_TAG,"Resetting dault history");
//     }
//      return 0;
//     }
//     return BLE_ATT_ERR_WRITE_NOT_PERMITTED;
// }



// Updated BLE callback function with direct file access
static int fault_history_access(uint16_t conn_handle, uint16_t attr_handle,struct ble_gatt_access_ctxt *ctxt, void *arg) {
     if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        struct os_mbuf *om = ctxt->om;
        uint8_t type = 0x01;
        static uint8_t offset = 0;
        static uint8_t max_faults_per_read = 4;
        
        // Load fault data directly from file
        int count;
        inverterFaultStruct *fault_history = read_all_faults_from_file(&count);
        
        if (!fault_history || count == 0) {
            // Send empty response if no faults
            uint8_t total_faults = 0;
            os_mbuf_append(om, &type, 1);
            os_mbuf_append(om, &total_faults, 1);
            ESP_LOGI(BLE_TAG, "No faults found in file");
            return 0;
        }
        
        uint8_t total_faults = (uint8_t)count;
        
        // Calculate remaining faults and number to send
        uint8_t remaining = (total_faults > offset) ? (total_faults - offset) : 0;
        uint8_t num_to_send = (remaining >= max_faults_per_read) ? max_faults_per_read : remaining;
        
        // Append header information
        os_mbuf_append(om, &type, 1);
        os_mbuf_append(om, &total_faults, 1);
        
        ESP_LOGI(BLE_TAG, "TOTAL FAULTS ARE %d", total_faults);
        ESP_LOGI(BLE_TAG, "Sending %d faults starting from offset %d", num_to_send, offset);
        
        // Send fault data
        for (uint8_t i = 0; i < num_to_send; i++) {
            uint8_t index = offset + i;
            
            // Make sure we don't go out of bounds
            if (index >= total_faults) {
                ESP_LOGW(BLE_TAG, "Index %d exceeds total faults %d", index, total_faults);
                break;
            }
            
            inverterFaultStruct *entry = &fault_history[index];
            
            // Send fault code using the mapped variable
            append_lv_uint8(om, entry->faultCode);
            
            // Send occurred at timestamp using the mapped variable
            uint8_t len1 = strlen(entry->occurredAt);
            os_mbuf_append(om, &len1, 1);
            os_mbuf_append(om, entry->occurredAt, len1);
            
            // Send cleared at timestamp using the mapped variable
            uint8_t len2 = strlen(entry->clearedAt);
            os_mbuf_append(om, &len2, 1);
            os_mbuf_append(om, entry->clearedAt, len2);
            
            ESP_LOGI(BLE_TAG, "Sent Fault %d: Code=%d, Occurred=%s, Cleared=%s",
                     index, entry->faultCode, entry->occurredAt, entry->clearedAt);
        }
        
        // Update offset for next read
        offset += num_to_send;
        
        // Reset offset if we've sent all faults
        if (offset >= total_faults) {
            offset = 0;
            ESP_LOGI(BLE_TAG, "Resetting fault history offset");
        }
        
        // Clean up allocated memory
        free(fault_history);
        
        return 0;
     }
    
     return BLE_ATT_ERR_WRITE_NOT_PERMITTED;
}








//--------Energy Data Service----------------------------------------//


//hardcoded values
// Hardcoded energy data for demonstration (in kWh * 10)
static float energy_by_date = 260.2f; // Example: 15.05 kWh for a specific date
static float energy_by_month[31] = {
    145.0f, 152.3f, 148.7f, 160.2f, 155.5f, 149.8f, 153.4f, 147.9f, 150.1f, 146.6f,
    151.2f, 154.8f, 149.3f, 152.7f, 148.9f, 150.4f, 147.1f, 153.6f, 149.0f, 146.5f,
    152.0f, 148.3f, 151.7f, 149.5f, 147.8f, 150.9f, 146.2f, 153.1f, 148.4f, 150.0f, 149.2f
}; // Daily energies for a month (31 days max)
static float energy_by_year[12] = {
    4500.5f, 4600.2f, 4700.8f, 4550.3f, 4650.7f, 4600.4f, // Jan-Jun 2025
    0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f // Jul-Dec (future, not valid)
}; // Monthly energies for a year
static float energy_by_range[5] = {
    54000.0f, 55000.5f, 56000.2f, 55500.8f, 54500.3f // Yearly energies for 2021-2025
};

static uint8_t install_day;
static uint8_t install_month;
static uint16_t install_year;

// Current date for validation (hardcoded as June 26, 2025)
#define CURRENT_DAY 26
#define CURRENT_MONTH 6
#define CURRENT_YEAR 2026
#define VALID_DAY_LIMIT 30 // Data valid up to June 10, 2025 for current month/year

static uint8_t dateofenergy;
static uint8_t monthofenergy;
static uint16_t yearofenergy;


// static int energy_data_access(uint16_t conn_handle, uint16_t attr_handle,
//                               struct ble_gatt_access_ctxt *ctxt, void *arg) {
 
//     ESP_LOGI(BLE_TAG, "Received TLV Write for Energy Data:");
//     const uint8_t *data = ctxt->om->om_data;
//     uint16_t data_len = OS_MBUF_PKTLEN(ctxt->om);
//     ESP_LOG_BUFFER_HEX(BLE_TAG, data, ctxt->om->om_len);
//     uint8_t type = data[0];
//     uint8_t indicate_data[17]; // Max size: 1 (type) + 1 (num pairs) + 3 * (1 + 4) for type 0x02
//     uint8_t index = 0;

//     switch (type) {
//         case 0x01: { // Energy by Date

//             int offset = 1;
//             uint8_t date_len = data[offset++];
//             dateofenergy = data[offset++]; // Date value
//             uint8_t month_len = data[offset++];
//             monthofenergy = data[offset++]; // Month value
//             uint8_t year_len = data[offset++];
//             yearofenergy = decode_le_uint16(&data[offset], year_len);
//             // Hardcoded energy value
//             // float energy_kwh = get_energy_from_date(energy.date, energy.month, energy.year);
//             float energy_kwh=92.2;
//             uint32_t energy_x10 = (uint32_t)(energy_kwh * 10.0f ); // 9222
//             ESP_LOGI(BLE_TAG, "Type 0x01: energy_kwh=%.1f, energy_x10=%lu, date=%d", energy_kwh, energy_x10, energy.date);
//             // Prepare indication: [0x01][Length: 0x01 to 0x04][Energy Value]
//             indicate_data[index++] = 0x01; // Type
//             uint8_t length_index = index++; // Length placeholder, index=2
//             uint8_t bytes_written = encode_le_uint32(energy_x10, &indicate_data[index]);
//             indicate_data[length_index] = bytes_written;//index 1 = length
//             index += bytes_written;
//             break;
//         }

//         case 0x02: { // Energy by Month
//             // Input: [0x02][Month Len: 0x01][Month][Year Len: 0x02][Year (2 bytes)]
//             int offset = 1;
//             uint8_t month_len = data[offset++];
//             monthofenergy = data[offset++]; // Month value (1–12)
//             uint8_t year_len = data[offset++];
//             yearofenergy = decode_le_uint16(&data[offset], year_len);
//             // Hardcoded monthly energy values (example for January, February, March)
//             float monthly_energy_kwh[] = {150.5f, 200.3f, 300.5f,400.7f,800.1f,500.5f,400.7f,300.1f,200.6f,300.5f,400.7f,800.1f,500.5f,400.7f,300.1f,200.6f,300.5f,400.7f,800.1f,500.5f,400.7f,300.1f,200.6f,300.5f,400.7f,800.1f,500.5f,400.7f,300.1f,200.6f}; // kWh
            
        
//             // if (!monthly_energy_kwh) {
//             //     ESP_LOGE(BLE_TAG, "Failed to fetch monthly energy data");
//             //     return BLE_ATT_ERR_UNLIKELY;
//             // }
//              uint8_t num_pairs = 28; // Hardcoded number of LV pairs

//             indicate_data[index++] = 0x02; // Type
//             indicate_data[index++] = num_pairs; // Number of LV pair

//             for (uint8_t i = 0; i < num_pairs; i++) {
//                 uint32_t energy_x10 = (uint32_t)(monthly_energy_kwh[i] * 10.0f );
//                 ESP_LOGI(BLE_TAG, "Type 0x02: month=%d, energy_kwh=%.1f, energy_x10=%lu", i + 1, monthly_energy_kwh[i], energy_x10);

//                 uint8_t length_index = index++; // Length placeholder
//                 uint8_t bytes_written = encode_le_uint32(energy_x10, &indicate_data[index]);
//                 indicate_data[length_index] = bytes_written;
//                 index += bytes_written;
//             }
//          // free(monthly_energy_kwh);
//             break;
//         }

//         case 0x03: { // Energy by Year
//             // Input: [0x03][Year Len: 0x02][Year (2 bytes)]
//             int offset = 1;
//             uint8_t year_len = data[offset++];
//             energy.year = decode_le_uint16(&data[offset], year_len);
//             // Hardcoded yearly energy values
//              float yearly_energy_kwh[] = {500.0f, 600.5f, 700.8f,100.1f,100.6f,300.5f,400.7f,800.1f,500.5f,400.7f,300.1f,200.6f}; // kWh for 2023, 2022, 2021
//              uint8_t num_pairs = 10; // Hardcoded number of LV pairs

//             // int count = 0;
//             // float *yearly_energy_kwh = get_energy_values_from_year(energy.year, &count);
//             // if (!yearly_energy_kwh) {
//             //     ESP_LOGE(BLE_TAG, "Failed to fetch yearly energy data");
//             //     return BLE_ATT_ERR_UNLIKELY;
//             // }
//             // uint8_t num_pairs = 9;
//             // Prepare indication: [0x03][Num Pairs][L1][V1]...[Ln][Vn]
//             indicate_data[index++] = 0x03; // Type
//             indicate_data[index++] = num_pairs; // Number of LV pairs

//             for (uint8_t i = 0; i < num_pairs; i++) {
//                 uint32_t energy_x10 = (uint32_t)(yearly_energy_kwh[i] * 10.0f );
//                 ESP_LOGI(BLE_TAG, "Type 0x03: year=%d, energy_kwh=%.1f, energy_x10=%lu", energy.year - i, yearly_energy_kwh[i], energy_x10);

//                 uint8_t length_index = index++; // Length placeholder
//                 uint8_t bytes_written = encode_le_uint32(energy_x10, &indicate_data[index]);
//                 indicate_data[length_index] = bytes_written;
//                 index += bytes_written;
//             }
//             //free(yearly_energy_kwh);
//             break;
//         }

//         case 0x04: { // Energy by Year Range
//             // Input: [0x04][Start Year Len: 0x02][Start Year (2 bytes)][End Year Len: 0x02][End Year (2 bytes)]
//             uint8_t end_year;
//             int offset = 1;
//             uint8_t start_year_len = data[offset++];
//             yearofenergy = decode_le_uint16(&data[offset], start_year_len);
//             offset += start_year_len;
//             uint8_t end_year_len = data[offset++];
//             end_year = decode_le_uint16(&data[offset], end_year_len);
//             // Hardcoded yearly energy values (2020–2023)
//             float yearly_energy_kwh[] = {400.0f, 500.0f, 600.5f, 700.8f, 800.6f}; // kWh for 2020, 2021, 2022, 2023
//             int count = 0;
//             // float *yearly_energy_kwh = get_energy_values_from_year_range(energy.year, energy.end_year, &count);
//             // if (!yearly_energy_kwh) {
//             //     ESP_LOGE(BLE_TAG, "Failed to get energy values for year range %d - %d", energy.year, energy.end_year);
//             //     return BLE_ATT_ERR_UNLIKELY;
//             // }
//             uint8_t num_pairs = 4;

//             // Prepare indication: [0x04][Num Pairs][L1][V1]...[Ln][Vn]
//             indicate_data[index++] = 0x04; // Type
//             indicate_data[index++] = num_pairs; // Number of LV pairs

//             for (uint8_t i = 0; i < num_pairs; i++) {
//                 uint32_t energy_x10 = (uint32_t)(yearly_energy_kwh[i] * 10.0f);
//                 ESP_LOGI(BLE_TAG, "Type 0x04:  energy_kwh=%.1f, energy_x10=%lu", yearly_energy_kwh[i], energy_x10);

//                 uint8_t length_index = index++; // Length placeholder
//                 uint8_t bytes_written = encode_le_uint32(energy_x10, &indicate_data[index]);
//                 indicate_data[length_index] = bytes_written;
//                 index += bytes_written;
//             }
//             //free(yearly_energy_kwh);
//             break;
//         }



//         default:
//             ESP_LOGE(BLE_TAG, "Unsupported type: 0x%02X", type);
//             send_status_indication(conn_handle, energy_data_val_handle, type, false);
//             return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
//     }
       

//     // Log the indicate_data array
//     ESP_LOG_BUFFER_HEX(BLE_TAG, indicate_data, index);

//     // Allocate buffer for indication
//     struct os_mbuf *om = ble_hs_mbuf_from_flat(indicate_data, index);
//     if (om == NULL) {
//         ESP_LOGE(BLE_TAG, "Failed to allocate buffer for Energy indication");
//         send_status_indication(conn_handle, energy_data_val_handle, type, false);
//         return BLE_ATT_ERR_INSUFFICIENT_RES;
//     }

//     // Send indication
//     int rc = ble_gattc_indicate_custom(conn_handle, energy_data_val_handle, om);
//     if (rc != 0) {
//         ESP_LOGE(BLE_TAG, "Energy Indication send failed, error=%d", rc);
//         send_status_indication(conn_handle, energy_data_val_handle, type, false);
//         return BLE_ATT_ERR_UNLIKELY;
//     }

//     ESP_LOGI(BLE_TAG, "Energy Indication sent for type 0x%02X", type);
//     return 0;
// }



static int energy_data_access(uint16_t conn_handle, uint16_t attr_handle,
struct ble_gatt_access_ctxt *ctxt, void *arg) {
    time_t now=time(NULL);
    struct tm timeinfo;
    localtime_r(&now, &timeinfo);
    uint8_t current_date_ofenergy=timeinfo.tm_mday;
    uint8_t current_month_ofenergy=timeinfo.tm_mon+1;
    uint16_t current_year_ofenergy=timeinfo.tm_year+1900;

    
    ESP_LOGI(BLE_TAG, "Received TLV Write for Energy Data:");
    const uint8_t *data = ctxt->om->om_data;
    uint16_t data_len = OS_MBUF_PKTLEN(ctxt->om);
    ESP_LOG_BUFFER_HEX(BLE_TAG, data, ctxt->om->om_len);

    uint8_t type = data[0];
    uint8_t indicate_data[128]; // Max size: 1 (type) + 1 (num pairs) + 3 * (1 + 4) for type 0x02
    uint8_t index = 0;


    switch (type) {
        case 0x01: { // Energy by Date
            int offset = 1;
            uint8_t date_len = data[offset++];
            dateofenergy = data[offset++]; // Date value
            uint8_t month_len = data[offset++];
            monthofenergy = data[offset++]; // Month value
            uint8_t year_len = data[offset++];
            yearofenergy = decode_le_uint16(&data[offset], year_len);
            // offset += year_len;
            ESP_LOGI(BLE_TAG, "Energy by Date: %d-%d-%d", dateofenergy, monthofenergy, yearofenergy);
            ESP_LOGI(BLE_TAG, "CURRENT Energy by Date: %d-%d-%d", current_date_ofenergy,current_month_ofenergy,current_year_ofenergy);
            // Hardcoded energy value
            float energy_kwh;
            if((dateofenergy==current_date_ofenergy) && (monthofenergy==current_month_ofenergy) && (yearofenergy==current_year_ofenergy)){
                energy_kwh=energy.daily;
                ESP_LOGI(BLE_TAG,"Matched current date %.1f",energy_kwh);
            }else{
                energy_kwh = get_energy_from_date(dateofenergy, monthofenergy, yearofenergy);
                ESP_LOGI(BLE_TAG,"Not matched current date %.1f",energy_kwh);
                //    if (!energy_kwh) {
                // ESP_LOGE(BLE_TAG, "Failed to fetch daily energy data");
                // return BLE_ATT_ERR_UNLIKELY;
                // }
            }
         
            uint32_t energy_x10 = (uint32_t)((energy_kwh * 10.0f )*0.001f); // 9222
            ESP_LOGI(BLE_TAG, "Type 0x01: energy_kwh=%.1f, energy_x10=%lu, date=%d", energy_kwh, energy_x10, dateofenergy);
            // Prepare indication: [0x01][Length: 0x01 to 0x04][Energy Value]
            indicate_data[index++] = 0x01; // Type
            uint8_t length_index = index++; // Length placeholder, index=2
            uint8_t bytes_written = encode_le_uint32(energy_x10, &indicate_data[index]);
            indicate_data[length_index] = bytes_written;//index 1 = length
            index += bytes_written;
            break;
        }

        case 0x02: { // Energy by Month
            // Input: [0x02][Month Len: 0x01][Month][Year Len: 0x02][Year (2 bytes)]
            int offset = 1;
            uint8_t month_len = data[offset++];
            monthofenergy = data[offset++]; // Month value (1–12)
            uint8_t year_len = data[offset++];
            yearofenergy = decode_le_uint16(&data[offset], year_len);
            offset += year_len; 
            // Hardcoded monthly energy values (example for January, February, March)
            // float monthly_energy_kwh[] = {150.5f, 200.3f, 300.5f,400.7f,800.1f,500.5f,400.7f,300.1f,200.6f,300.5f,400.7f,800.1f,500.5f,400.7f,300.1f,200.6f,300.5f,400.7f,800.1f,500.5f,400.7f,300.1f,200.6f,300.5f,400.7f,800.1f,500.5f,400.7f,300.1f,200.6f}; // kWh
            int count=0;
                float *monthly_energy_kwh = get_energy_values_from_month_and_year(monthofenergy,yearofenergy, &count);
                ESP_LOGI(BLE_TAG, "Fetched %d monthly energy values for month %d, year %d", count, monthofenergy, yearofenergy);
                if (!monthly_energy_kwh) {
                ESP_LOGE(BLE_TAG, "Failed to fetch monthly energy data");
                return BLE_ATT_ERR_UNLIKELY;
                }
                // uint8_t num_pairs = 30; // Hardcoded number of LV pairs

                indicate_data[index++] = 0x02; // Type
                indicate_data[index++] = (uint8_t)count; // Number of LV pair

                for (uint8_t i = 0; i < count; i++) {
                    uint32_t energy_x10;
                    if(monthofenergy==current_month_ofenergy && yearofenergy==current_year_ofenergy && i==current_date_ofenergy-1){
                        energy_x10 = (uint32_t)((energy.daily * 10.0f )*0.001f);
                        // ESP_LOGI(BLE_TAG,"Matched current date %.1f",monthly_energy_kwh[i]);
                    }
                    else{
                        energy_x10 = (uint32_t)((monthly_energy_kwh[i] * 10.0f)*0.001f);
                    }
                   
                    ESP_LOGI(BLE_TAG, "Type 0x02: month=%d, energy_kwh=%.1f, energy_x10=%lu", i + 1, monthly_energy_kwh[i], energy_x10);

                    uint8_t length_index = index++; // Length placeholder
                    uint8_t bytes_written = encode_le_uint32(energy_x10, &indicate_data[index]);
                    indicate_data[length_index] = bytes_written;
                    index += bytes_written;
                }
                free(monthly_energy_kwh);

            break;
        }

        case 0x03: { // Energy by Year
            // Input: [0x03][Year Len: 0x02][Year (2 bytes)]
            int offset = 1;
            uint8_t year_len = data[offset++];
            // uint8_t end_year;
            // offset += year_len;
            yearofenergy = decode_le_uint16(&data[offset], year_len);
            ESP_LOGI(BLE_TAG, "Year of energy: %d", yearofenergy);
            // Hardcoded yearly energy values
            // float yearly_energy_kwh[] = {500.0f, 600.5f, 700.8f,100.1f,100.6f,300.5f,400.7f,800.1f,500.5f,400.7f,300.1f,200.6f}; // kWh for 2023, 2022, 2021
            // uint8_t num_pairs = 12; // Hardcoded number of LV pairs

            int count = 0;
            float *yearly_energy_kwh = get_energy_values_from_year(yearofenergy, &count);
            if (!yearly_energy_kwh) {
                ESP_LOGE(BLE_TAG, "Failed to fetch yearly energy data");
                return BLE_ATT_ERR_UNLIKELY;
            }
            uint8_t num_pairs = (uint8_t)count;
            // Prepare indication: [0x03][Num Pairs][L1][V1]...[Ln][Vn]
            indicate_data[index++] = 0x03; // Type
            indicate_data[index++] = num_pairs; // Number of LV pairs

            for (uint8_t i = 0; i < num_pairs; i++) {
                uint32_t energy_x10;
                if(yearofenergy==current_year_ofenergy && i==current_month_ofenergy-1){
                    energy_x10 = (uint32_t)((energy.monthly * 10.0f )*0.001f);
                }
                else{
                    energy_x10 = (uint32_t)((yearly_energy_kwh[i] * 10.0f )*0.001f);
                }
                ESP_LOGI(BLE_TAG, "Type 0x03: , energy_kwh=%.1f, energy_x10=%lu", yearly_energy_kwh[i], energy_x10);

                uint8_t length_index = index++; // Length placeholder
                uint8_t bytes_written = encode_le_uint32(energy_x10, &indicate_data[index]);
                indicate_data[length_index] = bytes_written;
                index += bytes_written;
            }
            free(yearly_energy_kwh);
            break;
        }

        case 0x04: { // Energy by Year Range
            // Input: [0x04][Start Year Len: 0x02][Start Year (2 bytes)][End Year Len: 0x02][End Year (2 bytes)]
            int offset = 1;
            uint8_t start_year_len = data[offset++];
            yearofenergy = decode_le_uint16(&data[offset], start_year_len);
            offset += start_year_len;
            uint8_t end_year_len = data[offset++];
            uint16_t end_year = decode_le_uint16(&data[offset], end_year_len);
            // Hardcoded yearly energy values (2020–2023)
            // float yearly_energy_kwh[] = {400.0f, 500.0f, 600.5f, 700.8f, 800.6f}; // kWh for 2020, 2021, 2022, 2023
            int count = 0;
            float *yearly_energy_kwh = get_energy_values_from_year_range(yearofenergy, end_year, &count);
            if (!yearly_energy_kwh) {
                ESP_LOGE(BLE_TAG, "Failed to get energy values for year range %d - %d", yearofenergy, end_year);
                return BLE_ATT_ERR_UNLIKELY;
            }
            uint8_t num_pairs = (uint8_t)count;

            // Prepare indication: [0x04][Num Pairs][L1][V1]...[Ln][Vn]
            indicate_data[index++] = 0x04; // Type
            indicate_data[index++] = num_pairs; // Number of LV pairs

            for (uint8_t i = 0; i < num_pairs; i++) {
                uint32_t energy_x10;
                if(i+yearofenergy==current_year_ofenergy){
                    energy_x10 = (uint32_t)((energy.yearly * 10.0f)*0.001f);
                }
                else{
                    energy_x10 = (uint32_t)((yearly_energy_kwh[i] * 10.0f)*0.001f);
                }
                ESP_LOGI(BLE_TAG, "Type 0x04:  energy_kwh=%.1f, energy_x10=%lu", yearly_energy_kwh[i], energy_x10);

                uint8_t length_index = index++; // Length placeholder
                uint8_t bytes_written = encode_le_uint32(energy_x10, &indicate_data[index]);
                indicate_data[length_index] = bytes_written;
                index += bytes_written;
            }
            free(yearly_energy_kwh);
            break;
        }

        default:
            ESP_LOGE(BLE_TAG, "Unsupported type: 0x%02X", type);
            send_status_indication(conn_handle, energy_data_val_handle, type, false);
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    }
       

    // Log the indicate_data array
    ESP_LOG_BUFFER_HEX(BLE_TAG, indicate_data, index);

    // Allocate buffer for indication
    struct os_mbuf *om = ble_hs_mbuf_from_flat(indicate_data, index);
    if (om == NULL) {
        ESP_LOGE(BLE_TAG, "Failed to allocate buffer for Energy indication");
        send_status_indication(conn_handle, energy_data_val_handle, type, false);
        return BLE_ATT_ERR_INSUFFICIENT_RES;
    }

    // Send indication
    int rc = ble_gattc_indicate_custom(conn_handle, energy_data_val_handle, om);
    if (rc != 0) {
        ESP_LOGE(BLE_TAG, "Energy Indication send failed, error=%d", rc);
        send_status_indication(conn_handle, energy_data_val_handle, type, false);
        return BLE_ATT_ERR_UNLIKELY;
    }

    ESP_LOGI(BLE_TAG, "Energy Indication sent for type 0x%02X", type);
    return 0;
}




// static float power_data[288];

// Flag to track array initialization
static bool array_initialized = false;

// Initialize the array
// void init_power_data_array(void) {
//     for (int i = 0; i < 288; i++) {
//         power_data[i] = 100.0f + (i * 0.5f);
//     }
//     array_initialized = true;
//     ESP_LOGI(BLE_TAG, "Power Data array initialized with 288 values (100.0 to 243.5 kWh)");
// }



float power_data[288] = {
    // 1-Byte Values (0.1 to 25.5)
    0.1, 1.2, 2.3, 3.4, 4.5, 5.6, 6.7, 7.8, 8.9, 9.1,
    10.2, 11.3, 12.4, 13.5, 14.6, 15.7, 16.8, 17.9, 18.1, 19.2,
    20.3, 21.4, 22.5, 23.6, 24.7, 25.5, // Total: 26

    // 2-Byte Values (26.5 to 255.9)
    26.5, 27.6, 50.7, 75.8, 100.1, 125.2, 150.3, 175.4, 200.5, 225.6, 255.9, // Total: 11

    // 3-Byte Values (256.1 to 655.9)
    256.1, 300.2, 350.3, 400.4, 450.5, 500.6, 550.7, 600.8, 655.9, // Total: 9

    // 4-Byte Values (1000.0 to 5000.0)
    1000.0, 1500.5, 2000.0, 2500.1, 3000.2, 3500.3, 4000.4, 4500.5, 5000.0, // Total: 9

    // Repeating patterns to fill the remaining 233 values
    1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, // 10
    25.5, 50.5, 75.5, 100.5, 125.5, 150.5, 175.5, 200.5, 225.5, 255.5, // 20
    256.0, 300.0, 350.0, 400.0, 450.0, 500.0, 550.0, 600.0, 655.0, 700.0, // 30
    800.0, 900.0, 1000.0, 1500.0, 2000.0, 2500.0, 3000.0, 3500.0, 4000.0, // 40
    4500.0, 5000.0, 5500.0, 6000.0, 6500.0, 7000.0, 7500.0, 8000.0, // 48
    8100.1, 8200.2, 8300.3, 8400.4, 8500.5, 8600.6, 8700.7, 8800.8, 8900.9, 9000.0, // 58
    9100.1, 9200.2, 9300.3, 9400.4, 9500.5, 9600.6, 9700.7, 9800.8, 9900.9, 10000.0, // 68
    10500.0, 11000.0, 11500.0, 12000.0, 12500.0, 13000.0, 13500.0, 14000.0, // 76
    14500.0, 15000.0, 15500.0, 16000.0, 16500.0, 17000.0, 17500.0, 18000.0, // 84
    18500.0, 19000.0, 19500.0, 20000.0, 20500.0, 21000.0, 21500.0, 22000.0, // 92
    22500.0, 23000.0, 23500.0, 24000.0, 24500.0, 25000.0, 25500.0, 26000.0, // 100
    26500.0, 27000.0, 27500.0, 28000.0, 28500.0, 29000.0, 29500.0, 30000.0, // 108

    // Adding random 4-byte values to reach 288
    31000.0, 32000.0, 33000.0, 34000.0, 35000.0, 36000.0, 37000.0, 38000.0, 39000.0, 40000.0, // 118
    41000.0, 42000.0, 43000.0, 44000.0, 45000.0, 46000.0, 47000.0, 48000.0, 49000.0, 50000.0, 1.1, 2.2, 3.3, 4.4, 5.5, 6.6, 7.7, 8.8, 9.9, 10.1, // 138
    20.2, 30.3, 40.4, 50.5, 60.6, 70.7, 80.8, 90.9, 100.1, 200.2, // 148
    300.3, 400.4, 500.5, 600.6, 700.7, 800.8, 900.9, 1000.0, 2000.0, 3000.0, // 158
    4000.0, 5000.0, 6000.0, 7000.0, 8000.0, 9000.0, 10000.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, // 10
    25.5, 50.5, 75.5, 100.5, 125.5, 150.5, 175.5, 200.5, 225.5, 255.5, // 20
    256.0, 300.0, 350.0, 400.0, 450.0, 500.0, 550.0, 600.0, 655.0, 700.0, // 30
    800.0, 900.0, 1000.0, 1500.0, 2000.0, 2500.0, 3000.0, 3500.0, 4000.0, // 40
    4500.0, 5000.0, 5500.0, 6000.0, 6500.0, 7000.0, 7500.0, 8000.0 // Continue similarly...
};

static int power_data_read(uint16_t conn_handle, uint16_t attr_handle,struct ble_gatt_access_ctxt *ctxt, void *arg) {
     if (ctxt->op != BLE_GATT_ACCESS_OP_READ_CHR) {
        ESP_LOGE(BLE_TAG, "Unsupported GATT operation: %d", ctxt->op);
        return BLE_ATT_ERR_UNLIKELY;
     }

    ESP_LOGI(BLE_TAG, "Read request for Power Data characteristic");

    // Static offset to track sent values
    static uint16_t offset = 0;
    static uint16_t total_values = 288;
    static uint8_t max_pairs_per_response = 36;

    struct os_mbuf *om = ctxt->om;
        
    // Append type byte
    uint8_t type = 0x01; // Type: Power Data
    if (os_mbuf_append(om, &type, sizeof(type)) != 0) {
        ESP_LOGE(BLE_TAG, "Failed to append type to buffer");
        return BLE_ATT_ERR_INSUFFICIENT_RES;
    }
          
    // Calculate number of pairs to send
    uint16_t remaining_values = total_values - offset;
    uint8_t num_pairs = (remaining_values > max_pairs_per_response) ? max_pairs_per_response : remaining_values;

    if (num_pairs == 0) {
        ESP_LOGI(BLE_TAG, "All 288 values sent, resetting offset");
        offset = 0;
        return 0;
    }

    // Loop through the data and append each value
    for (uint8_t i = 0; i < num_pairs; i++) {
        uint32_t energy_x10 = (uint32_t)(grid_power[offset + i] * 10.0f);

        // Determine the number of bytes needed to encode the value
        uint8_t encoded_value[4];
        uint8_t bytes_written = encode_le_uint32(energy_x10, encoded_value);

        // Remove leading zero bytes for compact encoding
        uint8_t length = bytes_written; // Default to 4 bytes
        // for (int j = 3; j >= 0; j--) {
        //     if (encoded_value[j] != 0) break;
        //     length--;
        // }

        // Append the length byte
        if (os_mbuf_append(om, &length, sizeof(length)) != 0) {
            ESP_LOGE(BLE_TAG, "Failed to append length for value %d", offset + i);
            return BLE_ATT_ERR_INSUFFICIENT_RES;
        }

        // Append the value (only the necessary bytes)
        if (os_mbuf_append(om, encoded_value, length) != 0) {
            ESP_LOGE(BLE_TAG, "Failed to append value %d", offset + i);
            return BLE_ATT_ERR_INSUFFICIENT_RES;
        }

        ESP_LOGI(BLE_TAG, "Appended Value %d: %.1f kWh (scaled: %lu), Length: %d",
                 offset + i, grid_power[offset + i], energy_x10, length);
    }

    // Update offset
    offset += num_pairs;
    if (offset >= total_values) {
        offset = 0;
        ESP_LOGI(BLE_TAG, "All 288 values sent, resetting offset");
    }

    return 0;
}

static int firstTimeConfigure(uint16_t conn_handle, uint16_t attr_handle,
struct ble_gatt_access_ctxt *ctxt, void *arg) {
    //Read can be implemented here 
            uint8_t index = 0;
            int rc;
            if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR)
            {
                // load_first_time_config_from_nvs();
                //uint8_t index = 0;
                // Log reading
                ESP_LOGI(FIRST_TIME_TAG, "Reading FIRST_TIME_CHR for conn_handle=%d", conn_handle);
                
                //Device Type
                uint8_t deviceType_len = 1;
                ESP_LOGI(FIRST_TIME_TAG, "Read Device Type : %d", FirstTimeConfig.device_type);
                payload[index++] = deviceType_len;
                payload[index++] = FirstTimeConfig.device_type;

                //Time 
                uint8_t time_len = strlen(FirstTimeConfig.time);
                ESP_LOGI(FIRST_TIME_TAG, "Read Time: %s (len=%d)", FirstTimeConfig.time, time_len);
                payload[index++] = time_len;
                memcpy(&payload[index], FirstTimeConfig.time, time_len);
                index += time_len;

                // Date 
                uint8_t date_len = strlen(FirstTimeConfig.date);
                ESP_LOGI(FIRST_TIME_TAG, "Read Date: %s (len=%d)", FirstTimeConfig.date, date_len);
                payload[index++] = date_len;
                memcpy(&payload[index], FirstTimeConfig.date, date_len);
                index += date_len;

                // PV Strings
                // Range of the pv strings is from 1 to 10
                uint8_t pv_string_len = 1;
                ESP_LOGI(FIRST_TIME_TAG, "Entered the pv string as (len=%d) and strings as %d", pv_string_len, FirstTimeConfig.num_of_pvStrings);
                payload[index++] = pv_string_len;
                payload[index++] = FirstTimeConfig.num_of_pvStrings;
                //index += pv_string_len;

                //Phases
                uint8_t phases_len = 1;
                ESP_LOGI(FIRST_TIME_TAG, "No of Phases: %d", FirstTimeConfig.num_of_phases);
                payload[index++] = phases_len;
                payload[index++] = FirstTimeConfig.num_of_phases;

                //For the mppts
                uint8_t mppt_len = 1;
                ESP_LOGI(FIRST_TIME_TAG, "No of Mppts used: %d", FirstTimeConfig.num_of_mppts);
                payload[index++] = mppt_len;
                payload[index++] = FirstTimeConfig.num_of_mppts;

                //Dynamic Power Sharing
                uint8_t dyn_pow_sharing_len = 1;
                ESP_LOGI(FIRST_TIME_TAG, "Whether dynamic power sharing is enabled: %d", FirstTimeConfig.dynamic_power_sharing);
                payload[index++] = dyn_pow_sharing_len;
                payload[index++] = FirstTimeConfig.dynamic_power_sharing;                           

                //Total Rated Power Enum
                uint8_t trp_len = strlen(FirstTimeConfig.rated_power);
                ESP_LOGI(FIRST_TIME_TAG, "Total Rated Power: %s (len=%d)", FirstTimeConfig.rated_power, trp_len);
                payload[index++] = trp_len;
                memcpy(&payload[index], FirstTimeConfig.rated_power, trp_len);
                index += trp_len;

                //Serial Number
                uint8_t serial_len = strlen(FirstTimeConfig.serial_number);
                ESP_LOGI(FIRST_TIME_TAG, "Serial Number: %s (len=%d)", FirstTimeConfig.serial_number, serial_len);
                payload[index++] = serial_len;
                memcpy(&payload[index], FirstTimeConfig.serial_number, serial_len);
                index += serial_len;

                //Send the payload
                rc = os_mbuf_append(ctxt->om, payload, index);
                return rc == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
            }
            //Write can be implemented her
            if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR)
            {
                // Writing the code for the BLE write operation 
                // Handle updates (SET commands based on your first byte inside ctxt->om->om_data)
                // if (ctxt->om->om_len < 1){
                //     return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
                // }

                uint8_t status = 0x00;                  //Default to failure
                uint8_t cmd = ctxt->om->om_data[0];     //For getting the command for the write operation 
                index = 1;
                switch(cmd){
                    case SET_FIRST_TIME_DATA:{
                        ESP_LOGI(FIRST_TIME_TAG,"SET_FIRST_TIME_DATA Command Received");
                        if (ctxt->om->om_len >= 2){

                            // Receive Device Type
                            uint8_t len_device = ctxt->om->om_data[index++];
                            //Handling the error casee
                            if (len_device != 1){
                                ESP_LOGE(FIRST_TIME_TAG,"Could not parse Device-Type length");
                                break;
                                // goto code_failure;
                            }
                            //Parsing the device type
                            FirstTimeConfig.device_type = ctxt->om->om_data[index++];
                            ESP_LOGI(FIRST_TIME_TAG,"Device type received from BLE is %d",FirstTimeConfig.device_type);

                            //Read Time 
                            uint8_t time_len = ctxt->om->om_data[index++];
                            ESP_LOGI(FIRST_TIME_TAG, "Parsed time_len = %d", time_len);
                            memcpy(FirstTimeConfig.time, &ctxt->om->om_data[index], time_len);
                            FirstTimeConfig.time[time_len] = '\0';
                            ESP_LOGI(FIRST_TIME_TAG, "Parsed time is %s", FirstTimeConfig.time);
                            index += (time_len);
                            
                            //Read Date 
                            uint8_t date_len = ctxt->om->om_data[index++];
                            ESP_LOGI(FIRST_TIME_TAG, "Parsed date_len = %d", date_len);
                            if (index + date_len > ctxt->om->om_len) {
                                ESP_LOGE(FIRST_TIME_TAG, "Date length overflow! index1: %d, date_len: %d, total: %d", index, date_len, ctxt->om->om_len);
                                break;
                            }
                            memcpy(FirstTimeConfig.date, &ctxt->om->om_data[index], date_len);
                            FirstTimeConfig.date[date_len] = '\0';
                            ESP_LOGI(FIRST_TIME_TAG, "Parsed date = %s", FirstTimeConfig.date);
                            index += date_len;

                            // Connector Types (can be 1 or 2)
                            uint8_t pv_str_len = ctxt->om->om_data[index++];
                            if (pv_str_len != 1) {
                                ESP_LOGE(FIRST_TIME_TAG,"Invalid number of connectors: %d", pv_str_len);
                                break;
                            }
                            FirstTimeConfig.num_of_pvStrings = ctxt->om->om_data[index++];
                            ESP_LOGI(FIRST_TIME_TAG,"pv strings found: %d", FirstTimeConfig.num_of_pvStrings);
                            
                            //Phases Types
                            uint8_t len_phase = ctxt->om->om_data[index++];
                            if (len_phase != 1){ 
                                ESP_LOGE(FIRST_TIME_TAG,"Invalid number of phases");
                                break;
                            }
                            FirstTimeConfig.num_of_phases = ctxt->om->om_data[index++];
                            ESP_LOGI(FIRST_TIME_TAG,"FirstTimeConfig.num_of_phases %d",FirstTimeConfig.num_of_phases);

                            //No of mppts types
                            uint8_t len_mppts = ctxt->om->om_data[index++];
                            if (len_mppts != 1){ 
                                ESP_LOGE(FIRST_TIME_TAG,"No of Power Converter Modules CASE FAILED ");
                                break;
                            }
                            FirstTimeConfig.num_of_mppts = ctxt->om->om_data[index++];
                            ESP_LOGI(FIRST_TIME_TAG,"FirstTimeConfig.num_of_mppts %d",FirstTimeConfig.num_of_mppts);

                            //Dynamic Power Sharing Types
                            uint8_t len_dynamic_pow_len = ctxt->om->om_data[index++];
                            if (len_dynamic_pow_len < 1){  
                                break;
                            }
                            FirstTimeConfig.dynamic_power_sharing = ctxt->om->om_data[index++];
                            ESP_LOGI(FIRST_TIME_TAG,"FirstTimeConfig.dynamic_power_sharing %d",FirstTimeConfig.dynamic_power_sharing);

                            // Read Total Rated Power (enum)
                            uint8_t trp_len = ctxt->om->om_data[index++];
                            ESP_LOGI(FIRST_TIME_TAG, "Parsed total rated power length = %d", trp_len);
                            memcpy(FirstTimeConfig.rated_power, &ctxt->om->om_data[index], trp_len);
                            FirstTimeConfig.rated_power[trp_len] = '\0';
                            ESP_LOGW(FIRST_TIME_TAG, "Parsed Total Rated Power Value = %s", FirstTimeConfig.rated_power);
                            index += trp_len;
                            
                            //Read Serial Number 
                            uint8_t serial_num_len = ctxt->om->om_data[index++];
                            ESP_LOGI(FIRST_TIME_TAG, "Parsed serial_len = %d", serial_num_len);
                            memcpy(FirstTimeConfig.serial_number, &ctxt->om->om_data[index], serial_num_len);
                            FirstTimeConfig.serial_number[serial_num_len] = '\0';
                            ESP_LOGI(FIRST_TIME_TAG, "Parsed serial number = %s", FirstTimeConfig.serial_number);
                            index += serial_num_len;
                        }
                            // Turning the flag for the nvs saving done
                            // firstTimeConfigData.ftcSettingFlagDone = 1;
                            
                            // save_firstTimeConfig_to_nvs();

                            // send_firstTime_config_status_notification(conn_handle, notify_first_time_handle, SET_FIRST_TIME_DATA, 1);
                            break;

                        // code_failure:
                            // send_firstTime_config_status_notification(conn_handle, notify_first_time_handle, SET_FIRST_TIME_DATA, 0);
                            // break;
                        }
                        // else {
                            // send_firstTime_config_status_notification(conn_handle, notify_first_time_handle, SET_FIRST_TIME_DATA, 0);
                        // }
                        default:{
                            ESP_LOGE(FIRST_TIME_TAG,"Unsupported Command");
                            // send_firstTime_config_status_notification(conn_handle, notify_first_time_handle, cmd, 0);
                            break;
                        }
                    } 
                }
                return 0;
            }

// BLE Services Definition
// Define BLE Services & Characteristics
static const struct ble_gatt_svc_def gatt_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = UUID_DECLARE_WIFI(WIFI_SERVICE),
        .characteristics = (struct ble_gatt_chr_def[]) {
            {
                .uuid = UUID_DECLARE_WIFI(DATA_EXCHANGE_CHR),
                .access_cb = rw_char_access,
                .val_handle = &rw_char_val_handle,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_INDICATE
            },
            { 0 }
        }
    },
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = UUID_DECLARE_INV(Inverter_Read_Service),
        .characteristics = (struct ble_gatt_chr_def[]) {
            {
                .uuid = UUID_DECLARE_INV(View_live_parameters),
                .access_cb = view_live_params_access,
                .val_handle = &View_live_parameters_val_handle,
                .flags = BLE_GATT_CHR_F_READ 
            },
            {
                .uuid = UUID_DECLARE_INV(View_inverter_status),
                .access_cb = view_inverter_status_access,
                .val_handle = &View_inverter_status_val_handle,
                .flags = BLE_GATT_CHR_F_READ 
            },
            { 0 }
        }
    },
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = UUID_DECLARE_INV(energy_data_service),
        .characteristics = (struct ble_gatt_chr_def[]) {
            {
                .uuid = UUID_DECLARE_INV(energy_data_characteristic),
                .access_cb = energy_data_access,
                .val_handle = &energy_data_val_handle,
                .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_INDICATE
            },
            {
                .uuid = UUID_DECLARE_INV(power_data_characteristic),
                .access_cb = power_data_read,
                .val_handle = &power_data_val_handle,
                .flags = BLE_GATT_CHR_F_READ 
            },
            { 0 }
        }
    },
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = UUID_DECLARE_INV(INVERTER_CONFIG_SERVICE_UUID),
        .characteristics = (struct ble_gatt_chr_def[]) {
            {
                .uuid = UUID_DECLARE_INV(STARTUP_SETTINGS_CHAR_UUID),
                .access_cb = startup_settings_access,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_INDICATE,
                .val_handle = &startup_settings_val_handle
            },
            {
                .uuid = UUID_DECLARE_INV(TRIP_SETTINGS_CHAR_UUID),
                .access_cb = trip_settings_access,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_INDICATE,
                .val_handle = &trip_settings_val_handle
            },
            {
                .uuid = UUID_DECLARE_INV(INVERTER_MODE_CHAR_UUID),
                .access_cb = inverter_mode_settings_access,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_INDICATE,
                .val_handle = &inverter_mode_val_handle
            },
            {
                .uuid = UUID_DECLARE_INV(MPPT_MODE_UUID),
                .access_cb = mppt_mode_settings_access,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_INDICATE,
                .val_handle = &mppt_mode_val_handle
            },
            {
                .uuid = UUID_DECLARE_INV(DATETIME_MODE_UUID),
                .access_cb = date_time_access,
                .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_INDICATE,
                .val_handle = &date_time_val_handle
            },
            {
                .uuid = UUID_DECLARE_INV(CLEAR_ENERGY_DATA_UUID),
                .access_cb = clear_energy_data_access,
                .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_INDICATE,
                .val_handle = &clear_energy_data_val_handle
            },
            {
                .uuid = UUID_DECLARE_INV(CLEAR_FAULT_FIFO_UUID),
                .access_cb = clear_fault_fifo_data_access,
                .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_INDICATE,
                .val_handle = &clear_fault_fifo_val_handle
            },
            {
                .uuid = UUID_DECLARE_INV(SET_RESTART_TIMER_UUID),
                .access_cb = restart_timer_settings_access,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_INDICATE,
                .val_handle = &set_restart_timer_val_handle
            },
            {
                .uuid = UUID_DECLARE_INV(ON_OFF_SETTINGS_UUID),
                .access_cb = onoff_setting_access,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_INDICATE,
                .val_handle = &on_off_settings_val_handle
            },
            {
                .uuid = UUID_DECLARE_INV(SET_SERIAL_NUMBER_UUID),
                .access_cb = set_serial_number_access,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_INDICATE,
                .val_handle = &set_serial_number_val_handle
            },
            {
                .uuid = UUID_DECLARE_INV(CALIBRATION_UUID),
                .access_cb = calibration_settings_access,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_INDICATE,
                .val_handle = &calibration_val_handle
            },
            {
                .uuid = UUID_DECLARE_INV(Zero_Export_Control_UUID),
                .access_cb = zero_export_control_access,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_INDICATE,
                .val_handle = &zero_export_control_val_handle
            },
            {
                .uuid = UUID_DECLARE_INV(Set_inverter_installation_date_UUID),
                .access_cb = installation_date_access,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_INDICATE,
                .val_handle = &Set_inverter_installation_date_val_handle
            },
            { 0 }
        }
    },
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = UUID_DECLARE_INV(Fault_data_service),
        .characteristics = (struct ble_gatt_chr_def[]) {
            {
                .uuid = UUID_DECLARE_INV(Fault_data_chr),
                .access_cb = fault_history_access,
                .val_handle = &fault_data_val_handle,
                .flags = BLE_GATT_CHR_F_READ
            },
            { 0 }
        }
    },
/* === Service Definition === */
{
    .type = BLE_GATT_SVC_TYPE_PRIMARY,
    .uuid = UUID_DECLARE_FIRST_TIME(firstTimeService),
    .characteristics = (struct ble_gatt_chr_def[]) {
        {
            .uuid = UUID_DECLARE_FIRST_TIME(FIRST_TIME_CHAR),
            .access_cb = firstTimeConfigure,
            .val_handle = &firstTimeConfigure_handle,
            .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_NOTIFY 
        },
        { 0 }
    }
},
{ 0 }
};



// BLE GAP Event Handler
static int ble_gap_event(struct ble_gap_event *event, void *arg) {
    switch (event->type) {
        case BLE_GAP_EVENT_CONNECT:
            ESP_LOGI(BLE_TAG, "Connected: %s", event->connect.status == 0 ? "OK" : "FAILED");
            if (event->connect.status == 0) {
                conn_handle = event->connect.conn_handle;
                ble_connected=true;
                int rc = ble_gattc_exchange_mtu(conn_handle, NULL, NULL);
                if (rc != 0) {
                    ESP_LOGE(BLE_TAG, "Failed to initiate MTU exchange: %d", rc);
                } else {
                    ESP_LOGI(BLE_TAG, "MTU exchange initiated");
                }
                int mtu_size = ble_att_mtu(conn_handle);
                ESP_LOGI(BLE_TAG, "Initial MTU size: %d bytes", mtu_size);
            } else {
                conn_handle = BLE_HS_CONN_HANDLE_NONE;
                ble_app_advertise();
            }
            break;
        case BLE_GAP_EVENT_DISCONNECT:
            ble_connected=false;
            ESP_LOGI(BLE_TAG, "Disconnected - Restarting Advertising");
            conn_handle = BLE_HS_CONN_HANDLE_NONE;
            indicate_enabled = false;
            ble_app_advertise();
            break;
        case BLE_GAP_EVENT_ADV_COMPLETE:
            ESP_LOGI(BLE_TAG, "Advertising Complete - Restarting");
            ble_app_advertise();
            break;
        case BLE_GAP_EVENT_SUBSCRIBE:
            ESP_LOGI(BLE_TAG, "Subscription event: attr_handle=%d, subscribed=%d",
                     event->subscribe.attr_handle, event->subscribe.cur_indicate);
            if (event->subscribe.attr_handle == rw_char_val_handle) {
                indicate_enabled = event->subscribe.cur_indicate;
                ESP_LOGI(BLE_TAG, "Wi-Fi Indications %s, conn_handle: %d", indicate_enabled ? "enabled" : "disabled", conn_handle);
            }
            break;
        case BLE_GAP_EVENT_NOTIFY_TX:
            if (event->notify_tx.indication) {
                ESP_LOGI(BLE_TAG, "Indication acknowledged, status=%d", event->notify_tx.status);
            }
            break;
        case BLE_GAP_EVENT_MTU:
            ESP_LOGI(BLE_TAG, "MTU updated: %d bytes", event->mtu.value);
            break;
        default:
            break;
    }
    return 0;
}

// static int ble_gap_event(struct ble_gap_event *event, void *arg) {
//     switch (event->type) {
//         case BLE_GAP_EVENT_CONNECT:
//             ESP_LOGI(BLE_TAG, "Connected: %s", event->connect.status == 0 ? "OK" : "FAILED");
//             if (event->connect.status == 0) {
//                 conn_handle = event->connect.conn_handle;
//                 ble_connected = true;
//                 indicate_enabled = false; // Reset indication state on new connection
                
//                 int rc = ble_gattc_exchange_mtu(conn_handle, NULL, NULL);
//                 if (rc != 0) {
//                     ESP_LOGE(BLE_TAG, "Failed to initiate MTU exchange: %d", rc);
//                 } else {
//                     ESP_LOGI(BLE_TAG, "MTU exchange initiated");
//                 }
                
//                 int mtu_size = ble_att_mtu(conn_handle);
//                 ESP_LOGI(BLE_TAG, "Initial MTU size: %d bytes", mtu_size);
//             } else {
//                 conn_handle = BLE_HS_CONN_HANDLE_NONE;
//                 ble_connected = false;
//                 indicate_enabled = false;
//                 ble_app_advertise();
//             }
//             break;
            
//         case BLE_GAP_EVENT_DISCONNECT:
//             ESP_LOGI(BLE_TAG, "Disconnected - Restarting Advertising");
//             ble_connected = false;
//             conn_handle = BLE_HS_CONN_HANDLE_NONE;
//             indicate_enabled = false;
//             ble_app_advertise();
//             break;
            
//         case BLE_GAP_EVENT_ADV_COMPLETE:
//             ESP_LOGI(BLE_TAG, "Advertising Complete - Restarting");
//             ble_app_advertise();
//             break;
            
//         case BLE_GAP_EVENT_SUBSCRIBE:
//             ESP_LOGI(BLE_TAG, "Subscription event: attr_handle=%d, subscribed=%d",
//                      event->subscribe.attr_handle, event->subscribe.cur_indicate);
//             if (event->subscribe.attr_handle == rw_char_val_handle) {
//                 indicate_enabled = event->subscribe.cur_indicate;
//                 ESP_LOGI(BLE_TAG, "Wi-Fi Indications %s, conn_handle: %d", 
//                          indicate_enabled ? "enabled" : "disabled", conn_handle);
//             }
//             break;
            
//         case BLE_GAP_EVENT_NOTIFY_TX:
//             if (event->notify_tx.indication) {
//                 if (event->notify_tx.status == 0) {
//                     ESP_LOGI(BLE_TAG, "Indication acknowledged successfully");
//                 } else {
//                     ESP_LOGI(BLE_TAG, "Indication failed, status=%d", event->notify_tx.status);
                    
//                     // You might want to handle failed indications here
//                     // For example, retry logic or marking the connection as problematic
//                 }
//             }
//             break;
            
//         case BLE_GAP_EVENT_MTU:
//             ESP_LOGI(BLE_TAG, "MTU updated: %d bytes", event->mtu.value);
//             break;
            
//         default:
//             break;
//     }
//     return 0;
// }


// BLE Advertising
//  void ble_app_advertise(void) {
//      update_ble_device_name();
//     struct ble_gap_adv_params adv_params = {
//         .conn_mode = BLE_GAP_CONN_MODE_UND,
//         .disc_mode = BLE_GAP_DISC_MODE_GEN
//     };
//     struct ble_hs_adv_fields fields = {
//         .name = (uint8_t *)device_name,
//         .name_len = strlen(device_name),
//         .name_is_complete = 1,
//         .flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP
//     };
//     ble_uuid16_t service_uuids[] = {
//         BLE_UUID16_INIT(WIFI_SERVICE),
//         BLE_UUID16_INIT(INVERTER_CONFIG_SERVICE_UUID)
//     };
//     fields.uuids16 = service_uuids;
//     fields.num_uuids16 = 2;
//     fields.uuids16_is_complete = 1;
//     ble_gap_adv_set_fields(&fields);
//     int rc = ble_gap_adv_start(BLE_OWN_ADDR_PUBLIC, NULL, BLE_HS_FOREVER, &adv_params, ble_gap_event, NULL);
//     if (rc == 0) {
//         ESP_LOGI(BLE_TAG, "BLE Advertising...");
//     } else {
//         ESP_LOGE(BLE_TAG, "Failed to start advertising: %d", rc);
//     }
// }
void ble_app_advertise(void) {
    update_ble_device_name();  // Ensure latest device_name

    struct ble_gap_adv_params adv_params = {
        .conn_mode = BLE_GAP_CONN_MODE_UND,
        .disc_mode = BLE_GAP_DISC_MODE_GEN
    };

    struct ble_hs_adv_fields fields = {
        .flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP,
        .name = (uint8_t *)(FirstTimeConfig.serial_number),
        .name_len = strlen(FirstTimeConfig.serial_number),
        .name_is_complete = 1,
    };

    ble_uuid16_t service_uuids[] = {
        BLE_UUID16_INIT(WIFI_SERVICE),
        BLE_UUID16_INIT(INVERTER_CONFIG_SERVICE_UUID)
    };
    fields.uuids16 = service_uuids;
    fields.num_uuids16 = 2;
    fields.uuids16_is_complete = 1;

    ble_gap_adv_set_fields(&fields);

    // Optional: Move name to scan response if too long
    struct ble_hs_adv_fields rsp_fields = {
        .name = (uint8_t *)(FirstTimeConfig.serial_number),
        .name_len = strlen(FirstTimeConfig.serial_number),
        .name_is_complete = 1,
    };
    ble_gap_adv_rsp_set_fields(&rsp_fields);

    int rc = ble_gap_adv_start(BLE_OWN_ADDR_PUBLIC, NULL, BLE_HS_FOREVER, &adv_params, ble_gap_event, NULL);
    if (rc == 0) {
        ESP_LOGI(BLE_TAG, "BLE Advertising with name: %s", FirstTimeConfig.serial_number);
    } else {
        ESP_LOGE(BLE_TAG, "Failed to start advertising: %d", rc);
    }
}


// BLE Host Synced Callback
static void ble_host_synced(void) {
    ESP_LOGI(BLE_TAG, "Serial Number at startup: %s", FirstTimeConfig.serial_number);
    update_ble_device_name();
    ESP_LOGI(BLE_TAG, "Serial Number after function called: %s", FirstTimeConfig.serial_number);
    ble_svc_gap_device_name_set(FirstTimeConfig.serial_number);
    ble_app_advertise();
    ESP_LOGI(BLE_TAG, "Serial Number at advertising: %s", FirstTimeConfig.serial_number);
}

// BLE Reset Callback
static void ble_on_reset(int reason) {
    ESP_LOGI(BLE_TAG, "BLE reset with reason: %d", reason);
}

// BLE Initialization
//nvs in main
void ble_init(void) {
    // if (nvs_flash_init() == ESP_ERR_NVS_NO_FREE_PAGES) {
    //     nvs_flash_erase();
    //     nvs_flash_init();
    // }
    //load_NVS_data();
    nimble_port_init();
    ble_hs_cfg.sync_cb = ble_host_synced;
    ble_hs_cfg.reset_cb = ble_on_reset;
    ble_svc_gap_init();
    ble_svc_gatt_init();
    update_ble_device_name(); 
    ble_gatts_count_cfg(gatt_svcs);
    ble_gatts_add_svcs(gatt_svcs);
    int rc = ble_att_set_preferred_mtu(185);
    if (rc != 0) {
        ESP_LOGE(BLE_TAG, "Failed to set preferred MTU: %d", rc);
    }
    nimble_port_freertos_init((void *)nimble_port_run);
}

// Main Application
void ble_app_main(void) {
    ESP_LOGI(BLE_TAG, "Initializing...");
    ble_init();
    wifi_init();
    // while (1) {
    //     vTaskDelay(pdMS_TO_TICKS(1000));
    // }
}