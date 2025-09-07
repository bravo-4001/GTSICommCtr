#include "esp_timer.h"  // Include for esp_timer_get_time()
#include "main.h"  // Include for save_data_to_NVS function prototype
#include "nvs_flash.h"  // Include for NVS functions
#include "esp_log.h"  // Include for logging
#include <sys/stat.h> // for stat()
#include "esp_spiffs.h"
#include "esp_log.h"
#include "unistd.h"  // for unlink()

esp_err_t delete_energy_database() {
    char path[128];

    // Delete /energy/Year.bin
    snprintf(path, sizeof(path), "%s/Year.bin", ENERGY_PATH);
    if (unlink(path) == 0) {
        ESP_LOGI(ENERGY_TAG, "Deleted file: %s", path);
    } else {
        ESP_LOGW(ENERGY_TAG, "File not found or failed to delete: %s", path);
    }

    // For each year
    for (int year_offset = 0; year_offset < ENERGY_MAX_YEARS; ++year_offset) {
        int year = energy.delete_year + year_offset;

        // Delete /energy/YYYY.bin
        snprintf(path, sizeof(path), "%s/%d.bin", ENERGY_PATH, year);
        if (unlink(path) == 0) {
            ESP_LOGI(ENERGY_TAG, "Deleted file: %s", path);
        } else {
            ESP_LOGW(ENERGY_TAG, "File not found or failed to delete: %s", path);
        }

        // Month deletion logic — same as in create_energy_database
        int start_month = (year_offset == 0) ? energy.delete_month : 1;

        for (int month = start_month; month <= 12; ++month) {
            snprintf(path, sizeof(path), "%s/%d/%02d.bin", ENERGY_PATH, year, month);
            if (unlink(path) == 0) {
                ESP_LOGI(ENERGY_TAG, "Deleted file: %s", path);
            } else {
                ESP_LOGW(ENERGY_TAG, "File not found or failed to delete: %s", path);
            }
        }
    }

    ESP_LOGI(ENERGY_TAG, "Energy database deletion complete.");
    return ESP_OK;
}

// Helper: Check if year is a leap year
bool is_leap_year(int year) {
    return (year % 4 == 0) && ((year % 100 != 0) || (year % 400 == 0));
}

float avg_power_watts = 60000.0f;
EnergyData energy = {0.0f, 0.0f, 0.0f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
.updated_install_date = 0
};  // Initialize energy data structure
static int last_midnight_save_day = -1;
// void print_floats_from_file(const char *filepath, size_t num_floats) {
//     FILE *file = fopen(filepath, "rb");
//     if (!file) {
//         ESP_LOGE(ENERGY_TAG, "Failed to open file for reading: %s", filepath);
//         return;
//     }

//     printf("File: %s\n", filepath);
//     float value;
//     for (size_t i = 0; i < num_floats; ++i) {
//         if (fread(&value, sizeof(float), 1, file) != 1) {
//             ESP_LOGE(ENERGY_TAG, "Failed to read float at index %zu in %s", i, filepath);
//             break;
//         }
//         printf("  [%zu]: %.2f\n", i, value);
//     }
//     fclose(file);
// }

// void print_energy_database() {
//     char filepath[128];

//     // Print /energy/Year.bin (ENERGY_MAX_YEARS floats)
//     snprintf(filepath, sizeof(filepath), "%s/Year.bin", ENERGY_PATH);
//     printf("Reading file: %s\n", filepath);
//     print_floats_from_file(filepath, ENERGY_MAX_YEARS);

//     // Month lengths (non-leap year)
//     const int month_lengths[12] = {31,28,31,30,31,30,31,31,30,31,30,31};

//     // For each year
//     for (int year_offset = 0; year_offset < ENERGY_MAX_YEARS; ++year_offset) {
//         int year = energy.install_year + year_offset;

//         // Print /energy/YYYY.bin (12 floats)
//         snprintf(filepath, sizeof(filepath), "%s/%d.bin", ENERGY_PATH, year);
//         printf("Reading file: %s\n", filepath);
//         print_floats_from_file(filepath, 12);

//         // For each month
//         for (int month = 1; month <= 12; ++month) {
//             int days_in_month = month_lengths[month - 1];
//             if (month == 2 && is_leap_year(year)) {
//                 days_in_month = 29;
//             }

