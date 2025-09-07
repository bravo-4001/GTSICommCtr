//ValidateMessage.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../../main/main.h"
#include "ValidateMessage.h"
#include <cJSON.h>
#include <stdlib.h>
#include "esp_log.h"
#include "cJSON.h"
#include "../components/MQTT_lib/MQTT/MQTT.h"

#define PERIODIC        1
#define EVENT_DRIVEN    2

uint8_t check_call_actions(char *action) {
    // List of supported actions
    char *supported_actions[] = {
        // To Do : Add action names
    };
    
    // Check if the action exists in the list
    for (int i = 0; i < sizeof(supported_actions) / sizeof(supported_actions[0]); i++) {
        if (strcmp(action, supported_actions[i]) == 0) {
            return NOT_SUPPORTED;
        }
    }
    
    // If no match found, return INVALID_MSG
    return INVALID_MSG;
}

void sanitize_json(char *json) {
    char *p = json;
    while (*p) {
        if (*p == ',' && (*(p + 1) == ']' || *(p + 1) == '}')) {
            // Shift left to remove extra comma
            memmove(p, p + 1, strlen(p));
        } else {
            p++;
        }
    }
}

ErrorMessageCodeEnumType validate_json_string(char *msg, char **error_uuid){ 
    // Remove extra commas before closing bracket
    sanitize_json(msg);

    cJSON *json_array = cJSON_Parse(msg);
    if (json_array == NULL) {
        ESP_LOGE(MQTT_TAG,"Invalid JSON format.\n");
        return INVALID_JSON_FORMAT;
    }
    else {
        char *printed_json = cJSON_Print(json_array);
        ESP_LOGI("log","message : %s", printed_json);
        free(printed_json);  // Free memory allocated by cJSON_Print
    }

    // Check if the parsed JSON is an array
    if (!cJSON_IsArray(json_array)) {
        ESP_LOGE(MQTT_TAG,"The JSON object is not an array.\n");
        cJSON_Delete(json_array);
        return JSON_ARRAY_NOT_FOUND; // Return 0 if not an array
    }

    // Count the number of elements in the array
    uint8_t count = cJSON_GetArraySize(json_array);

    // Validate the count
    if (count < 3 || count > 5) {
        ESP_LOGI(MQTT_TAG,"The number of elements is out of the valid range (3 to 5).\n");
        cJSON_Delete(json_array);
        return JSON_ARRAY_ELEMENTS_OUT_OF_RANGE; // Return 0 if count is not in range
    }
    else{
        ESP_LOGI(MQTT_TAG,"The number of elements are %d",count);
    }
    ErrorMessageCodeEnumType result = INVALID_MSG;

    switch(count){
        case CALL_ : {
            ESP_LOGW(MQTT_TAG,"Inside CALL_");
            // Get elements from the JSON array
            cJSON *message_type_id = cJSON_GetArrayItem(json_array, 0);
            cJSON *message_id = cJSON_GetArrayItem(json_array, 1);
            cJSON *action = cJSON_GetArrayItem(json_array, 2);
            cJSON *payload = cJSON_GetArrayItem(json_array, 3);

            // Check if MessageTypeId matches CALL
            if (!cJSON_IsNumber(message_type_id) || message_type_id->valueint != CALL) {
                ESP_LOGE(MQTT_TAG,"The MessageTypeId must be %d for a Request message.\n", CALL);
                cJSON_Delete(json_array);
                return INVALID_MESSAGE_TYPE_ID;
            }

            // Validate MessageId --> UUID (strlen is 36 as per OCPP Specification)
            if (!cJSON_IsString(message_id) || (strlen(message_id->valuestring) > 36)) {
                ESP_LOGE(MQTT_TAG,"The second element must be a string (MessageId) with a maximum length of 36 characters.\n");
                cJSON_Delete(json_array);
                return INVALID_MESSAGE_ID;
            } else {
                *error_uuid = strdup(message_id->valuestring);
            }

            // Validate Action
            if (!cJSON_IsString(action) || (strlen(action->valuestring) == 0)) {
                ESP_LOGE(MQTT_TAG,"The third element must be a non-empty string (Action).\n");
                cJSON_Delete(json_array);
                return INVALID_ACTION;
            }

            // Validate Payload
            if (!cJSON_IsObject(payload)) {
                ESP_LOGE(MQTT_TAG,"The fourth element must be a JSON object (Payload).\n");
                cJSON_Delete(json_array);
                return INVALID_PAYLOAD;
            }

            // Additional logic for CALL can be implemented here based on Action and Payload if needed
            ESP_LOGI(MQTT_TAG,"Valid CALL message received: %s\n", action->valuestring);

            // To Do : call respective functions to validate payload
            if (strcmp(action->valuestring, "InverterConfigurationData") == 0){
                uint8_t config_result = process_configuration_data_request(payload, message_id->valuestring);
                if (config_result != 0) {
                    if (config_result == CHANGE_CONFIGURATION_PAYLOAD_ERROR) {
                        ESP_LOGE(MQTT_TAG, "InverterConfigurationData payload error.");
                        cJSON_Delete(json_array);
                        return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
                    }
                    else if (config_result == CHANGE_CONFIGURATION_RANGE_ERROR) {
                        ESP_LOGE(MQTT_TAG, "InverterConfigurationData range error.");
                        cJSON_Delete(json_array);
                        return CHANGE_CONFIGURATION_RANGE_ERROR;
                    }
                    else {
                        ESP_LOGE(MQTT_TAG, "Unknown InverterConfigurationData error: %d", config_result);
                        cJSON_Delete(json_array);
                        return INVALID_PAYLOAD;
                    }
                }
            }
            else if (strcmp(action->valuestring, "EnergyData") == 0){
                uint8_t energy_result = process_energy_data_request(payload, message_id->valuestring);
                if (energy_result != 0) {
                    return energy_result;
                    // if (energy_result == ENERGY_DATA_PAYLOAD_ERROR) {
                    //     ESP_LOGE(MQTT_TAG, "EnergyData payload error.");
                    //     cJSON_Delete(json_array);
                    //     return ENERGY_DATA_PAYLOAD_ERROR;
                    // }
                    // else if (energy_result == ENERGY_DATA_RANGE_ERROR) {
                    //     ESP_LOGE(MQTT_TAG, "EnergyData range error.");
                    //     cJSON_Delete(json_array);
                    //     return ENERGY_DATA_RANGE_ERROR;
                    // }
                    // else {
                    //     ESP_LOGE(MQTT_TAG, "Unknown EnergyData error: %d", energy_result);
                    //     cJSON_Delete(json_array);
                    //     return INVALID_PAYLOAD;
                    // }
                }
            }
            else {
                ESP_LOGE(MQTT_TAG, "Unsupported action: %s", action->valuestring);
                cJSON_Delete(json_array);
                return INVALID_ACTION;
            }
            result = VALID_MSG;
            break;
        }
        case CALL_RESULT_ : {
            ESP_LOGW(MQTT_TAG,"Inside CALL_RESULT_");
            // Get elements from the JSON array
            cJSON *message_type_id = cJSON_GetArrayItem(json_array, 0);
            cJSON *message_id = cJSON_GetArrayItem(json_array, 1);
            cJSON *payload = cJSON_GetArrayItem(json_array, 2);

            // Check if MessageTypeId matches CALL
            if (!cJSON_IsNumber(message_type_id) || message_type_id->valueint != CALL_RESULT) {
                ESP_LOGE(MQTT_TAG,"The MessageTypeId must be %d for a CALL message.\n", CALL_RESULT);
                cJSON_Delete(json_array);
                return INVALID_MESSAGE_TYPE_ID;
            }

            // Validate MessageId --> UUID
            if (!cJSON_IsString(message_id) || (strlen(message_id->valuestring) > 36)) {
                ESP_LOGE(MQTT_TAG,"The second element must be a string (MessageId) with a maximum length of 36 characters.\n");
                cJSON_Delete(json_array);
                return INVALID_MESSAGE_ID;
            } else {
                *error_uuid = strdup(message_id->valuestring);
            }
            char *action = get_action_from_uuid(message_id->valuestring);
            
            if(action == NULL){
                ESP_LOGE(MQTT_TAG,"No marching Request found for this Response");
                cJSON_Delete(json_array);
                return 0;
            }

            // Validate Payload
            if (!cJSON_IsObject(payload)) {
                ESP_LOGE(MQTT_TAG,"The fourth element must be a JSON object (Payload).\n");
                cJSON_Delete(json_array);
                return INVALID_PAYLOAD;
            }

            if(action){
                free(action);
                action = NULL;
            }
            
            // Delteing entry in req.txt file corresponding to the Response message UUID
            int count = handle_response_message(message_id->valuestring);
            // To do: check if this condition is right
            if(count == -1){
                return INVALID_MSG;
            }
            else{
                file_entries = count;
            }
            // if(count != -1)
                // lcu_config.request_file_entries = count;
            result = VALID_MSG;
            break;
        }
        case CALL_ERROR_ : {
            ESP_LOGW(MQTT_TAG,"Inside CALL_ERROR_");
            // Expected format: [4, "<UniqueId>", "<errorCode>", "<errorDescription>", { <errorDetails> }]
            cJSON *message_type_id = cJSON_GetArrayItem(json_array, 0);
            cJSON *message_id = cJSON_GetArrayItem(json_array, 1);
            cJSON *error_code = cJSON_GetArrayItem(json_array, 2);
            cJSON *error_description = cJSON_GetArrayItem(json_array, 3);
            cJSON *error_details = cJSON_GetArrayItem(json_array, 4);

            // Validate MessageTypeId
            if (!cJSON_IsNumber(message_type_id) || message_type_id->valueint != CALL_ERROR) {
                ESP_LOGE(MQTT_TAG, "The MessageTypeId must be %d for a CALL_ERROR message.\n", CALL_ERROR);
                cJSON_Delete(json_array);
                return INVALID_MESSAGE_TYPE_ID;
            }

            // Validate MessageId
            if (!cJSON_IsString(message_id) || (strlen(message_id->valuestring) > 36)) {
                ESP_LOGE(MQTT_TAG, "The second element must be a string (MessageId) with a maximum length of 36 characters.\n");
                cJSON_Delete(json_array);
                return INVALID_MESSAGE_ID;
            } else {
                *error_uuid = strdup(message_id->valuestring);
            }

            // Validate ErrorCode and Description
            if (!cJSON_IsString(error_code) || !cJSON_IsString(error_description)) {
                ESP_LOGE(MQTT_TAG, "ErrorCode and ErrorDescription must be strings.\n");
                cJSON_Delete(json_array);
                return INVALID_CALL_ERROR_FORMAT;
            }

            char *action;
            action = get_action_from_uuid(message_id->valuestring);
            if(action == NULL){
                // Check in event 
                action = get_action_from_uuid(message_id->valuestring);
            } 
            if(action != NULL)
                ESP_LOGW("ACTION", "Action is %s", action);
            else 
                ESP_LOGW("ACTION", "Action is NULL");
                
            if(action == NULL){
                ESP_LOGE(MQTT_TAG,"No matching Request found for this Response");
                cJSON_Delete(json_array);
                return 0;
            }

            ESP_LOGE(MQTT_TAG, "CALL_ERROR received:\n  UUID: %s\n  Code: %s\n  Description: %s",
                    message_id->valuestring,
                    error_code->valuestring,
                    error_description->valuestring);

            if (cJSON_IsObject(error_details)) {
                char *error_detail_str = cJSON_PrintUnformatted(error_details);
                if (error_detail_str) {
                    ESP_LOGE(MQTT_TAG, "  Details: %s", error_detail_str);
                    free(error_detail_str);
                }
            }

            // Optional: Clear request from tracking file if needed
            int count = handle_response_message(message_id->valuestring);
            if(count == -1){
                return INVALID_MSG;
            }
            else{
                file_entries = count;
            }
            
            result = VALID_MSG;
            break;
        }
        default : 
        {
            return INVALID_MESSAGE_TYPE_ID;
            break;
        }
    }

    // Cleanup and return success
    cJSON_Delete(json_array);
    return result; 
}