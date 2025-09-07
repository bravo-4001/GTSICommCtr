
#include "../../main/main.h"  // Include for save_data_to_NVS function prototype
#include "nvs_flash.h"  // Include for NVS functions
#include "esp_log.h"  // Include for logging
#include <sys/stat.h> // for stat()
#include "esp_spiffs.h"

void update_inverter_fault(){
    if(pecParams.canComm == 0){
        // Edge case --> If communication fails with inverter
        if(invFault.faultStatus == ONGOING){
            invFault.faultStatus = IDLE;
            update_cleared_at_of_latest_fault("CAN Failed");
            ESP_LOGI(MAIN_TAG, "CAN Failed, Cleared ongoing fault with status CAN failed");
        }
        return;
    }

    if(pecParams.phaseIndependentData.inverterFault != 0 && invFault.faultStatus == IDLE){
        invFault.faultCode = pecParams.phaseIndependentData.inverterFault;
        gmtime_r(&current_time, &timeinfo);  // Get time in UTC
        strftime(invFault.occurredAt, sizeof(invFault.occurredAt), "%Y-%m-%dT%H:%M:%SZ", &timeinfo);
        invFault.faultStatus = ONGOING;
        // Save fault to file --> Initially with Ongoing as ClearedAt
        log_new_fault(&invFault);
        ESP_LOGI(MAIN_TAG, "Ongoing Logging fault with code: %u", invFault.faultCode);
    }
    else if(invFault.faultStatus == ONGOING && pecParams.phaseIndependentData.inverterFault == 0){
        gmtime_r(&current_time, &timeinfo);  // Get time in UTC
        strftime(invFault.clearedAt, sizeof(invFault.occurredAt), "%Y-%m-%dT%H:%M:%SZ", &timeinfo);
        invFault.faultStatus = CLEARED;
        // Save fault to file --> Update ClearedAt time
        update_fault_cleared_time_latest(&invFault);
        if(fault_entries < MAX_FAULT_ENTRIES){
            // If fault entries are less than max, increment the count
            fault_entries++;
        }
        ESP_LOGI(MAIN_TAG, "Fault entries: %d", fault_entries);
        ESP_LOGI(MAIN_TAG, "Logging fault with code: %u", invFault.faultCode);
    }
}
void reset_power_array_func(){
    for(int i=0;i<POWER_ARRAY_LENGTH;i++){
        grid_power[i] = 0.0f;
    }
    save_data_to_NVS(GENERAL_CONFIG, NVS_GRID_POWER, grid_power, sizeof(float)*POWER_ARRAY_LENGTH, NVS_TYPE_BLOB);
    ESP_LOGI(NVS_TAG, "Grid power array updated in NVS");
}

void update_power_array(){
    // Average the power array every 5 minutes
    static float average_power = 0.0f;
    static float power_sum = 0.0f;
    static uint32_t count = 0;
    // Save the grid power array to NVS
    localtime_r(&current_time, &timeinfo);  // Convert to local time
    // ESP_LOGI(MAIN_TAG, "Local time: %02d:%02d:%02d", 
    //         timeinfo.tm_hour, 
    //         timeinfo.tm_min,
    //         timeinfo.tm_sec);
    static uint8_t reset_power_array = 0;
    int minutes_since_midnight = timeinfo.tm_hour * 60 + timeinfo.tm_min;
    uint8_t index = minutes_since_midnight/5; // Calculate index based on current time
    grid_power[index] = average_power;
    static uint8_t previous_index = 0;
    static bool is_first_time = true;
    // ESP_LOGI(MAIN_TAG, "Minutes since midnight: %d", minutes_since_midnight);
    // ESP_LOGI(MAIN_TAG, "grid_power[%d] = %.2f", index, pecParams.gridPower);
    // ESP_LOGI(MAIN_TAG, "Index: %d", index);


    if(is_first_time || index != previous_index){
        is_first_time = false;
        previous_index = index;

        count++;
        power_sum += pecParams.gridPower;
        average_power = power_sum/count;
    
        count = 0; // Reset count for next average calculation
        power_sum = 0;
        // for (int i = 0; i < POWER_ARRAY_LENGTH; ++i) {
        //     ESP_LOGI(MAIN_TAG, "Index %d: %.2f", i, grid_power[i]);
        // }
        save_data_to_NVS(GENERAL_CONFIG, NVS_GRID_POWER, grid_power, sizeof(float)*POWER_ARRAY_LENGTH, NVS_TYPE_BLOB);
        ESP_LOGI(NVS_TAG, "Grid power array updated in NVS");
    }
    else{
        count++;
        power_sum += pecParams.gridPower;
        average_power = power_sum/count;
    }

    // Reset array at midnight for next day
    if(index == 0 && reset_power_array == 0){
        reset_power_array_func();
        reset_power_array = 1;
    }
    else if(index != 0)
        reset_power_array = 0;

}

void update_wifi_params(void){
    save_data_to_NVS(GENERAL_CONFIG, NVS_SSID, &selected_ssid, MAX_SSID_LENGTH, NVS_TYPE_STR);
    save_data_to_NVS(GENERAL_CONFIG, NVS_PASSWORD, &selected_pass, MAX_PASSWORD_LENGTH, NVS_TYPE_STR);
}

void update_serial_number(void){
    save_data_to_NVS(GENERAL_CONFIG, NVS_SERIAL_NUMBER, &serial_number, MAX_SERIAL_NUMBER_LENGTH, NVS_TYPE_STR);
    flag.is_serial_number_updated = true;
    ESP_LOGI(NVS_TAG, "Serial number updated: %s", serial_number);
}

void update_installation_date(void){
    save_data_to_NVS(CONFIGURATIONS, INSTALL_DATE, &energy.install_date, sizeof(energy.install_date), NVS_TYPE_U8);
    save_data_to_NVS(CONFIGURATIONS, INSTALL_MONTH, &energy.install_month, sizeof(energy.install_month), NVS_TYPE_U8);
    save_data_to_NVS(CONFIGURATIONS, INSTALL_YEAR, &energy.install_year, sizeof(energy.install_year), NVS_TYPE_U16);
    if(sendFirstTimeMQTTCfgData){
        // Only if started sending configuration data, publish MQTT message to send updated installation date
        send_change_cfg_installation_date = true;
    }
}