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
#include <time.h>
#include <sys/time.h>

// Get days in month
static int get_days_in_month(uint8_t month, uint16_t year) {
    int days_in_month[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)) {
        return 29;
    }
    return days_in_month[month - 1];
}

// Stub for date validation
static bool is_valid_date(uint8_t day, uint8_t month, uint16_t year) {
    if (month < 1 || month > 12 || day < 1) return false;
    int days_in_month[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)) {
        days_in_month[1] = 29;
    }
    return day <= days_in_month[month - 1];
}

// Read energy from file for a specific date, month, or year
static float read_energy_from_file(uint8_t date, uint8_t month, uint16_t year, const char *type) {
    char filepath[128];
    FILE *file;
    float value = 0.0f;
    size_t index = 0;

    if (strcmp(type, "daily") == 0 && date > 0 && month > 0) {
        snprintf(filepath, sizeof(filepath), "%s/%d/%02d.bin", ENERGY_PATH, year, month);
        index = date - 1;
    } else if (strcmp(type, "monthly") == 0 && month > 0) {
        snprintf(filepath, sizeof(filepath), "%s/%d.bin", ENERGY_PATH, year);
        index = month - 1;
    } else if (strcmp(type, "yearly") == 0) {
        snprintf(filepath, sizeof(filepath), "%s/Year.bin", ENERGY_PATH);
        index = year - energy.install_year;
    } else {
        ESP_LOGE(MQTT_TAG, "Invalid energy type: %s", type);
        return 0.0f;
    }

    file = fopen(filepath, "rb");
    if (!file) {
        ESP_LOGW(MQTT_TAG, "File not found: %s, returning 0.0f", filepath);
        return 0.0f;
    }

    if (fseek(file, index * sizeof(float), SEEK_SET) == 0) {
        if (fread(&value, sizeof(float), 1, file) != 1) {
            ESP_LOGE(MQTT_TAG, "Failed to read float at index %zu in %s", index, filepath);
        }
    } else {
        ESP_LOGE(MQTT_TAG, "Failed to seek to index %zu in %s", index, filepath);
    }

    fclose(file);
    return value;
}

void get_current_date(int *year, int *month, int *day) {
    time_t now;
    struct tm timeinfo;

    time(&now);                       // Get current time (epoch)
    localtime_r(&now, &timeinfo);    // Convert to local time (broken-down struct)

    *year  = timeinfo.tm_year + 1900;  // tm_year = years since 1900
    *month = timeinfo.tm_mon + 1;      // tm_mon = 0-11
    *day   = timeinfo.tm_mday;         // Day of the month

    ESP_LOGI(MQTT_TAG, "Current Date: %04d-%02d-%02d", *year, *month, *day);
}