//             snprintf(filepath, sizeof(filepath), "%s/%d/%02d.bin", ENERGY_PATH, year, month);
//             printf("Reading file: %s\n", filepath);
//             print_floats_from_file(filepath, days_in_month);
//         }
//     }
// }
// Updated function: print file floats and return its size in bytes
size_t print_floats_from_file(const char *filepath, size_t num_floats) {
    FILE *file = fopen(filepath, "rb");
    if (!file) {
        ESP_LOGE(ENERGY_TAG, "Failed to open file for reading: %s", filepath);
        return 0;
    }

    // Get actual file size using stat()
    struct stat st;
    size_t file_size = 0;
    if (stat(filepath, &st) == 0) {
        file_size = st.st_size;
    }
    // printf("File: %s (Size: %zu bytes)\n", filepath, file_size);
    float value;
    for (size_t i = 0; i < num_floats; ++i) {
        if (fread(&value, sizeof(float), 1, file) != 1) {
            ESP_LOGE(ENERGY_TAG, "Failed to read float at index %zu in %s", i, filepath);
            break;
        }
        //printf("  [%zu]: %.2f\n", i, value);
    }

    fclose(file);
    return file_size;
}

// Updated print_energy_database: accumulate total space
void print_energy_database() {
    char filepath[128];
    size_t total_space_used = 0;

    size_t total, used;
    esp_spiffs_info("spiffs", &total, &used);
    printf("SPIFFS: Total: %zu bytes, Used: %zu bytes\n", total, used);
    printf("SPIFFS:\n");
    printf("  Total : %zu bytes (%.2f KB, %.2f MB)\n", total, total / 1024.0, total / (1024.0 * 1024.0));
    printf("  Used  : %zu bytes (%.2f KB, %.2f MB)\n", used, used / 1024.0, used / (1024.0 * 1024.0));
    printf("  Free  : %zu bytes (%.2f KB, %.2f MB)\n", total - used, (total - used) / 1024.0, (total - used) / (1024.0 * 1024.0));

    // Print /energy/Year.bin
    snprintf(filepath, sizeof(filepath), "%s/Year.bin", ENERGY_PATH);
    total_space_used += print_floats_from_file(filepath, ENERGY_MAX_YEARS);

    // Month lengths (non-leap year)
    const int month_lengths[12] = {31,28,31,30,31,30,31,31,30,31,30,31};

    // For each year
    for (int year_offset = 0; year_offset < ENERGY_MAX_YEARS; ++year_offset) {
        int year = energy.install_year + year_offset;

        // Print /energy/YYYY.bin
        snprintf(filepath, sizeof(filepath), "%s/%d.bin", ENERGY_PATH, year);
        total_space_used += print_floats_from_file(filepath, 12);

        // For each month
        for (int month = energy.install_month; month <= 12; ++month) {
            int days_in_month = month_lengths[month - 1];
            if (month == 2 && is_leap_year(year)) {
                days_in_month = 29;
            }

            snprintf(filepath, sizeof(filepath), "%s/%d/%02d.bin", ENERGY_PATH, year, month);
            total_space_used += print_floats_from_file(filepath, days_in_month);
        }
    }
    // Print total space used
    //printf("\nTotal space used by energy database: %zu bytes (%.2f KB, %.2f MB)\n",
           //total_space_used, total_space_used / 1024.0, total_space_used / (1024.0 * 1024.0));
}

size_t get_energy_file_entry_count(const char *file_path) {
    FILE* file = fopen(file_path, "rb");
    if (!file) {
        ESP_LOGE(ENERGY_TAG, "Failed to open file: %s", file_path);
        return 0;
    }

    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fclose(file);

    if (size <= 0) {
        return 0;
    }

    return size / sizeof(float);  // number of float values in file
}

