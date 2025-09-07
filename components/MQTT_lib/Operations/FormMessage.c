#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../../main/main.h"
#include "FormMessage.h"
#include <cJSON.h>
#include <stdlib.h>
#include <time.h>
#include <sys/time.h> // Required for gettimeofday
#include "esp_log.h"
#include "../../components/MQTT_lib/Operations/ValidateMessage.h"
#include "mqtt_client.h"
#include "../components/MQTT_lib/MQTT/MQTT.h"

// Function to seed only once with millisecond precision
void seedOnce() {
    static int seeded = 0;
    if (!seeded) {
        struct timeval tv;
        gettimeofday(&tv, NULL);
        // Combine seconds and microseconds for a more precise seed
        srand((unsigned int)(tv.tv_sec ^ tv.tv_usec));
        seeded = 1;
    }
}

void generateUUID(char *uuid) {
    seedOnce();  // Call seed function to ensure it seeds only once

    const char *chars = "0123456789abcdef";

    // Fill in the uuid string
    for (int i = 0; i < 36; i++) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            uuid[i] = '-';  // Hyphen separators
        } else if (i == 14) {
            uuid[i] = '4';  // Version 4
        } else if (i == 19) {
            uuid[i] = "89ab"[rand() % 4];  // Variant (8, 9, A, or B)
        } else {
            uuid[i] = chars[rand() % 16];  // Random hex digit
        }
    }

    // Null-terminate the string
    uuid[36] = '\0';
}

char* create_json_call_string(const char *action, cJSON *payload) {
    // Create a new JSON array
    cJSON *jsonArray = cJSON_CreateArray();
    if (!jsonArray) {
        return NULL;  // Memory allocation failed
    }

    // Add the message type ID as an array element
    cJSON_AddItemToArray(jsonArray, cJSON_CreateNumber(2));

    // Add the message ID as an array element
    char uuid[37];
    generateUUID(uuid);
    cJSON_AddItemToArray(jsonArray, cJSON_CreateString(uuid)); // Here, you can implement your message ID logic

    // Add the action as an array element
    cJSON_AddItemToArray(jsonArray, cJSON_CreateString(action));

    // Add the payload string directly as an array element

    cJSON_AddItemToArray(jsonArray, payload); // Add the parsed payload as an element

    // Convert the JSON array to a string
    char *jsonString = cJSON_PrintUnformatted(jsonArray);
    cJSON_Delete(jsonArray);  // Cleanup the JSON array after printing
    
    // TickType_t start_time, end_time;
    // uint32_t time_taken_ms;

    // // Capture the start time
    // start_time = xTaskGetTickCount();

    // Call the function to measure
    if(store_message(jsonString, REQ_FILE_PATH)){
        file_entries++;
        ESP_LOGW(MQTT_TAG, "File entries after store message %d",file_entries);
    }
    
    print_file_entries(REQ_FILE_PATH);

    // Publish the response here
    // esp_mqtt_client_publish(mqtt_client, mqtt_pub_topic, jsonString, strlen(jsonString), 1, 0);
    // ESP_LOGI(MQTT_TAG, "Published InverterPeriodic response to %s", MQTT_PUB_TOPIC);

    // // Capture the end time
    // end_time = xTaskGetTickCount();

    // // Calculate time taken in milliseconds
    // time_taken_ms = (end_time - start_time) * portTICK_PERIOD_MS;

    // // Print the time taken
    // ESP_LOGI("TIMER", "store_request_message() took %lu ms", (unsigned long)time_taken_ms);

    // if (jsonString != NULL) {
    //     ESP_LOGI(SPIFFS_TAG, "Processing message: %s", jsonString);
    // }

    return jsonString;
}

