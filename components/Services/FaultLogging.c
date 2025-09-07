#include "esp_timer.h"  // Include for esp_timer_get_time()
#include "main.h"  // Include for save_data_to_NVS function prototype
#include "nvs_flash.h"  // Include for NVS functions
#include "esp_log.h"  // Include for logging
#include <sys/stat.h> // for stat()
#include "esp_spiffs.h"
#include "string.h"
/**
 * @brief Count the number of fault entries stored in the fault log file.
 *
 * This function opens the fault log file (defined by `FAULT_LOG_PATH`),
 * reads it line by line, and returns the total number of lines (i.e., fault entries).
 * Each line is assumed to represent a single logged fault.
 *
 * @return int Number of fault entries found in the file.
 *         Returns 0 if the file does not exist or cannot be opened.
 */
int count_fault_entries() {
    FILE *file = fopen(FAULT_LOG_PATH, "r");
    if (!file) return 0;

    int count = 0;
    char line[128];
    while (fgets(line, sizeof(line), file)) {
        count++;
    }

    fclose(file);
    ESP_LOGI(SPIFFS_TAG, "Fault File entries: %d", count);
    return count;
}

/**
 * @brief Remove the oldest fault entry from the fault log file.
 *
 * This function removes the first line (oldest entry) from the fault log file
 * located at `FAULT_LOG_PATH`. It does so by copying all lines except the first
 * into a temporary file, then replacing the original file with the temporary one.
 *
 * This is typically called when the maximum number of stored fault entries is reached,
 * in order to make space for a new fault.
 *
 * @note The function uses a temporary file defined by `TEMP_FAULT_LOG_PATH`.
 *       If either file fails to open, the operation is aborted and an error is logged.
 */
void remove_oldest_fault_entry() {
    FILE *file = fopen(FAULT_LOG_PATH, "r");
    FILE *temp = fopen(TEMP_FAULT_LOG_PATH, "w");

    if (!file || !temp) {
        ESP_LOGE(SPIFFS_TAG, "Failed to open files for removing oldest entry");
        if (file) fclose(file);
        if (temp) fclose(temp);
        return;
    }

    char line[128];
    bool first = true;
    while (fgets(line, sizeof(line), file)) {
        if (first) {
            first = false; // skip first (oldest)
            continue;
        }
        fputs(line, temp);
    }

    fclose(file);
    fclose(temp);
    remove(FAULT_LOG_PATH);
    rename(TEMP_FAULT_LOG_PATH, FAULT_LOG_PATH);
}

/**
 * @brief Logs a new inverter fault entry to the fault log file with a placeholder clearedAt value.
 *
 * This function appends a new fault record to the log stored in SPIFFS. If the number of stored
 * faults exceeds the defined maximum (`MAX_FAULT_ENTRIES`), it first removes the oldest entry.
 * The `clearedAt` field is initially set to the placeholder "Ongoing".
 *
 * @param[in] fault Pointer to the inverterFaultStruct containing faultCode and occurredAt.
 *
 * @note The `clearedAt` field is hardcoded to "Ongoing" and can be updated later.
 */
void log_new_fault(inverterFaultStruct *fault) {
    if (count_fault_entries() >= MAX_FAULT_ENTRIES) {
        ESP_LOGW(SPIFFS_TAG, "Max fault entries reached. Removing oldest.");
        remove_oldest_fault_entry();
    }

    FILE *file = fopen(FAULT_LOG_PATH, "a");
    if (!file) {
        ESP_LOGE(SPIFFS_TAG, "Failed to open fault log file");
        return;
    }

    fprintf(file, "%u,%s,Ongoing\n", fault->faultCode, fault->occurredAt);
    fclose(file);
    ESP_LOGI(SPIFFS_TAG, "New fault logged with placeholder 'Ongoing'.");
}

/**
 * @brief Updates the clearedAt field of the latest fault entry in the fault log.
 *
 * This function reads all the fault entries from the fault log stored in SPIFFS,
 * modifies the `clearedAt` field of the last entry with the provided value,
 * and rewrites the entire log back to the file. Other entries are left unchanged.
 *
 * @param[in] new_clearedAt A string to replace the clearedAt field of the latest entry.
 *
 * @note Assumes that the log file exists and follows the format: faultCode,occurredAt,clearedAt.
 *       Does not update faultCode or occurredAt fields.
 */