float get_energy_from_date(int date, int month, int year) {
    char filepath[50];
    snprintf(filepath, sizeof(filepath), "%s/%d/%02d.bin", ENERGY_PATH, year, month);

    FILE *file = fopen(filepath, "rb");
    if (!file) {
        ESP_LOGE(ENERGY_TAG, "Failed to open file: %s", filepath);
        return 0.0f;  // Return 0 if file can't be opened
    }

    // Calculate offset: (date-1) * size of float
    long offset = (date - 1) * sizeof(float);

    // Move file pointer to the offset for the date
    if (fseek(file, offset, SEEK_SET) != 0) {
        ESP_LOGW(ENERGY_TAG, "Failed to seek to date %d in file", date);
        fclose(file);
        return 0.0f;
    }

    float energy_value = 0.0f;
    size_t read_count = fread(&energy_value, sizeof(float), 1, file);
    if (read_count != 1) {
        ESP_LOGW(ENERGY_TAG, "Failed to read energy for date %d", date);
        energy_value = 0.0f;
    }

    fclose(file);
    return energy_value;
}

float* get_energy_values_from_year(int year, int *count) {
    if (count == NULL) {
        return NULL;  // count pointer is mandatory
    }
    *count = 0;

    char filepath[64];
    snprintf(filepath, sizeof(filepath), "%s/%d.bin", ENERGY_PATH, year);

    FILE *file = fopen(filepath, "rb");
    if (!file) {
        ESP_LOGE(ENERGY_TAG, "Failed to open file: %s", filepath);
        return NULL;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        ESP_LOGW(ENERGY_TAG, "Failed to seek to end of file");
        fclose(file);
        return NULL;
    }

    long filesize = ftell(file);
    if (filesize <= 0) {
        ESP_LOGW(ENERGY_TAG, "Empty or invalid file size");
        fclose(file);
        return NULL;
    }

    rewind(file);

    int num_floats = filesize / sizeof(float);
    if (num_floats <= 0) {
        ESP_LOGW(ENERGY_TAG, "File does not contain valid float data");
        fclose(file);
        return NULL;
    }

    float *energy_array = (float*)malloc(num_floats * sizeof(float));
    if (!energy_array) {
        ESP_LOGE(ENERGY_TAG, "Memory allocation failed");
        fclose(file);
        return NULL;
    }

    size_t read_count = fread(energy_array, sizeof(float), num_floats, file);
    fclose(file);

    if (read_count != (size_t)num_floats) {
        ESP_LOGW(ENERGY_TAG, "Read fewer energy values (%zu) than expected (%d)", read_count, num_floats);
        num_floats = (int)read_count;
    }

    *count = num_floats;
    return energy_array;
}

float* get_energy_values_from_year_range(int year_start, int year_end, int *count) {
    if (count == NULL || year_end < year_start) {
        return NULL;
    }

    *count = 0;

    // File path for Year.bin
    char filepath[64];
    snprintf(filepath, sizeof(filepath), "%s/Year.bin", ENERGY_PATH);

    FILE *file = fopen(filepath, "rb");
    if (!file) {
        ESP_LOGE(ENERGY_TAG, "Failed to open file: %s", filepath);
        return NULL;
    }

    int start_offset = year_start - energy.install_year;
    int end_offset = year_end - energy.install_year;
    int num_years = end_offset - start_offset + 1;

    if (start_offset < 0 || num_years <= 0) {
        ESP_LOGW(ENERGY_TAG, "Invalid year range or install year out of bounds");
        fclose(file);
        return NULL;
    }

    // Seek to the starting year's float
    if (fseek(file, start_offset * sizeof(float), SEEK_SET) != 0) {
        ESP_LOGW(ENERGY_TAG, "Failed to seek to year offset %d", start_offset);
        fclose(file);
        return NULL;
    }

    // Allocate memory
    float *energy_array = (float*)malloc(num_years * sizeof(float));
    if (!energy_array) {
        ESP_LOGE(ENERGY_TAG, "Memory allocation failed");
        fclose(file);
        return NULL;
    }

    // Read data
    size_t read_count = fread(energy_array, sizeof(float), num_years, file);
    fclose(file);

    if (read_count != (size_t)num_years) {
        ESP_LOGW(ENERGY_TAG, "Read fewer years (%zu) than expected (%d)", read_count, num_years);
        num_years = (int)read_count;
    }

    *count = num_years;
    return energy_array;
}


