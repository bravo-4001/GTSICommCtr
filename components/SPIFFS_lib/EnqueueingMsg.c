#include "main.h"
#include "esp_spiffs.h"
#include "esp_log.h"
#include "string.h"
#include "time.h"

#define LINE_SIZE 1500

// Function to count the number of lines (messages) in the file
size_t count_lines_in_file(const char *file_path) {
    FILE *file = fopen(file_path, "r");
    if (!file) {
        return 0;
    }

    size_t line_count = 0;
    char line[900];
    while (fgets(line, sizeof(line), file) != NULL) {
        line_count++;
    }

    fclose(file);
    return line_count;
}

// Function to compare timestamps in ISO 8601 format (excluding milliseconds)
int compare_timestamps(const char *ts1, const char *ts2) {
    struct tm tm1 = {0}, tm2 = {0};

    // Adjust format to ignore milliseconds and parse correctly
    strptime(ts1, "%Y-%m-%dT%H:%M:%S", &tm1);
    strptime(ts2, "%Y-%m-%dT%H:%M:%S", &tm2);

    time_t time1 = mktime(&tm1);
    time_t time2 = mktime(&tm2);

    return difftime(time1, time2);
}


int remove_oldest_message(const char *file_path) {
    FILE *file = fopen(file_path, "r");
    if (!file) {
        ESP_LOGE(SPIFFS_TAG, "Failed to open file for reading\n");
        return -1; // Indicate failure to open the file
    }
    
    FILE *temp_file = NULL;
    if(strcmp(file_path, REQ_FILE_PATH)==0)
        temp_file = fopen(TEMP_REQ_FILE_PATH, "w");

    if (!temp_file) {
        ESP_LOGE(SPIFFS_TAG, "Failed to open temp file for writing\n");
        fclose(file);
        return -1; // Indicate failure to open the temp file
    }

    char line[LINE_SIZE];
    char oldest_line[LINE_SIZE] = "";
    char oldest_timestamp[30] = "9999-99-99T99:99:99Z";  // Set to a future timestamp
    uint8_t found_oldest = 0;
    

    // First pass to find the oldest message
    while (fgets(line, sizeof(line), file) != NULL) {
        // Trim newline character from the line
        line[strcspn(line, "\n")] = 0;

        // Split the line into message and timestamp
        char *timestamp = strrchr(line, '|');
        if (timestamp) {
            *timestamp = '\0';  // Separate the message from the timestamp
            timestamp++;        // Move to the start of the timestamp

            // Compare and find the oldest message
            ESP_LOGI(SPIFFS_TAG, "Comparing timestamps: %s with %s", timestamp, oldest_timestamp);
            if (compare_timestamps(timestamp, oldest_timestamp) < 0) {
                strcpy(oldest_timestamp, timestamp);
                strcpy(oldest_line, line);  // Store the line with the oldest timestamp
                found_oldest = 1;          // Mark that we found at least one message
                ESP_LOGI(SPIFFS_TAG, "Found the oldest entry");
            }
        } else {
            ESP_LOGW(SPIFFS_TAG, "Line does not contain a timestamp: %s", line);
        }
    }

    char oldest_entry[LINE_SIZE];
    strcpy(oldest_entry, oldest_line);
    strcat(oldest_entry, "|");
    strcat(oldest_entry, oldest_timestamp);

    ESP_LOGI("Oldest Entry to be deleted ", "%s", oldest_entry);

    // Reset the file pointer to the beginning
    rewind(file);

    int entry_count = 0; // Counter for the number of entries

    // Write all entries except the oldest to the temp file
    while (fgets(line, sizeof(line), file) != NULL) {
        // Trim newline character from the line
        line[strcspn(line, "\n")] = 0;

        // Skip the oldest message -> Not Configuration Data message
        if (strcmp(line, oldest_entry) != 0 || strstr(oldest_entry, "InverterConfigurationData") != NULL) {
            // if(strstr(oldest_entry, "InverterConfigurationData") != NULL){
            //     ESP_LOGW(SPIFFS_TAG, "Oldest entry is InverterConfigurationData so skipping removal of oldest entry");
            // }

            fputs(line, temp_file);
            fputs("\n", temp_file);  // Re-append newline
            entry_count++;          // Increment the entry counter

            ESP_LOGI("LogFile", "Written to temp file: %s", line);
        } else {
            ESP_LOGI("LogFile", "Skipping oldest message: %s", line);
        }
    }

    fclose(file);
    fclose(temp_file);

    // Replace the original file with the temp file
    remove(file_path);

    rename(TEMP_REQ_FILE_PATH, file_path);

    if (found_oldest) {
        ESP_LOGI(SPIFFS_TAG, "Removed oldest message: %s|%s\n", oldest_line, oldest_timestamp);
    } else {
        ESP_LOGE(SPIFFS_TAG, "No messages found to remove.\n");
    }

    return entry_count; // Return the number of remaining entries
}

// Function to store a new request message
bool store_message(const char *request_message, const char *file_path) {


    // Check if the file has reached the maximum number of messages
    size_t message_count = 0;
    size_t limit = 0;
    
    if(strcmp(file_path,REQ_FILE_PATH)==0){
        limit = MAX_REQUEST_MESSAGES;
        message_count = file_entries;
    }
    if (message_count >= limit) {
        ESP_LOGE(SPIFFS_TAG, "Max messages limit reached, removing oldest message...\n");
        int count = remove_oldest_message(file_path);
        if(file_entries >= MAX_REQUEST_MESSAGES) {
            ESP_LOGE(SPIFFS_TAG, "Max messages limit reached even after removing oldest message...\n");
            return false;
        }
        if(count != -1)
        {
            // if(strcmp(file_path,REQ_FILE_PATH)==0)
                // file_entries = count;
                // lcu_config.request_file_entries = count;

            message_count = count;
        }
    }

    // Get the current timestamp
    char timestamp[64];
    char *time_str = read_esp32_time();
    if (time_str != NULL) {
        strncpy(timestamp, time_str, sizeof(timestamp) - 1);
        timestamp[sizeof(timestamp) - 1] = '\0'; // Ensure null-termination
        // ESP_LOGI("TIME", "Current Time: %s", timestamp);
        free(time_str); // Free the allocated memory
    } else {
        ESP_LOGE("TIME", "Failed to allocate memory for timestamp");
        return false;
    }

    // Open the file in append mode
    FILE *file = fopen(file_path, "a");
    if (!file) {
        ESP_LOGE(SPIFFS_TAG, "Failed to open file for writing\n");
        return false;
    }

    // Write the request message and timestamp to the file
    fprintf(file, "%s|%s\n", request_message, timestamp);
    // if(strcmp(file_path,REQ_FILE_PATH)==0)
        // file_entries++;
        // lcu_config.request_file_entries++;
    fclose(file);
    ESP_LOGI(SPIFFS_TAG, "Stored message : %s \nTimestamp: %s\n in file %s\n", request_message, timestamp, file_path);

    return true;
}