void update_cleared_at_of_latest_fault(const char *new_clearedAt) {
    FILE *file = fopen(FAULT_LOG_PATH, "r");
    if (!file) {
        ESP_LOGE(SPIFFS_TAG, "Failed to open fault log for reading");
        return;
    }

    char lines[MAX_FAULT_ENTRIES][128];
    int count = 0;

    while (fgets(lines[count], sizeof(lines[0]), file)) {
        count++;
        if (count >= MAX_FAULT_ENTRIES) break;
    }

    fclose(file);

    if (count == 0) {
        ESP_LOGW(SPIFFS_TAG, "Fault log is empty");
        return;
    }

    // Parse the latest entry
    char faultCode[8] = "0";
    char occurredAt[25] = "Unknown";
    char clearedAt[32] = "Unknown";

    char temp_line[128];
    strncpy(temp_line, lines[count - 1], sizeof(temp_line));
    temp_line[strcspn(temp_line, "\n")] = '\0';  // Remove newline

    char *token = strtok(temp_line, ","); // faultCode
    if (token) strncpy(faultCode, token, sizeof(faultCode));

    token = strtok(NULL, ","); // occurredAt
    if (token) strncpy(occurredAt, token, sizeof(occurredAt));

    token = strtok(NULL, ","); // clearedAt
    if (token) strncpy(clearedAt, token, sizeof(clearedAt));

    if (strcmp(clearedAt, "Ongoing") != 0) {
        ESP_LOGW(SPIFFS_TAG, "Latest fault's clearedAt is not 'Ongoing'. No update performed.");
        return;
    }

    // Replace the clearedAt field
    snprintf(lines[count - 1], sizeof(lines[0]), "%s,%s,%s\n", faultCode, occurredAt, new_clearedAt);

    // Rewrite the file with updated content
    file = fopen(FAULT_LOG_PATH, "w");
    if (!file) {
        ESP_LOGE(SPIFFS_TAG, "Failed to open fault log for writing");
        return;
    }

    for (int i = 0; i < count; i++) {
        fputs(lines[i], file);
    }

    fclose(file);
    ESP_LOGI(SPIFFS_TAG, "ClearedAt updated for latest fault: %s", new_clearedAt);
}

/**
 * @brief Updates the 'clearedAt' field of a specific fault entry whose clearedAt is "Power Outage".
 *
 * This function searches the fault log file for the most recent (last matched) entry that matches
 * the given fault's `faultCode` and `occurredAt` fields, and also has a `clearedAt` value of "Power Outage".
 * Once found, it replaces the `clearedAt` field with the updated value provided in the `fault` structure.
 * The updated log is then written back to the file.
 *
 * @param[in] fault Pointer to the inverterFaultStruct containing the identifying fields (`faultCode` and `occurredAt`)
 *                  and the new `clearedAt` value to be updated.
 *
 * @note This function only updates the most recent matching entry (if multiple exist).
 * @note The fault log file is expected to have each line in the format: faultCode,occurredAt,clearedAt\n
 * @note If no match is found, the log remains unchanged.
 */
void update_fault_cleared_time_latest(const inverterFaultStruct *fault) {
    FILE *file = fopen(FAULT_LOG_PATH, "r");
    if (!file) {
        ESP_LOGE(SPIFFS_TAG, "Failed to open fault log for reading");
        return;
    }

    char lines[MAX_FAULT_ENTRIES][128];  // Store all lines
    int count = 0;
    int target_index = -1;

    while (fgets(lines[count], sizeof(lines[0]), file)) {
        // Copy to keep original line safe
        char temp_line[128];
        strncpy(temp_line, lines[count], sizeof(temp_line));
        temp_line[strcspn(temp_line, "\n")] = '\0';

        char *token = strtok(temp_line, ",");  // faultCode
        if (!token) continue;

        uint8_t code = (uint8_t)atoi(token);

        token = strtok(NULL, ",");  // occurredAt
        if (!token) continue;
        char occurredAt[25];
        strncpy(occurredAt, token, sizeof(occurredAt));

        token = strtok(NULL, ",");  // clearedAt
        if (!token) continue;

        if (code == fault->faultCode &&
            strcmp(occurredAt, fault->occurredAt) == 0 &&
            strcmp(token, "Ongoing") == 0) {
            target_index = count;
        }

        count++;
        if (count >= MAX_FAULT_ENTRIES) break;
    }

    fclose(file);

    if (target_index == -1) {
        ESP_LOGW(SPIFFS_TAG, "No matching fault entry found with 'Ongoing'");
        return;
    }

    // Replace clearedAt in the target line
    snprintf(lines[target_index], sizeof(lines[0]),
             "%u,%s,%s\n",
             fault->faultCode,
             fault->occurredAt,
             fault->clearedAt);

    // Write back updated file
    file = fopen(FAULT_LOG_PATH, "w");
    if (!file) {
        ESP_LOGE(SPIFFS_TAG, "Failed to open fault log for writing");
        return;
    }

    for (int i = 0; i < count; i++) {
        fputs(lines[i], file);
    }

    fclose(file);
    ESP_LOGI(SPIFFS_TAG, "Updated latest matching fault entry's clearedAt time.");
}