float* get_energy_values_from_month_and_year(int month, int year, int *count) {
    if (count == NULL) {
        // count pointer required to return number of values read
        return NULL;
    }
    *count = 0;

    char filepath[64];
    snprintf(filepath, sizeof(filepath), "%s/%d/%02d.bin", ENERGY_PATH, year, month);

    FILE *file = fopen(filepath, "rb");
    if (!file) {
        ESP_LOGE(ENERGY_TAG, "Failed to open file: %s", filepath);
        return NULL;
    }

    // Seek to end to find file size
    if (fseek(file, 0, SEEK_END) != 0) {
        ESP_LOGW(ENERGY_TAG, "Failed to seek to end of file");
        fclose(file);
        return NULL;
    }

    long filesize = ftell(file);
    if (filesize <= 0) {
        ESP_LOGW(ENERGY_TAG, "Empty or invalid file size");
        fclose(file);
        return NULL;
    }

    rewind(file);  // Move back to start

    // Calculate how many floats are in the file
    int num_floats = filesize / sizeof(float);
    if (num_floats <= 0) {
        ESP_LOGW(ENERGY_TAG, "File does not contain valid float data");
        fclose(file);
        return NULL;
    }

    // Allocate memory for energy values
    float *energy_array = (float*)malloc(num_floats * sizeof(float));
    if (!energy_array) {
        ESP_LOGE(ENERGY_TAG, "Memory allocation failed");
        fclose(file);
        return NULL;
    }

    // Read all floats into the array
    size_t read_count = fread(energy_array, sizeof(float), num_floats, file);
    fclose(file);

    if (read_count != (size_t)num_floats) {
        ESP_LOGW(ENERGY_TAG, "Read fewer energy values (%zu) than expected (%d)", read_count, num_floats);
        // It's okay, update count to actual read
        num_floats = (int)read_count;
    }

    *count = num_floats;
    return energy_array;
}



void save_daily_energy_file(float value) {
    char path[128];
    // Construct the file path: /energy/YYYY/MM.bin
    snprintf(path, sizeof(path), "%s/%d/%02d.bin", ENERGY_PATH, energy.year, energy.month);

    // Open the file for reading and writing in binary mode
    FILE *f = fopen(path, "rb+");
    if (!f) {
        // If file does not exist, create it and initialize to zero
        f = fopen(path, "wb+");
        if (!f) {
            ESP_LOGE(ENERGY_TAG,"Error: Unable to open or create file %s\n", path);
            return;
        }
    }

    // Calculate offset (days start from 1)
    long offset = (energy.date - 1) * sizeof(float);

    // Seek to the correct position
    if (fseek(f, offset, SEEK_SET) != 0) {
        ESP_LOGE(ENERGY_TAG,"Error: Unable to seek in file %s\n", path);
        fclose(f);
        return;
    }

    // Read the existing value
    float stored_value = 0.0f;
    size_t read_count = fread(&stored_value, sizeof(float), 1, f);
    if (read_count != 1) {
        if (feof(f)) {
            ESP_LOGW(ENERGY_TAG,"Reached end of file while reading, assuming 0.0");
            stored_value = 0.0f;  // No value, assume 0.0
        } else {
            ESP_LOGE(ENERGY_TAG,"Error reading from file %s\n", path);
            fclose(f);
            return;
        }
    }

    // Add new value to stored value
    float updated_value = stored_value + value;

    // Seek back to the same position
    if (fseek(f, offset, SEEK_SET) != 0) {
        ESP_LOGE(ENERGY_TAG,"Error: Unable to seek back in file %s\n", path);
        fclose(f);
        return;
    }

    // Write the updated value
    size_t written = fwrite(&updated_value, sizeof(float), 1, f);
    if (written != 1) {
        ESP_LOGE(ENERGY_TAG,"Error: Unable to write updated data to file %s\n", path);
    }

    fclose(f);
}


