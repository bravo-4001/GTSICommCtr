#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "main.h"
#include "esp_flash.h"
#include "../components/CAN_lib/CAN.h"
#include "../components/WiFi_lib/WiFi.h"
#include "../components/BLE_lib/BLE.h"
#include "../../components/CAN_lib/CANFunctions.h"
#include "../../components/MQTT_lib/MQTT/MQTT.h"
#include "../../components/I2C_lib/I2CFunctions.h"
#include "esp_sntp.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"


char mcuVersion[] = "1.0";
TaskHandle_t core_0_task_handler = NULL;
TaskHandle_t energy_task_handler = NULL;
Flags flag = {
    .is_date_time_set = false,
    .is_nvs_data_loaded = false,
    .energy_database_created = false,
    .is_external_date_time_set = false,
    .is_mqtt_broker_connected = false,
    .is_serial_number_updated = false,
    .is_mqtt_initialized = false,
    .is_wifi_initialized = false,
    .is_nvs_config_data_loaded = false,
};

pecParametersStruct mutexPecParams; 
updateParamsStruct mutexUpdateParam;
configurationDataStruct mutexConfigurationData;

configurationDataStruct core0params = {
    .generalConfig = {
        .noOfPhases = SINGLE_PHASE,        // 0: Single phase, Three Phase
        .ratedPower = 3300,                // 3.3 kW
        .noOfMPPTTrackers = 1,
        .inverterMode = 1,                 // e.g., Mode 1
        .mpptMode = 1,
        .inverterOnOffCommand = 1,        
        .zecControl = DISABLE,
        .activePowerControl = 3300,        // 3.3 kW
        .reactivePowerControl = 0,         // 0 kVAR
        .fixedPowerFactor = 1.0f,            // UPF mode for now
        .fixedPFType = LAGGING_FPF,         // 0: Lagging, 1: Leading
    },

    .startupSettings = {
        .pvLowerStart = 100,               // V
        .pvUpperStart = 380,              // V

        .gridLowerStart = 204,             // V
        .gridUpperStart = 264,            // V  

        .residualCurrentTripMultiplier = 1.0f,
        .Risop = 15.0,                    // kOhm
        .Rison = 15.0                     // kOhm
    },

    .tripSettings = {
        .pvOverVoltage = 400,              // V
        .dcLinkOverVoltage = 445,          // V
        .gridUnderVoltage = 180,           // V
        .gridUpperVoltage = 264,           // V
        .pvSoftwareOverCurrent = 28,       // A
        .pvHardwareOverCurrent = 32,       // A
        .gridSoftwareOverCurrent = 28,     // A
        .gridHardwareOverCurrent = 32,     // A
        .pvLowPowerTrip = 250,                // W

        .gridLowerFrequency = 47.5,          // Hz
        .gridUpperFrequency = 52.0,          // Hz
        .pvInductorThermalTrip = 75,       // °C
        .heatSinkThermalTrip = 75,         // °C
        .gridInductorThermalTrip = 75,     // °C
        .restartTimer = 5,                 // sec
        .rcmuTripControl = ENABLE,         // Enabled
    },

    .calSettings = {
        // Offsets (set to 0)
        .pvVoltageOffset = 0,
        .pvCurrentOffset = 0.0f,
        .dcVoltageOffset = 0,
        .positiveDcVoltageOffset = 0,
        .negativeDcVoltageOffset = 0,
        .residualCurrentOffset = 0.0f,

        // Multipliers (set to 1.0)
        .pvVoltageMultiplier = 1.0f,
        .pvCurrentMultiplier = 1.0f,
        .dcLinkVoltageMultiplier = 1.0f,
        .positiveDcLinkVoltageMultiplier = 1.0f,
        .negativeDcLinkVoltageMultiplier = 1.0f,

        .gridVoltageMultiplier = 1.0f,
        .gridCurrentMultiplier = 1.0f,
        .zecCurrentMultiplier = 1.0f
    }
};

// Structural declaration of the first time configuration variables 
firstTimeConfig FirstTimeConfig = {
    .first_time_configured = false,
    .device_type = 0x04,
    .date = "", 
    .time = "",
    .num_of_phases = 0x01,
    .num_of_pvStrings = 0x01,
    .num_of_mppts = 0x01,
    .dynamic_power_sharing = 0x02,
    .rated_power = "3.3", 
    .serial_number = "ZT-1PhInverter",
};