/**
 * @brief Log a new fault entry to the fault log file.
 *
 * This function appends a new fault entry to the log file specified by `FAULT_LOG_PATH`.
 * If the number of existing fault entries has reached `MAX_FAULT_ENTRIES`, the oldest
 * entry is removed before appending the new one.
 *
 * Each fault entry is written as a CSV line with the following format:
 *     faultCode,occurredAt,clearedAt
 *
 * @param fault Pointer to an `inverterFaultStruct` containing fault details.
 *
 * @note This function assumes the fault log file uses newline-delimited entries.
 *       It uses `count_fault_entries()` to determine if space needs to be freed.
 */
void log_fault(inverterFaultStruct *fault) {
    // if (count_fault_entries() >= MAX_FAULT_ENTRIES) {
    if(fault_entries >= MAX_FAULT_ENTRIES) {
        ESP_LOGW(SPIFFS_TAG, "Max fault entries reached. Removing oldest.");
        remove_oldest_fault_entry();
    }

    FILE *file = fopen(FAULT_LOG_PATH, "a");
    if (!file) {
        ESP_LOGE(SPIFFS_TAG, "Failed to open fault log file");
        return;
    }

    fprintf(file, "%u,%s,%s\n",
            fault->faultCode,
            fault->occurredAt,
            fault->clearedAt);

    fclose(file);
    ESP_LOGI(SPIFFS_TAG, "Fault logged successfully.");
}

/**
 * @brief Read all logged fault entries from the fault log file.
 *
 * This function opens the file at `FAULT_LOG_PATH`, reads all lines (each representing
 * one fault), parses them into `inverterFaultStruct` entries, and returns a pointer
 * to a dynamically allocated array of these entries.
 *
 * The expected file format for each line is:
 *     faultCode,occurredAt,clearedAt
 *
 * Example line:
 *     12,2025-07-10T11:00:00Z,2025-07-10T11:05:00Z
 *
 * @param[out] count_out Pointer to an integer where the number of fault entries read will be stored.
 *
 * @return Pointer to a dynamically allocated array of `inverterFaultStruct`.
 *         Returns `NULL` if the file does not exist, is empty, or memory allocation fails.
 *
 * @note Caller is responsible for freeing the returned array.
 * @note The field `faultStatus` is set to 0 in each returned struct since it's not stored in the file.
 */
inverterFaultStruct* read_all_faults_from_file(int *count_out) {
    FILE *file = fopen(FAULT_LOG_PATH, "r");
    if (!file) {
        ESP_LOGE(SPIFFS_TAG, "Could not open fault log file for reading");
        *count_out = 0;
        return NULL;
    }

    char line[128];
    int count = 0;

    // First pass: count lines
    while (fgets(line, sizeof(line), file)) {
        count++;
    }

    if (count == 0) {
        fclose(file);
        *count_out = 0;
        return NULL;
    }

    inverterFaultStruct *faults = malloc(sizeof(inverterFaultStruct) * count);
    if (!faults) {
        ESP_LOGE(SPIFFS_TAG, "Memory allocation failed");
        fclose(file);
        *count_out = 0;
        return NULL;
    }

    rewind(file);

    int i = 0;
    while (fgets(line, sizeof(line), file) && i < count) {
        line[strcspn(line, "\n")] = '\0'; // trim newline

        char *token = strtok(line, ",");
        if (!token) continue;
        faults[i].faultCode = (uint8_t)atoi(token);

        token = strtok(NULL, ",");
        if (!token) continue;
        strncpy(faults[i].occurredAt, token, sizeof(faults[i].occurredAt));
        faults[i].occurredAt[sizeof(faults[i].occurredAt) - 1] = '\0';

        token = strtok(NULL, ",");
        if (!token) continue;
        strncpy(faults[i].clearedAt, token, sizeof(faults[i].clearedAt));
        faults[i].clearedAt[sizeof(faults[i].clearedAt) - 1] = '\0';

        faults[i].faultStatus = 0;  // or leave as-is if not needed

        i++;
    }

    fclose(file);
    *count_out = i;
    return faults;
}

/**
 * @brief Deletes all stored faults from the fault log file.
 *
 * This function removes the existing fault log file and recreates an empty one,
 * effectively clearing all saved fault entries.
 *
 * @note Make sure SPIFFS is mounted before calling this function.
 */
void clear_all_faults() {
    if (remove(FAULT_LOG_PATH) == 0) {
        ESP_LOGI(SPIFFS_TAG, "All faults cleared: %s deleted", FAULT_LOG_PATH);
        fault_entries = 0;
    } else {
        ESP_LOGW(SPIFFS_TAG, "Failed to delete fault log file: %s. File may not exist.", FAULT_LOG_PATH);
    }

    // Optionally recreate an empty file to maintain log file presence
    FILE *file = fopen(FAULT_LOG_PATH, "w");
    if (file) {
        fclose(file);
        ESP_LOGI(SPIFFS_TAG, "Created new empty fault log file");
    } else {
        ESP_LOGE(SPIFFS_TAG, "Failed to recreate empty fault log file");
    }
}