void save_monthly_energy_file(float value) {
    char path[128];
    // Construct the file path
    snprintf(path, sizeof(path), "%s/%d.bin", ENERGY_PATH, energy.year);

    // Open file for reading and writing in binary mode
    FILE *f = fopen(path, "rb+");
    if (!f) {
        // If file does not exist, create it and initialize to zero
        f = fopen(path, "wb+");
        if (!f) {
            ESP_LOGE(ENERGY_TAG,"Error: Unable to open or create file %s\n", path);
            return;
        }
    }

    // Calculate the offset (zero-based index)
    long offset = (energy.month - 1) * sizeof(float);

    // Seek to the correct position
    if (fseek(f, offset, SEEK_SET) != 0) {
        ESP_LOGE(ENERGY_TAG,"Error: Unable to seek in file %s\n", path);
        fclose(f);
        return;
    }

    // Read the existing value
    float stored_value = 0.0f;
    size_t read_count = fread(&stored_value, sizeof(float), 1, f);
    if (read_count != 1) {
        if (feof(f)) {
            ESP_LOGW(ENERGY_TAG,"Reached end of file while reading, assuming 0.0");
            stored_value = 0.0f;  // If nothing was stored, assume 0.0
        } else {
            ESP_LOGE(ENERGY_TAG,"Error reading from file %s\n", path);
            fclose(f);
            return;
        }
    }

    // Add new value to the stored value
    float updated_value = stored_value + value;

    // Seek back to the same position to overwrite
    if (fseek(f, offset, SEEK_SET) != 0) {
        ESP_LOGE(ENERGY_TAG,"Error: Unable to seek back in file %s\n", path);
        fclose(f);
        return;
    }

    // Write updated value
    size_t written = fwrite(&updated_value, sizeof(float), 1, f);
    if (written != 1) {
        ESP_LOGE(ENERGY_TAG,"Error: Unable to write updated data to file %s\n", path);
    }

    fclose(f);
}

void save_yearly_energy_file(float value) {
    char path[128];
    // Construct the file path
    snprintf(path, sizeof(path), "%s/Year.bin", ENERGY_PATH);

    // Open file for reading and writing in binary mode
    FILE *f = fopen(path, "rb+");
    if (!f) {
        // If file does not exist, create it and initialize to zero
        f = fopen(path, "wb+");
        if (!f) {
            ESP_LOGE(ENERGY_TAG,"Error: Unable to open or create file %s\n", path);
            return;
        }
    }

    // Calculate the offset (zero-based index)
    long offset = (energy.year - energy.install_year) * sizeof(float);

    // Seek to the correct position
    if (fseek(f, offset, SEEK_SET) != 0) {
        ESP_LOGE(ENERGY_TAG,"Error: Unable to seek in file %s\n", path);
        fclose(f);
        return;
    }

    // Read the existing value
    float stored_value = 0.0f;
    size_t read_count = fread(&stored_value, sizeof(float), 1, f);
    if (read_count != 1) {
        if (feof(f)) {
            ESP_LOGW(ENERGY_TAG,"Reached end of file while reading, assuming 0.0");
            stored_value = 0.0f;  // If nothing was stored, assume 0.0
        } else {
            ESP_LOGE(ENERGY_TAG,"Error reading from file %s\n", path);
            fclose(f);
            return;
        }
    }

    // Add new value to the stored value
    float updated_value = stored_value + value;

    // Seek back to the same position to overwrite
    if (fseek(f, offset, SEEK_SET) != 0) {
        ESP_LOGE(ENERGY_TAG,"Error: Unable to seek back in file %s\n", path);
        fclose(f);
        return;
    }

    // Write updated value
    size_t written = fwrite(&updated_value, sizeof(float), 1, f);
    if (written != 1) {
        ESP_LOGE(ENERGY_TAG,"Error: Unable to write updated data to file %s\n", path);
    }

    fclose(f);
}

