#include "main.h"
#include "esp_spiffs.h"
#include "esp_log.h"
#include "string.h"

// Function to print the contents of a file entry by entry
void print_file_entries(const char* file_path) {
    FILE *file = fopen(file_path, "r");
    if (!file) {
        ESP_LOGE(SPIFFS_TAG, "Failed to open file: %s", file_path);
        return;
    }

    char buffer[MSG_BUFFER];  // Buffer to store each line from the file
    int entry_number = 1;

    ESP_LOGI("log", "Printing file entries from: %s", file_path);
    while (fgets(buffer, sizeof(buffer), file) != NULL) {
        // Trim newline character from the buffer
        buffer[strcspn(buffer, "\n")] = '\0';
        ESP_LOGI("log", "Entry %d: %s", entry_number++, buffer);
    }

    fclose(file);  // Close the file after reading
}

void erase_spiffs() {
    esp_err_t ret = esp_spiffs_format(NULL); // Format the default SPIFFS partition
    if (ret == ESP_OK) {
        ESP_LOGI(SPIFFS_TAG, "SPIFFS formatted successfully.");
    } else {
        ESP_LOGE(SPIFFS_TAG, "Failed to format SPIFFS: %s", esp_err_to_name(ret));
    }
}

char* get_queued_request_messages() {
    char *message = malloc(TOTAL_LINE);  // Allocate memory for the message
    if (message == NULL) {
        ESP_LOGE(SPIFFS_TAG, "Failed to allocate memory for message");
        return NULL;  // Return NULL if memory allocation fails
    }

    // Attempt to take the SPIFFSMutex
    FILE *file = fopen(REQ_FILE_PATH, "r");
    if (!file) {
        ESP_LOGE(SPIFFS_TAG, "No request file found");
        free(message);  // Free the allocated memory
        return NULL;    // Return NULL if the file cannot be opened
    }

    // Attempt to read the first line (message|timestamp) from the file
    if (fgets(message, TOTAL_LINE, file) == NULL) {
        fclose(file);  // Close the file before retrying
        // ESP_LOGE(SPIFFS_TAG, "No entries in request file");
        free(message);  // Free the allocated memory
        return NULL;  // Return NULL if reading fails
    }

    fclose(file);

    // Newly added code 
    // Trim trailing newline characters if present
    size_t len = strlen(message);
    if (len > 0 && message[len - 1] == '\n') {
        message[len - 1] = '\0';
    }
    
    // Split the message on the '|' character to extract only the message
    char *separator = strchr(message, '|');  // Find the pipe character
    if (separator != NULL) {
        *separator = '\0';  // Replace the pipe with a null terminator to truncate the string
    }

    // Successfully read and truncated the message
    // ESP_LOGI(SPIFFS_TAG, "Read message: %s", message);

    return message;  // Return the read message
}

char *extract_action_from_json_response(const char *json_response) {
    cJSON *json = cJSON_Parse(json_response);
    if (!json) {
        ESP_LOGE(SPIFFS_TAG, "Invalid JSON format in response\n");
        return NULL;
    }

    // Extract the UUID, assuming it's the second element in the array
    cJSON *action_item = cJSON_GetArrayItem(json, 2);
    char *action = NULL;

    if (action_item && action_item->valuestring) {
        action = strdup(action_item->valuestring); // Duplicate the string
        if (!action) {
            ESP_LOGE(SPIFFS_TAG, "Memory allocation failed for Action\n");
        }
    } else {
        ESP_LOGE(SPIFFS_TAG, "Action not found in response\n");
    }

    cJSON_Delete(json); // Clean up JSON object
    return action; // Return the duplicated string (or NULL on failure)
}

char* get_action_from_uuid(const char *uuid) {
    FILE *file = fopen(REQ_FILE_PATH, "r");
    if (!file) {
        ESP_LOGE(SPIFFS_TAG, "Failed to open file for reading\n");
        return NULL;
    }

    char line[TOTAL_LINE];
    int found_match = 0;
    char *action = NULL;

    // Read through the file line-by-line
    while (fgets(line, sizeof(line), file) != NULL) {
        // Trim newline character from the line
        line[strcspn(line, "\n")] = 0;

        // Find the '|' character
        char *separator = strchr(line, '|');
        if (separator) {
            char message[TOTAL_LINE];
            size_t message_length = separator - line;
            strncpy(message, line, message_length);
            message[message_length] = '\0'; 

            char *request_uuid = extract_uuid_from_json_response(message);

            if (request_uuid) {
                if (strcmp(request_uuid, uuid) == 0) {
                    found_match = 1;
                    ESP_LOGI(SPIFFS_TAG, "Found matching request entry for UUID: %s, getting action name", uuid);
                    action = extract_action_from_json_response(message);
                    free(request_uuid);
                    break;
                }
                free(request_uuid);
            }
        }
    }

    fclose(file);

    if (found_match) {
        ESP_LOGI(SPIFFS_TAG, "Action is %s matching request entry with UUID: %s", action,uuid);
    }else{
        ESP_LOGE(SPIFFS_TAG, "No matching request entry found for UUID: %s", uuid);
    }
    return action;
}

// Initialize SPIFFS
void init_spiffs() {
    esp_vfs_spiffs_conf_t conf = {
        .base_path = "/spiffs",
        .partition_label = "spiffs",
        .max_files = 8,
        .format_if_mount_failed = true
    };

    esp_err_t ret = esp_vfs_spiffs_register(&conf);
    if (ret != ESP_OK) {
        ESP_LOGE(SPIFFS_TAG, "Failed to mount SPIFFS (%s)", esp_err_to_name(ret));
    } else {
        ESP_LOGI(SPIFFS_TAG, "SPIFFS mounted successfully");
    }
}

