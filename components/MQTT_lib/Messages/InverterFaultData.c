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

void create_inverter_fault_data_request(){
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

    // Add fault related info to the root JSON
    cJSON_AddNumberToObject(json,"faultCode", invFault.faultCode);
    cJSON_AddStringToObject(json,"occurredAt",invFault.occurredAt);
    cJSON_AddStringToObject(json,"clearedAt",invFault.clearedAt);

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
    char *jsonString = create_json_call_string("InverterFaultData", json);
    if (jsonString) {
        // Print the JSON string
        // ESP_LOGI(MQTT_TAG,"InverterFaultData Message");
        // ESP_LOGI(MQTT_TAG,"%s\n", jsonString);
        free(jsonString);
        jsonString = NULL;
    }
}