void reset_energy_on_date_change(struct tm *current_time){
    energy.daily = 0.0f;
    energy.date = current_time->tm_mday;
    save_data_to_NVS(ENERGY_DATA, DAILY_ENERGY, &energy.daily, sizeof(energy.daily), NVS_TYPE_BLOB);
    save_data_to_NVS(ENERGY_DATA, ENERGY_DATE, &energy.date, sizeof(energy.date), NVS_TYPE_BLOB);
    
    // Reset monthly energy if month changed
    if (energy.month != current_time->tm_mon + 1) {  // tm_mon is 0-based
        ESP_LOGI(ENERGY_TAG, "Resetting monthly energy");
        energy.monthly = 0.0f;
        energy.month = current_time->tm_mon + 1;
        save_data_to_NVS(ENERGY_DATA, MONTHLY_ENERGY, &energy.monthly, sizeof(energy.monthly), NVS_TYPE_BLOB);
        save_data_to_NVS(ENERGY_DATA, ENERGY_MONTH, &energy.month, sizeof(energy.month), NVS_TYPE_BLOB);
    }

    // Reset yearly energy if year changed
    if (energy.year != current_time->tm_year + 1900) {
        ESP_LOGI(ENERGY_TAG, "Resetting yearly energy");
        energy.yearly = 0.0f;
        energy.year = current_time->tm_year + 1900;
        save_data_to_NVS(ENERGY_DATA, YEARLY_ENERGY, &energy.yearly, sizeof(energy.yearly), NVS_TYPE_BLOB);
        save_data_to_NVS(ENERGY_DATA, ENERGY_YEAR, &energy.year, sizeof(energy.year), NVS_TYPE_BLOB);
    }
    // Print the updated energy data
    ESP_LOGI(ENERGY_TAG, "Energy reset for date: %02d-%02d-%04d", energy.date, energy.month, energy.year);
}


void save_energy_to_file(float value, struct tm *current_time){
    save_daily_energy_file(value);
    save_monthly_energy_file(value);
    save_yearly_energy_file(value);
    reset_energy_on_date_change(current_time);
}

void save_energy(float total_energy_kWh_minute) {
    ESP_LOGI(ENERGY_TAG, "Updating energy data...");

    // Update and save the daily energy data
    energy.daily += total_energy_kWh_minute;
    save_data_to_NVS(ENERGY_DATA, DAILY_ENERGY, &energy.daily, sizeof(energy.daily), NVS_TYPE_BLOB);
    ESP_LOGI(ENERGY_TAG, "Daily Energy: %.2f Wh", energy.daily);

    // Update and save the monthly energy data
    energy.monthly += total_energy_kWh_minute;
    save_data_to_NVS(ENERGY_DATA, MONTHLY_ENERGY, &energy.monthly, sizeof(energy.monthly), NVS_TYPE_BLOB);
    ESP_LOGI(ENERGY_TAG, "Monthly Energy: %.2f Wh", energy.monthly);

    // Update and save the yearly energy data
    energy.yearly += total_energy_kWh_minute;
    save_data_to_NVS(ENERGY_DATA, YEARLY_ENERGY, &energy.yearly, sizeof(energy.yearly), NVS_TYPE_BLOB);
    ESP_LOGI(ENERGY_TAG, "Yearly Energy: %.2f Wh", energy.yearly);
}


void log_energy() {
    // For first time initialization, avg_power_watts should be set before calling this function.
    // If avg_power_watts is negative, we skip the logging to avoid incorrect energy calculations.
    if(flag.is_nvs_data_loaded == false)
        return;

    // Get current time
    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);

    if(energy.updated_install_date){
        if (delete_energy_database() == ESP_OK) {
            ESP_LOGI(ENERGY_TAG, "Energy database deleted successfully.");
            energy.updated_install_date = 0;
            create_energy_database();
        } else {
            ESP_LOGE(ENERGY_TAG, "Failed to delete energy database.");
        }
    }

    if (timeinfo.tm_hour == 0) {  // During the midnight hour (00:00 - 00:59)
        if (timeinfo.tm_mday != last_midnight_save_day) {
            ESP_LOGI(ENERGY_TAG, "It's after midnight! Saving daily/monthly/yearly data in file.");
            save_energy_to_file(energy.daily, &timeinfo);  // Save energy data to file
            last_midnight_save_day = timeinfo.tm_mday;  // Update last save day
        }
    }
}

