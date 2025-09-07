#include "cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "esp_log.h"
#include "../../../main/main.h"
#include "../components/MQTT_lib/Operations/ValidateMessage.h"
#include "../components/CAN_lib/CAN.h"
#include "../components/MQTT_lib/Operations/FormMessage.h"
#include "../components/MQTT_lib/MQTT/MQTT.h"
#include <ctype.h>

void create_grid_power_periodic_data_request(){
    // Create root JSON object
    cJSON *json = cJSON_CreateObject();
    if (json == NULL) {
        ESP_LOGE(MQTT_TAG, "Failed to allocate memory for JSON object");
        return;
    }

    // Add timestamp
    char *timestamp = get_current_timestamp();
    if (timestamp != NULL) {
        cJSON_AddStringToObject(json, "timestamp", timestamp);
        free(timestamp);
    } else {
        ESP_LOGE(MQTT_TAG, "Failed to get timestamp");
    }

    // Create arrays for grid measurements
    cJSON *gridPower = cJSON_CreateArray();
    if (gridPower == NULL) {
        ESP_LOGE(MQTT_TAG, "Failed to create gridPower array");
        cJSON_Delete(json);
        return;
    }
    cJSON_AddItemToObject(json, "gridPower", gridPower);
    for (int i = 0; i < POWER_ARRAY_LENGTH; i++) {
        cJSON *number = cJSON_CreateNumber(round_to_2dp(grid_power[i]));
        if (number == NULL) {
            ESP_LOGE(MQTT_TAG, "Failed to create number for grid_power[%d]", i);
            cJSON_Delete(json);
            return;
        }
        cJSON_AddItemToArray(gridPower, number);
    }

    // Serialize JSON with a 4096-byte buffer (matching create_configuration_data_request)
    char *jsonPayload = cJSON_PrintBuffered(json, 4096 , 0);
    if (jsonPayload == NULL) {
        ESP_LOGE(MQTT_TAG, "Failed to serialize payload");
        cJSON_Delete(json);
        return;
    }

    // ESP_LOGI(MQTT_TAG, "SENDING Payload: %s", jsonPayload);
    free(jsonPayload);

    // Create JSON array using create_json_call_string
    char *jsonString = create_json_call_string("GridPowerPeriodicData", json);
    if (jsonString) {
        // Print the JSON string
        // ESP_LOGI(MQTT_TAG,"GridPowerPeriodicData Message");
        // ESP_LOGI(MQTT_TAG,"%s\n", jsonString);
        free(jsonString);
        jsonString = NULL;
    }
}