#include "../../main/main.h"
#include <time.h>
#include <sys/time.h>
#include "esp_netif_sntp.h"
#include "esp_log.h"
#include "../../components/I2C_lib/I2CFunctions.h"

bool is_valid_time(struct tm *t) {
    if (t->tm_year < (2024 - 1900) || t->tm_year > (2100 - 1900)) return false;
    if (t->tm_mon < 0 || t->tm_mon > 11) return false;
    if (t->tm_mday < 1 || t->tm_mday > 31) return false;
    if (t->tm_hour < 0 || t->tm_hour > 23) return false;
    if (t->tm_min < 0 || t->tm_min > 59) return false;
    if (t->tm_sec < 0 || t->tm_sec > 59) return false;
    return true;
}

uint8_t set_time_from_external_rtc() {
    struct tm ist_time;

    if (!readDateTime(&ist_time)) {
        ESP_LOGE(TIME_TAG, "Failed to read from external RTC (I2C error)");
        return 0;
    }

    if (is_valid_time(&ist_time)) {
        time_t local_time = mktime(&ist_time);
        time_t utc_time = local_time - (5 * 3600 + 30 * 60);

        struct timeval now = {
            .tv_sec = utc_time,
            .tv_usec = 0
        };
        settimeofday(&now, NULL);

        struct tm utc_tm;
        gmtime_r(&utc_time, &utc_tm);
        ESP_LOGI(TIME_TAG, "Internal RTC set to UTC: %04d-%02d-%02d %02d:%02d:%02d",
                 utc_tm.tm_year + 1900, utc_tm.tm_mon + 1, utc_tm.tm_mday,
                 utc_tm.tm_hour, utc_tm.tm_min, utc_tm.tm_sec);

        return 1;
    } else {
        ESP_LOGW(TIME_TAG, "Invalid time read from external RTC.");
        ESP_LOGI(TIME_TAG, "Read time: %04d-%02d-%02d %02d:%02d:%02d",
                 ist_time.tm_year + 1900, ist_time.tm_mon + 1, ist_time.tm_mday,
                 ist_time.tm_hour, ist_time.tm_min, ist_time.tm_sec);
        return 0;
    }
}

// uint8_t set_time_from_external_rtc() {
//     static struct tm ist_time;
//     ist_time = readDateTime();  // This reads IST time from external RTC

//     if (is_valid_time(&ist_time)) {
//         // Convert IST to time_t (assumes local time = IST)
//         time_t local_time = mktime(&ist_time);

//         // Subtract 5 hours 30 minutes to get UTC time
//         time_t utc_time = local_time - (5 * 3600 + 30 * 60);

//         // Set system time to UTC
//         struct timeval now;
//         now.tv_sec = utc_time;
//         now.tv_usec = 0;
//         settimeofday(&now, NULL);

//         // Optional: log in UTC format
//         struct tm utc_tm;
//         gmtime_r(&utc_time, &utc_tm);
//         ESP_LOGI(TIME_TAG, "Internal RTC set to UTC: %04d-%02d-%02d %02d:%02d:%02d",
//                  utc_tm.tm_year + 1900, utc_tm.tm_mon + 1, utc_tm.tm_mday,
//                  utc_tm.tm_hour, utc_tm.tm_min, utc_tm.tm_sec);