bool is_energy_date_today(nvs_handle_t nvs_handle) {
    // Get current date
    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);
    uint8_t current_day = timeinfo.tm_mday;
    uint8_t current_month = timeinfo.tm_mon + 1;
    uint16_t current_year = timeinfo.tm_year + 1900;

    ESP_LOGI(NVS_TAG, "Current Date: %02d-%02d-%04d", current_day, current_month, current_year);
    ESP_LOGI(NVS_TAG, "Stored Date: %02d-%02d-%04d", energy.date, energy.month, energy.year);

    bool date_match = (energy.date == current_day) && 
                      (energy.month == current_month) && 
                      (energy.year == current_year);

    // If any part of the date has changed, update the stored values
    if (!date_match) {
        // Reset power array if inverter is turned ON after different date 
        reset_power_array_func();
        if (energy.year != current_year) {
            ESP_LOGI(NVS_TAG, "Year changed: resetting daily, monthly, yearly energy.");
            energy.year = current_year;
            energy.month = current_month;
            energy.date = current_day;
            energy.daily = 0.0f;
            energy.monthly = 0.0f;
            energy.yearly = 0.0f;
            nvs_set_blob(nvs_handle, DAILY_ENERGY, &energy.daily, sizeof(energy.daily));
            nvs_set_blob(nvs_handle, MONTHLY_ENERGY, &energy.monthly, sizeof(energy.monthly));
            nvs_set_blob(nvs_handle, YEARLY_ENERGY, &energy.yearly, sizeof(energy.yearly));
        } else if (energy.month != current_month) {
            ESP_LOGI(NVS_TAG, "Month changed: resetting daily and monthly energy.");
            energy.month = current_month;
            energy.date = current_day;
            energy.daily = 0.0f;
            energy.monthly = 0.0f;
            nvs_set_blob(nvs_handle, DAILY_ENERGY, &energy.daily, sizeof(energy.daily));
            nvs_set_blob(nvs_handle, MONTHLY_ENERGY, &energy.monthly, sizeof(energy.monthly));
        } else if (energy.date != current_day) {
            ESP_LOGI(NVS_TAG, "Day changed: resetting daily energy.");
            energy.date = current_day;
            energy.daily = 0.0f;
            nvs_set_blob(nvs_handle, DAILY_ENERGY, &energy.daily, sizeof(energy.daily));
        }

        nvs_set_u8(nvs_handle, ENERGY_DATE, energy.date);
        nvs_set_u8(nvs_handle, ENERGY_MONTH, energy.month);
        nvs_set_u16(nvs_handle, ENERGY_YEAR, energy.year);
        nvs_commit(nvs_handle);
    }

    return date_match;
}

// Helper: Create file with specified size and fill with 0.0f
esp_err_t create_file_with_zeros(const char *path, size_t num_floats) {
    FILE *file = fopen(path, "wb");
    if (!file) {
        ESP_LOGE(ENERGY_TAG, "Failed to create file: %s", path);
        return ESP_FAIL;
    }
    float zero = 0.0f;
    for (size_t i = 0; i < num_floats; ++i) {
        fwrite(&zero, sizeof(float), 1, file);
    }
    fclose(file);
    ESP_LOGI(ENERGY_TAG, "Created file: %s (%d floats)", path, num_floats);
    return ESP_OK;
}

// Helper: Create file with specified size and fill with 0.0f
esp_err_t create_file_with_numbers(const char *path, size_t num_floats) {
    FILE *file = fopen(path, "wb");
    if (!file) {
        ESP_LOGE(ENERGY_TAG, "Failed to create file: %s", path);
        return ESP_FAIL;
    }
    float zero = 0.0f;
    for (size_t i = 0; i < num_floats; ++i) {
        zero+= 1.0f;  // Increment value for demonstration
        fwrite(&zero, sizeof(float), 1, file);
    }
    fclose(file);
    ESP_LOGI(ENERGY_TAG, "Created file: %s (%d floats)", path, num_floats);
    return ESP_OK;
}


// Main function
void update_energy_database() {

    // Create /energy/Year.bin
    char path[128];
    snprintf(path, sizeof(path), "%s/Year.bin", ENERGY_PATH);
    create_file_with_numbers(path, ENERGY_MAX_YEARS);

    // Month lengths (non-leap year)
    const int month_lengths[12] = { 31,28,31,30,31,30,31,31,30,31,30,31 };

    // For each year
    for (int year_offset = 0; year_offset < ENERGY_MAX_YEARS; ++year_offset) {
        int year = energy.install_year + year_offset;

        // Create /energy/YYYY.bin
        snprintf(path, sizeof(path), "%s/%d.bin", ENERGY_PATH, year);
        create_file_with_numbers(path, 12);
        // For each month
        // Create /energy/YYYY/MM.bin directory
        for (int month = energy.install_month; month <= 12; ++month) {
            int days_in_month = month_lengths[month - 1];
            if (month == 2 && is_leap_year(year)) {
                days_in_month = 29;
            }

            snprintf(path, sizeof(path), "%s/%d/%02d.bin", ENERGY_PATH, year, month);
            create_file_with_numbers(path, days_in_month);
        }
    }

    ESP_LOGI(ENERGY_TAG, "Energy database initialized with accurate day counts (0.0f)");
    print_energy_database();
}