void create_energy_data_response(const char *messageId, EnergyData *local, ErrorMessageCodeEnumType *error) {
    ESP_LOGI(MQTT_TAG, "Creating energy data response for messageId: %s", messageId);
   
    // Create cJSON object for payload
    cJSON *json = cJSON_CreateObject();
    if (json == NULL) {
        ESP_LOGE(MQTT_TAG, "Failed to allocate memory for json");
        *error = FAILED_TO_ALLOCATE_MEMORY;
        return;
    }

    // Add timestamp
    char *timestamp = get_current_timestamp();
    if (timestamp != NULL) {
        cJSON_AddStringToObject(json, "timestamp", timestamp);
        free(timestamp);
    } else {
        ESP_LOGW(MQTT_TAG, "Failed to get timestamp, using static");
    }


    // Current date
    bool currentMonthRequested = false;
    int current_year, current_month, current_date;
    get_current_date(&current_year, &current_month, &current_date);
    if(local->month == current_month && local->year == current_year){
        currentMonthRequested = true;
    }

    if(local->year < energy.install_year){
        *error = INVALID_YEAR_DATA_REQUESTED;
        return;
    }
    else{
        if(local->month != 0 && local->month < energy.install_month){
            *error = INVALID_MONTH_DATA_REQUESTED;
            return;
        }
        else{
            if(local->date != 0 && local->date < energy.install_date){
                *error = INVALID_DATE_DATA_REQUESTED;
                return;
            }
        }
    }

    // Create energy array
    cJSON *energy_array = cJSON_CreateArray();
    if (energy_array == NULL) {
        ESP_LOGE(MQTT_TAG, "Failed to allocate memory for energy_array");
        cJSON_Delete(json);
        *error =  FAILED_TO_ALLOCATE_MEMORY;
        return;
    }
    cJSON_AddItemToObject(json, "energy", energy_array);

    ESP_LOGI(MQTT_TAG, "Requested year is %d, current year is %d, year end requested is %d", local->year, current_year, local->end_year);

    if(local->date == current_date && local->month == current_month && local->year == current_year) {
        // If today's energy is requested
        cJSON *number = cJSON_CreateNumber(round_to_2dp(energy.daily));
        if (number == NULL) {
            ESP_LOGE(MQTT_TAG, "Failed to create number for today's daily energy");
            cJSON_Delete(json);
            *error = FAILED_TO_ALLOCATE_MEMORY;
            return;
        }
        cJSON_AddItemToArray(energy_array, number);

        cJSON_AddNumberToObject(json, "date", local->date);
        cJSON_AddNumberToObject(json, "month", local->month);
        cJSON_AddNumberToObject(json, "yearStart", local->year);
    }
    else if (local->date > 0 && local->month > 0 && local->year > 0) {
        // If daily energy requested
        float daily_energy = get_energy_from_date(local->date, local->month, local->year);
        cJSON *number = cJSON_CreateNumber(round_to_2dp(daily_energy));
        if (number == NULL) {
            ESP_LOGE(MQTT_TAG, "Failed to create number for dailyEnergy");
            cJSON_Delete(json);
            *error = FAILED_TO_ALLOCATE_MEMORY;
            return;
        }
        cJSON_AddItemToArray(energy_array, number);

        cJSON_AddNumberToObject(json, "date", local->date);
        cJSON_AddNumberToObject(json, "month", local->month);
        cJSON_AddNumberToObject(json, "yearStart", local->year);
    }   
    else if (local->date == 0 && local->month > 0 && local->year > 0) {
        int count = 0;
        // Monthly Energy
        float *monthly_energy = get_energy_values_from_month_and_year(local->month, local->year, &count);
        if (monthly_energy) {
            ESP_LOGI(MQTT_TAG, "Days returned for month is %d", count);
            for (int i = 0; i < count; i++) {
                cJSON *number;
                if (currentMonthRequested && local->month == count + 1) {
                    number = cJSON_CreateNumber(round_to_2dp(energy.monthly));
                } else {
                    number = cJSON_CreateNumber(round_to_2dp(monthly_energy[i]));
                }

                if (number == NULL) {
                    ESP_LOGE(MQTT_TAG, "Failed to create number for monthlyEnergy[%d]", i);
                    cJSON_Delete(json);
                    free(monthly_energy);
                    *error = FAILED_TO_ALLOCATE_MEMORY;
                    return;
                }
                cJSON_AddItemToArray(energy_array, number);

                cJSON_AddNumberToObject(json, "month", local->month);
                cJSON_AddNumberToObject(json, "yearStart", local->year);
            }
            free(monthly_energy);
        } else {
            ESP_LOGE(MQTT_TAG, "Failed to fetch monthly energy");
            cJSON_Delete(json);
            *error = FAILED_TO_FETCH_ENERGY;
            return;
        }
    }
    else if (local->year > 0 && local->end_year == 0) {
        // Yearly Energy
        int count = 0;
        float *yearly_energy = get_energy_values_from_year(local->year, &count);
        if (yearly_energy) {
            ESP_LOGI(MQTT_TAG, "Months returned for year is %d", count);
            for (int i = 0; i < count; ++i) {
                cJSON *number = cJSON_CreateNumber(round_to_2dp(yearly_energy[i]));
                if (number == NULL) {
                    ESP_LOGE(MQTT_TAG, "Failed to create number for yearlyEnergy[%d]", i);
                    cJSON_Delete(json);
                    free(yearly_energy);  // Don't forget to free memory if number creation fails
                    *error = FAILED_TO_ALLOCATE_MEMORY;
                    return;
                }
                cJSON_AddItemToArray(energy_array, number);

                cJSON_AddNumberToObject(json, "yearStart", local->year);
            }
            free(yearly_energy);
        } else {
            ESP_LOGE(MQTT_TAG, "Failed to fetch yearly energy");
            cJSON_Delete(json);
            *error = FAILED_TO_FETCH_ENERGY;
            return;
        }
    }
    else if (local->year > 0 && local->end_year > 0) {
        // Total Energy Over Year Range
        int count = 0;
        float *years_energy = get_energy_values_from_year_range(local->year, local->end_year, &count);
        if (years_energy) {
            for (int i = 0; i < count; ++i) {
                cJSON *number = cJSON_CreateNumber(round_to_2dp(years_energy[i]));
                if (number == NULL) {
                    ESP_LOGE(MQTT_TAG, "Failed to create number for yearlyEnergy[%d]", i);
                    cJSON_Delete(json);
                    free(years_energy);
                    *error = FAILED_TO_ALLOCATE_MEMORY;
                    return;
                }
                cJSON_AddItemToArray(energy_array, number);
                cJSON_AddNumberToObject(json, "yearStart", local->year);
                cJSON_AddNumberToObject(json, "yearEnd", local->end_year);

            }
            free(years_energy);
        } else {
            ESP_LOGE(MQTT_TAG, "Failed to fetch yearly energy range");
            cJSON_Delete(json);
            *error = FAILED_TO_FETCH_ENERGY;
            return;
        }
    }
    else {
        ESP_LOGE(MQTT_TAG, "Invalid energy data requested");
        cJSON_Delete(json);
        *error = INVALID_DATA_REQUESTED;
        return;
    }

    // Create CALL_RESULT message using FormMessage.c
    char *jsonString = create_json_call_result_string(messageId, json);
    
    // Publish here
    if (jsonString == NULL) {
        ESP_LOGE(MQTT_TAG, "Failed to create CALL_RESULT JSON string");
        *error = FAILED_TO_ALLOCATE_MEMORY;
        return;
    }
    
    // Publish the response here
    esp_mqtt_client_publish(mqtt_client, mqtt_pub_topic, jsonString, strlen(jsonString), 1, 0);
    ESP_LOGI(MQTT_TAG, "Published EnergyData response to %s", mqtt_pub_topic);

    free(jsonString);
    *error = VALID_MSG;
    return;
}