char* create_json_call_result_string(const char * messageId, cJSON *payload) {
    // Create a new JSON array
    cJSON *jsonArray = cJSON_CreateArray();
    if (!jsonArray) {
        return NULL;  // Memory allocation failed
    }

    // Add the message type ID as an array element
    cJSON_AddItemToArray(jsonArray, cJSON_CreateNumber(3));

    // Add the message type ID as an array element
    cJSON_AddItemToArray(jsonArray, cJSON_CreateString(messageId));

    // Add the payload string directly as an array element
    // cJSON *payloadItem = cJSON_Parse(payload);
    if (payload) {
        cJSON_AddItemToArray(jsonArray, payload); // Add the parsed payload as an element
    } else {
        cJSON_Delete(jsonArray);  // Cleanup if payload parsing fails
        return NULL;
    }

    // Convert the JSON array to a string
    char *jsonString = cJSON_PrintUnformatted(jsonArray);
    cJSON_Delete(jsonArray);  // Cleanup the JSON array after printing
    
    // store_message(jsonString, REQ_FILE_PATH);
    // print_file_entries(REQ_FILE_PATH);

    return jsonString;         // Return the JSON string
}
const char* get_error(ErrorMessageCodeEnumType error_code) {
    switch (error_code) {
        case JSON_ARRAY_NOT_FOUND:
            return "ProtocolError";
        case INVALID_JSON_FORMAT:
            return "FormationViolation";
        case JSON_ARRAY_ELEMENTS_OUT_OF_RANGE:
            return "FormationViolation";
        case INVALID_MESSAGE_TYPE_ID:
            return "ProtocolError";
        case INVALID_CALL_ERROR_FORMAT:
            return "FormationViolation";
        case INVALID_MESSAGE_ID:
            return "ProtocolError";
        case INVALID_ACTION:
            return "NotImplemented";
        case INVALID_PAYLOAD:
            return "FormationViolation";
        case NOT_SUPPORTED:
            return "NotSupported";
        case CHANGE_CONFIGURATION_PAYLOAD_ERROR:
            return "FormationViolation";
        case CHANGE_CONFIGURATION_RANGE_ERROR:
            return "PropertyConstraintViolation";
        case ENERGY_DATA_PAYLOAD_ERROR:
            return "FormationViolation";
        case ENERGY_DATA_RANGE_ERROR:
            return "PropertyConstraintViolation";
        case FAILED_TO_ALLOCATE_MEMORY:
            return "InternalError";
        case FAILED_TO_FETCH_ENERGY:
            return "InternalError";
        case INVALID_DATA_REQUESTED:
            return "PropertyConstraintViolation";
        case INVALID_YEAR_DATA_REQUESTED:
            return "PropertyConstraintViolation";
        case INVALID_MONTH_DATA_REQUESTED:
            return "PropertyConstraintViolation";
        case INVALID_DATE_DATA_REQUESTED:
            return "PropertyConstraintViolation";
        case INVALID_MSG:
            return "GenericError";
        case VALID_MSG:
            return "NoError";  // Optional – depends on your use case
        default:
            return "GenericError";
    }
}

void send_json_call_error(const char *messageId, ErrorMessageCodeEnumType error_code) {
    // Create a new JSON array
    cJSON *jsonArray = cJSON_CreateArray();
    if (!jsonArray) {
        return;  // Memory allocation failed
    }

    // Add the message type ID as an array element
    cJSON_AddItemToArray(jsonArray, cJSON_CreateNumber(4));

    // Add the message type ID as an array element
    cJSON_AddItemToArray(jsonArray, cJSON_CreateString(messageId));

    // Add the error code as an array element
    cJSON_AddItemToArray(jsonArray, cJSON_CreateString(get_error(error_code)));

    // Add the error code description empty as an array element
    cJSON_AddItemToArray(jsonArray, cJSON_CreateString(""));

    // Add the ErrorDetails empty object as an array element
    cJSON_AddItemToArray(jsonArray, cJSON_CreateObject());

    // Convert the JSON array to a string
    char *jsonString = cJSON_PrintUnformatted(jsonArray);
    if (jsonString) {
        // Publish error response here
        esp_mqtt_client_publish(mqtt_client, mqtt_pub_topic, jsonString, strlen(jsonString), 1, 0);
        ESP_LOGI(MQTT_TAG, "Published Error response to %s", mqtt_pub_topic);

        free(jsonString);
        jsonString = NULL;
    }
    cJSON_Delete(jsonArray);  // Cleanup the JSON array after printing
}