//         return 1;
//     } else {
//         ESP_LOGW(TIME_TAG, "Invalid time read from external RTC. Skipping system time update.");
//         vTaskDelay(1000 / portTICK_PERIOD_MS);
//         return 0;
//     }
// }

        
uint8_t sync_time(void) {
    static bool sntp_started = false;  // Static flag to ensure SNTP is only initialized once

    ESP_LOGI(TIME_TAG, "Starting SNTP...");

    if (!sntp_started) {
        esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("time.google.com");
        config.wait_for_sync = true;  // Required for esp_netif_sntp_sync_wait()
        config.start = true;          // Automatically start SNTP
        esp_netif_sntp_init(&config);
        sntp_started = true;
    }

    setenv("TZ", "IST-5:30", 1);
    tzset();

    time_t now = 0;
    struct tm timeinfo = { 0 };

    esp_err_t err = esp_netif_sntp_sync_wait(pdMS_TO_TICKS(5000));
    if (err == ESP_OK) {
        time(&now);
        localtime_r(&now, &timeinfo);
        setDate((uint8_t)(timeinfo.tm_mday),
                (uint8_t)(timeinfo.tm_mon + 1),
                (uint16_t)(timeinfo.tm_year + 1900 - 2000));
        setTime((uint8_t)(timeinfo.tm_hour),
                (uint8_t)(timeinfo.tm_min),
                (uint8_t)(timeinfo.tm_sec));
        ESP_LOGI(TIME_TAG, "Time synchronized: %s", asctime(&timeinfo));
        return 1;
    } 
    else if (err == ESP_ERR_NOT_FINISHED) {
        ESP_LOGW(TIME_TAG, "SNTP smooth sync still in progress, waiting 5s more...");
        err = esp_netif_sntp_sync_wait(pdMS_TO_TICKS(5000));  // Retry

        if (err == ESP_OK) {
            time(&now);
            localtime_r(&now, &timeinfo);
            setDate((uint8_t)(timeinfo.tm_mday),
                    (uint8_t)(timeinfo.tm_mon + 1),
                    (uint16_t)(timeinfo.tm_year + 1900 - 2000));
            setTime((uint8_t)(timeinfo.tm_hour),
                    (uint8_t)(timeinfo.tm_min),
                    (uint8_t)(timeinfo.tm_sec));
            ESP_LOGI(TIME_TAG, "Time synchronized after extended wait: %s", asctime(&timeinfo));
            return 1;
        } else {
            ESP_LOGE(TIME_TAG, "SNTP sync still not finished (err=0x%x)", err);
            return 0;
        }
    } 
    else if (err == ESP_ERR_TIMEOUT) {
        ESP_LOGE(TIME_TAG, "SNTP sync timed out.");
        return 0;
    } 
    else {
        ESP_LOGE(TIME_TAG, "SNTP sync failed (err=0x%x)", err);
        return 0;
    }
}


char* get_current_timestamp(void) {
    time_t now;
    struct tm timeinfo;
    char *buffer = malloc(64); // Buffer for ISO 8601 string (e.g., "2025-05-30T10:53:00Z")
    if (buffer == NULL) {
        //ESP_LOGE("TIME_TAG", "Failed to allocate memory for timestamp");
        return NULL;
    }

    time(&now);
    gmtime_r(&now, &timeinfo); // Use UTC for ISO 8601
    strftime(buffer, 64, "%Y-%m-%dT%H:%M:%SZ", &timeinfo);
    return buffer;
}

char* read_esp32_time() {
    struct timeval now;
    gettimeofday(&now, NULL); // Get the current time

    // Declare a local `struct tm` to hold the result
    struct tm timeinfo;
    
    // Use `gmtime_r()` to write the result into `timeinfo`
    gmtime_r(&now.tv_sec, &timeinfo);  // Thread-safe version of `gmtime()`

    // Allocate memory for the formatted string (30 characters including null-terminator)
    char *time_str = malloc(30);
    if (time_str == NULL) {
        return NULL;  // Return NULL if allocation fails
    }

    // Format the time (without milliseconds)
    size_t strftime_result = strftime(time_str, 20, "%Y-%m-%dT%H:%M:%S", &timeinfo);  // First 19 characters

    // Check if strftime was successful
    if (strftime_result == 0) {
        free(time_str);  // Free allocated memory in case of failure
        return NULL;     // Return NULL to indicate an error
    }

    // Append milliseconds and 'Z' for UTC
    snprintf(time_str + 19, 11, ".%03ldZ", now.tv_usec / 1000);  // Adds '.xxxZ' for milliseconds

    return time_str;  // Return the dynamically allocated string
}