pecParametersStruct pecParams = {0};
bool connected_internet = false;
bool mutexInternetStatus = false;
#define FIRST_TIME_CONFIG "first_time_config"
updateParamsStruct updateParams = {0};

char selected_ssid[MAX_SSID_LENGTH];
char selected_pass[MAX_PASSWORD_LENGTH];

bool sendFirstTimeMQTTCfgData = true;
bool send_change_cfg_installation_date = false;

float grid_power[POWER_ARRAY_LENGTH];
time_t current_time;
struct tm timeinfo;
inverterFaultStruct invFault;
SemaphoreHandle_t mutex;
uint8_t powerArrayDate = 0;
size_t file_entries = 0;
int fault_entries = 0;
uint8_t phase_info_mutex = NOT_RECEIVED;
uint8_t phase_info_core0 = NOT_RECEIVED;
bool isInvalidTime = false;



void core_0_task(void *pvParameters){
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    i2c_init();
    init_spiffs();   
    pecParams.canComm = 0; // Set CAN communication as Faulty initially
    vTaskDelay(500/portTICK_PERIOD_MS);
    while(1){
        if(flag.is_serial_number_updated == true && flag.is_mqtt_initialized == false && connected_internet == true){
            mqtt_init();
            ESP_LOGI(MAIN_TAG, "MQTT initialized");
            flag.is_mqtt_initialized = true;
        }
        if(flag.is_external_date_time_set == false && isInvalidTime == false){
            // Set Time from External RTC
            ESP_LOGI(MAIN_TAG, "in set_time_from_external_rtc");
            uint8_t ret = set_time_from_external_rtc();
            if(ret == 1)
                flag.is_external_date_time_set = true;
            else
                isInvalidTime = true;
        }
        if(flag.is_date_time_set == false && connected_internet == true){
            // Add condition to check internet status before syncing time
            uint8_t ret = sync_time();
            if(ret == 1)
                flag.is_date_time_set = true;
        }
        if(flag.is_nvs_config_data_loaded == false){
            load_NVS_config_data();
            flag.is_nvs_config_data_loaded = true;
            wifi_init();
            vTaskDelay(pdMS_TO_TICKS(1000)); // Give WiFi time to initialize
            flag.is_wifi_initialized = true;
            ESP_LOGI(MAIN_TAG, "Wifi initialized");
            file_entries =  count_lines_in_file(REQ_FILE_PATH);
            fault_entries = count_fault_entries();
            if(file_entries > 0){
                update_cleared_at_of_latest_fault("Power Outage");
            }
            ble_init();
            // printConfigurationParameters(&core0params);
        }
        if((flag.is_date_time_set == true || flag.is_external_date_time_set == true) && flag.is_nvs_data_loaded == false){
            load_NVS_data();
            flag.is_nvs_data_loaded = true;
        }
        if(flag.is_nvs_config_data_loaded && (flag.is_date_time_set == true || flag.is_external_date_time_set == true)){
            time(&current_time);  // Get current time
            update_power_array();
            mqtt_loop();
        }
        if(flag.is_wifi_initialized == true){
            wifi_loop();
        }

        if(flag.is_date_time_set == true || flag.is_external_date_time_set == true){
            
            update_inverter_fault();
        }
        
        log_energy();

        // Check if any configuration is changed and update to NVS
        if(updateParams.source > 0 && updateParams.nvsUpdate == 0){
            update_config_nvs();
            // Data Updated in memory
            updateParams.nvsUpdate = 1;
            // To update data on other core
            updateParams.modifiedFlag = ~updateParams.modifiedFlag; 
            ESP_LOGI(MAIN_TAG, "Configuration data updated in NVS");
            printConfigurationParameters(&core0params);
            printUpdateParams(&updateParams);
        }
        if(xSemaphoreTake(mutex, (TickType_t) 1) == pdTRUE){
            // Copy the received CAN message to shared memory
            memcpy(&mutexUpdateParam, &updateParams, sizeof(updateParamsStruct));
            memcpy(&pecParams,&mutexPecParams,sizeof(pecParametersStruct));
            memcpy(&mutexConfigurationData,&core0params,sizeof(configurationDataStruct));
            // Update the phase info mutex variable
            if(phase_info_mutex != NOT_RECEIVED){
                phase_info_core0 = phase_info_mutex;
                core0params.generalConfig.noOfPhases = phase_info_core0;
            }
            // Update internetStatus variable
            mutexInternetStatus = connected_internet; // Update internet status in mutex

            // Will be called after data is exchanged via mutex and informed to other core
            if(updateParams.source == SRC_MQTT && updateParams.nvsUpdate){
                initialize_updateParams();  
                ESP_LOGI(MAIN_TAG, "Update Params initialized from MQTT");
            }
            // else if(updateParams.source == SRC_BLE && updateParams.nvsUpdate && updateParams.mqttUpdate)
            else if(updateParams.source == SRC_BLE && updateParams.nvsUpdate && (sendFirstTimeMQTTCfgData || updateParams.mqttUpdate == 1)){
            // else if(updateParams.source == SRC_BLE && updateParams.nvsUpdate)
                initialize_updateParams();
                ESP_LOGI(MAIN_TAG, "Update Params initialized from BLE");
            }

            // Unlock the mutex after writing to shared memory
            xSemaphoreGive(mutex);
        }

        vTaskDelay(100 / portTICK_PERIOD_MS);
    }
}