void test_energy_functions() {
    int count;

    // Test 1: Daily Energy
    int test_date = 22, test_month = 7, test_year = 2025;
    float daily_energy = get_energy_from_date(test_date, test_month, test_year);
    printf("Daily energy for %02d-%02d-%d: %.2f\n", test_date, test_month, test_year, daily_energy);

    // Test 2: Monthly Energy
    float *monthly_energy = get_energy_values_from_month_and_year(test_month, test_year, &count);
    if (monthly_energy) {
        printf("Monthly energy for %02d-%d (%d days):\n", test_month, test_year, count);
        for (int i = 0; i < count; ++i) {
            printf("  Day %02d: %.2f\n", i + 1, monthly_energy[i]);
        }
        free(monthly_energy);
    }

    // Test 3: Yearly Energy
    float *yearly_energy = get_energy_values_from_year(test_year, &count);
    if (yearly_energy) {
        printf("Yearly energy for %d (%d months):\n", test_year, count);
        for (int i = 0; i < count; ++i) {
            printf("  Month %02d: %.2f\n", i + 1, yearly_energy[i]);
        }
        free(yearly_energy);
    }

    // Test 4: Total Energy Over Year Range
    int year_start = 2025;
    int year_end = 2028;
    float *years_energy = get_energy_values_from_year_range(year_start, year_end, &count);
    if (years_energy) {
        printf("Total energy from %d to %d (%d years):\n", year_start, year_end, count);
        for (int i = 0; i < count; ++i) {
            printf("  Year %d: %.2f\n", year_start + i, years_energy[i]);
        }
        free(years_energy);
    }
}


// Main function
void create_energy_database() {

    // Create /energy/Year.bin
    char path[128];
    snprintf(path, sizeof(path), "%s/Year.bin", ENERGY_PATH);
    create_file_with_zeros(path, ENERGY_MAX_YEARS);

    // Month lengths (non-leap year)
    const int month_lengths[12] = { 31,28,31,30,31,30,31,31,30,31,30,31 };

    // For each year
    for (int year_offset = 0; year_offset < ENERGY_MAX_YEARS; ++year_offset) {
        int year = energy.install_year + year_offset;

        // Create /energy/YYYY.bin
        snprintf(path, sizeof(path), "%s/%d.bin", ENERGY_PATH, year);
        create_file_with_zeros(path, 12);

        // Start from install month only for the first year
        int start_month = (year_offset == 0) ? energy.install_month : 1;

        for (int month = start_month; month <= 12; ++month) {
            int days_in_month = month_lengths[month - 1];
            if (month == 2 && is_leap_year(year)) {
                days_in_month = 29;
            }

            snprintf(path, sizeof(path), "%s/%d/%02d.bin", ENERGY_PATH, year, month);
            create_file_with_zeros(path, days_in_month);
        }
    }

    ESP_LOGI(ENERGY_TAG, "Energy database initialized with accurate day counts (0.0f)");
    // update_energy_database();
    // print_energy_database();
    // test_energy_functions();
}

void energy_task(void *pvParameters){
    float received_energy;
    while(1){
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        if(flag.is_nvs_data_loaded){
            if (xQueueReceive(energy_queue, &received_energy, 0) == pdTRUE) {
                ESP_LOGI(ENERGY_TAG, "Received energy to save: %.3f Wh", received_energy);
                save_energy(received_energy);
            } else {
                ESP_LOGW(ENERGY_TAG, "Notification received but no energy data in queue");
            }
        }
        else {
            ESP_LOGW(ENERGY_TAG, "NVS data not loaded or date/time not set, skipping energy save");
        }
    }
}