uint8_t process_energy_data_request(cJSON *payload, const char *messageId) {
    EnergyData local;
    ErrorMessageCodeEnumType result;
    local.date = 0;
    local.month = 0;
    local.year = 0;
    local.end_year = 0;
    
    int temp_int;

    ESP_LOGI(MQTT_TAG, "Processing energy data request");
    if (payload == NULL || !cJSON_IsObject(payload)) {
        ESP_LOGE(MQTT_TAG, "Invalid payload");
        return ENERGY_DATA_PAYLOAD_ERROR;
    }

    // Extract start year (mandatory)
    cJSON *yearJson = cJSON_GetObjectItem(payload, "yearStart");
    if (yearJson == NULL || !cJSON_IsNumber(yearJson)) {
        ESP_LOGE(MQTT_TAG, "Missing or invalid year");
        return ENERGY_DATA_PAYLOAD_ERROR;
    }
    int temp_year = yearJson->valueint;
    if (temp_year < 2000 || temp_year > 2100) {
        ESP_LOGE(MQTT_TAG, "Year (%d) out of range [2000, 2100]", temp_year);
        return ENERGY_DATA_RANGE_ERROR;
    }
    local.year = (uint16_t)temp_year;

    // Extract end_year (optional)
    cJSON *endYearJson = cJSON_GetObjectItem(payload, "yearEnd");
    int temp_end_year = local.end_year; // Default to year for single-year requests
    if (endYearJson != NULL) {
        if (!cJSON_IsNumber(endYearJson)) {
            ESP_LOGE(MQTT_TAG, "Invalid end_year type");
            return ENERGY_DATA_PAYLOAD_ERROR;
        }
        temp_end_year = endYearJson->valueint;
        if (temp_end_year < 2000 || temp_end_year > 2100) {
            ESP_LOGE(MQTT_TAG, "End_year (%d) out of range [2000, 2100]", temp_end_year);
            return ENERGY_DATA_RANGE_ERROR;
        }
        if (temp_end_year < temp_year) {
            ESP_LOGE(MQTT_TAG, "End_year (%d) must be >= year (%d)", temp_end_year, temp_year);
            return ENERGY_DATA_RANGE_ERROR;
        }
    }
    local.end_year = (uint16_t)temp_end_year;

    // Extract month (optional)
    cJSON *monthJson = cJSON_GetObjectItem(payload, "month");
    if (monthJson != NULL) {
        if (!cJSON_IsNumber(monthJson)) {
            ESP_LOGE(MQTT_TAG, "Invalid month type");
            return ENERGY_DATA_PAYLOAD_ERROR;
        }
        temp_int = monthJson->valueint;
        if (temp_int < 1 || temp_int > 12) {
            ESP_LOGE(MQTT_TAG, "Month (%d) out of range [1, 12]", temp_int);
            return ENERGY_DATA_RANGE_ERROR;
        }
        local.month = (uint8_t)temp_int;
    }

    // Extract date (optional)
    cJSON *dateJson = cJSON_GetObjectItem(payload, "date");
    if (dateJson != NULL) {
        if (!cJSON_IsNumber(dateJson)) {
            ESP_LOGE(MQTT_TAG, "Invalid date type");
            return ENERGY_DATA_PAYLOAD_ERROR;
        }
        temp_int = dateJson->valueint;
        if (temp_int < 1 || temp_int > 31) {
            ESP_LOGE(MQTT_TAG, "Date (%d) out of range [1, 31]", temp_int);
            return ENERGY_DATA_RANGE_ERROR;
        }
        local.date = (uint8_t)temp_int;
    }

    // Classify and validate request type
    if (monthJson != NULL) {
        // Month or Date request
        if (endYearJson != NULL) {
            ESP_LOGE(MQTT_TAG, "end_year not allowed with month");
            return ENERGY_DATA_PAYLOAD_ERROR;
        }
        if (dateJson != NULL) {
            // Date Request
            if (!is_valid_date(local.date, local.month, local.year)) {
                ESP_LOGE(MQTT_TAG, "Invalid date (%d) for month (%d) and year (%d)", local.date, local.month, local.year);
                return ENERGY_DATA_RANGE_ERROR;
            }
            ESP_LOGI(MQTT_TAG, "Date request: %d-%d-%d", local.date, local.month, local.year);
        } else {
            // Month Request
            local.date = 0; // Clear date
            ESP_LOGI(MQTT_TAG, "Month request: %d-%d", local.month, local.year);
        }
        // local.end_year = local.year; // No range
    } else {
        // Year or Year Range request
        if (dateJson != NULL) {
            ESP_LOGE(MQTT_TAG, "date not allowed without month");
            return ENERGY_DATA_PAYLOAD_ERROR;
        }
        local.month = 0; // Clear month
        local.date = 0;  // Clear date
        if (endYearJson != NULL) {
            // Year Range Request
            ESP_LOGI(MQTT_TAG, "Year range request: %d to %d", local.year, local.end_year);
        } else {
            // Single Year Request
            // local.end_year = local.year;
            ESP_LOGI(MQTT_TAG, "Year request: %d", local.year);
        }
    }

    // Copy local to global energy structure only if all validations pass
    // ESP_LOGI(MQTT_TAG, "Energy data updated: date=%d, month=%d, year=%d, end_year=%d",
    //          energy.date, energy.month, energy.year, energy.end_year);
    ESP_LOGI(MQTT_TAG, "Year End is %d", local.end_year);
    create_energy_data_response(messageId, &local, &result);
    
    ESP_LOGI(MQTT_TAG, "Created energy_data_response");
    ESP_LOGI(MQTT_TAG, "energy_data_response result is %d", result);
    return result; // Success
}