void app_main(void){
    esp_log_level_set("*", ESP_LOG_INFO);
    esp_log_level_set(ENERGY_TAG, ESP_LOG_INFO);
    esp_log_level_set(TEST_TAG, ESP_LOG_ERROR);
    esp_log_level_set(CAN_TAG, ESP_LOG_ERROR);
    esp_log_level_set(ENERGY_DATA, ESP_LOG_INFO);
    esp_log_level_set(MAIN_TAG, ESP_LOG_INFO);
    esp_log_level_set(NVS_TAG, ESP_LOG_INFO);
    esp_log_level_set(MQTT_TAG, ESP_LOG_INFO);
    esp_log_level_set(WIFI_TAG, ESP_LOG_INFO);
    esp_log_level_set(TEST_TAG, ESP_LOG_INFO);
    esp_log_level_set(BLE_TAG, ESP_LOG_INFO);
    esp_log_level_set(TIME_TAG, ESP_LOG_INFO);
     esp_log_level_set(SPIFFS_TAG, ESP_LOG_INFO);
    //Initialize the mutex
    mutex = xSemaphoreCreateBinary();
    xSemaphoreGive(mutex);

    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Reading whether the first time configuration flag is initialised or not 
    nvs_handle_t nvs_handle_main;
    esp_err_t err;

    // Opening the nvs database for reading the configuration values 
    err = nvs_open(CONFIGURATIONS, NVS_READWRITE, &nvs_handle_main);  
    if (err != ESP_OK) {
        ESP_LOGI(NVS_TAG,"Error (%s) opening NVS handle!\n", esp_err_to_name(err));
        return;
    }

    // Trying to read whether the first time configuration is set or not
    // If it wont be set we will set the value of the create and set its value to false in the nvs
    // Read firstTimeConfigurationFlag
    err = nvs_get_u8(nvs_handle_main, FIRST_TIME_CONFIG, &FirstTimeConfig.first_time_configured);

    if (err != ESP_OK){
    //err = nvs_set_u8(nvs_handle_main, FIRST_TIME_CONFIG, true);
    //if (err != ESP_OK){
    ESP_LOGE("NVS", "Could not read first time config flag");
    //}
    //nvs_commit(nvs_handle_main);    
    }
    nvs_close(nvs_handle_main);

    if (FirstTimeConfig.first_time_configured){
        ble_init();
        while (true){
            vTaskDelay(1000);
        }
    }
    else{
        ble_init();
        while (true){
            vTaskDelay(1000);
        }
    }



    //timer_init();
   
    //xTaskCreatePinnedToCore(core_0_task, "core_0_task", 1024*10, NULL, 5, &core_0_task_handler, 0);
    //xTaskCreatePinnedToCore(energy_task, "energy_task", 4096, NULL, 8, &energy_task_handler, 0);

    while(true){
        // static bool test_flag = false;

        // if(phase_info_core0 != NOT_RECEIVED && test_flag == false){
        //     ESP_LOGI(MAIN_TAG, "Phase info received from CAN : %d", phase_info_core0);
        //     test_flag = true;
        // }

        // ESP_LOGI(MAIN_TAG, "Load Current = %.2f, %.2f, %.2f A", 
        //         pecParams.iLoad[0], pecParams.iLoad[1], pecParams.iLoad[2]);


        // static uint8_t counter = 0;
        // counter++;
        // if(counter >= 3){
        //     ESP_LOGI(MAIN_TAG, "Free heap : %lu bytes", esp_get_free_heap_size());
        //     counter = 0;    
        // }
        vTaskDelay(5000/portTICK_PERIOD_MS);
    }// end of while loop
}// end of app main
