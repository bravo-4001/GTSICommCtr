#include <string.h>
#include <stdio.h>
#include "esp_log.h"
#include "cJSON.h" 
#include "main.h"

bool delete_request_message(const char *msg) {
    FILE *file = fopen(REQ_FILE_PATH, "r");
    if (!file) {
        ESP_LOGE(SPIFFS_TAG, "Failed to open file for reading\n");
        return false;  // Indicate error
    }

    FILE *temp_file = fopen(TEMP_REQ_FILE_PATH, "w");
    if (!temp_file) {
        ESP_LOGE(SPIFFS_TAG, "Failed to open temp file for writing\n");
        fclose(file);
        return false;  // Indicate error
    }

    char line[DEQUE_MSG_BUFFER];
    int found_match = 0;
    int entry_count = 0;  // Initialize the entry count

    // Read through the file line-by-line
    while (fgets(line, sizeof(line), file) != NULL) {
        // Trim newline character from the line
        line[strcspn(line, "\n")] = 0;

        // ESP_LOGI(SPIFFS_TAG, "Line extracted from text file: %s", line);

        // Increment entry count for each line
        entry_count++;

        if (msg && strstr(line, msg) != NULL) {
            found_match = 1;
            ESP_LOGI(SPIFFS_TAG, "Found matching request entry: %s, removing entry.", line);
            entry_count--;  // Decrement count since this entry is being removed
            continue;  // Skip writing this line to temp file to delete it
        }

        // Write the line to the temp file if no match
        fputs(line, temp_file);
        fputs("\n", temp_file);
    }

    fclose(file);
    fclose(temp_file);

    // Replace the original file with the temp file
    remove(REQ_FILE_PATH);
    rename(TEMP_REQ_FILE_PATH, REQ_FILE_PATH);

    if (found_match) {
        ESP_LOGI(SPIFFS_TAG, "Deleted matching request entry with UUID: %s", msg);
        ESP_LOGW(SPIFFS_TAG, "File Entries: %d", entry_count);
        return true;
        // file_entries = entry_count;
        // lcu_config.request_file_entries = entry_count;
    } else {
        ESP_LOGE(SPIFFS_TAG, "No matching request entry found for UUID: %s", msg);
        ESP_LOGW(SPIFFS_TAG, "File Entries: %d", entry_count);

        return false;
    }


}

void delete_entry(const char *msg){
    char *request_uuid = extract_uuid_from_json_response(msg);
    if (request_uuid) {
        int count = handle_response_message(request_uuid);
        // if(count != -1){
        //     file_entries = count;
        //     // lcu_config.request_file_entries = count;
        // }
        if(request_uuid){
            free(request_uuid);
            request_uuid = NULL;
        }
    }
}

char *extract_uuid_from_json_response(const char *json_response) {
    cJSON *json = cJSON_Parse(json_response);
    if (!json) {
        ESP_LOGE(SPIFFS_TAG, "Invalid JSON format in response\n");
        return NULL;
    }

    // Extract the UUID, assuming it's the second element in the array
    cJSON *uuid_item = cJSON_GetArrayItem(json, 1);
    char *request_uuid = NULL;

    if (uuid_item && uuid_item->valuestring) {
        request_uuid = strdup(uuid_item->valuestring); // Duplicate the string
        if (!request_uuid) {
            ESP_LOGE(SPIFFS_TAG, "Memory allocation failed for UUID\n");
        }
    } else {
        ESP_LOGE(SPIFFS_TAG, "UUID not found in response\n");
    }

    cJSON_Delete(json); // Clean up JSON object
    return request_uuid; // Return the duplicated string (or NULL on failure)
}

int handle_response_message(const char *response_uuid) {
    int entry_count = 0;  // Initialize the entry count

    FILE *file = fopen(REQ_FILE_PATH, "r");
    if (!file) {
        ESP_LOGE(SPIFFS_TAG, "Failed to open file for reading\n");
        return -1;  // Indicate error
    }

    FILE *temp_file = fopen(TEMP_REQ_FILE_PATH, "w");
    if (!temp_file) {
        ESP_LOGE(SPIFFS_TAG, "Failed to open temp file for writing\n");
        fclose(file);
        return -1;  // Indicate error
    }

    char line[DEQUE_MSG_BUFFER];
    int found_match = 0;

    // Read through the file line-by-line
    while (fgets(line, sizeof(line), file) != NULL) {
        // Trim newline character from the line
        line[strcspn(line, "\n")] = 0;

        // ESP_LOGI(SPIFFS_TAG, "Line extracted from text file: %s", line);

        // Increment entry count for each line
        entry_count++;

        // Find the '|' character
        char *separator = strchr(line, '|');
        if (separator) {
            char message[DEQUE_MSG_BUFFER - 100];
            size_t message_length = separator - line;
            strncpy(message, line, message_length);
            message[message_length] = '\0'; 
            // Print the message
            // ESP_LOGI(SPIFFS_TAG, "Message in text file: %s", message);

            char *request_uuid = extract_uuid_from_json_response(message);
            if (request_uuid != NULL) {
                // Ensure the string is null-terminated
                size_t uuid_len = strlen(request_uuid);
                request_uuid[uuid_len] = '\0'; // Add null terminator
                ESP_LOGI(SPIFFS_TAG, "Request UUID: %s", request_uuid);
            } else {
                ESP_LOGE(SPIFFS_TAG, "Request UUID is NULL");
            }

            if (request_uuid) {
                if (strcmp(request_uuid, response_uuid) == 0) {
                    found_match = 1;
                    ESP_LOGI(SPIFFS_TAG, "Found matching request entry for UUID: %s, removing entry.", response_uuid);
                    free(request_uuid);
                    entry_count--;  // Decrement count since this entry is being removed
                    continue;  // Skip writing this line to temp file to delete it
                }

                free(request_uuid);
                request_uuid = NULL;
            }
        }

        // Write the line to the temp file if no match
        fputs(line, temp_file);
        fputs("\n", temp_file);
    }

    fclose(file);
    fclose(temp_file);

    // Replace the original file with the temp file
    remove(REQ_FILE_PATH);
    rename(TEMP_REQ_FILE_PATH, REQ_FILE_PATH);

    if (found_match) {
        ESP_LOGI(SPIFFS_TAG, "Deleted matching request entry with UUID: %s", response_uuid);
        ESP_LOGW(SPIFFS_TAG, "File Entries: %d", entry_count);
    } else {
        ESP_LOGE(SPIFFS_TAG, "No matching request entry found for UUID: %s", response_uuid);
        ESP_LOGW(SPIFFS_TAG, "File Entries: %d", entry_count);
    }

    return entry_count;  // Return the total number of entries
}
