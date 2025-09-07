/**
 * File: I2C Functions
 * Author: Shikha Singhal
*/
#include "I2CFunctions.h"
#include <string.h>


static i2c_master_bus_handle_t i2c_bus_handle = NULL;
static i2c_master_dev_handle_t rtc_dev_handle = NULL;

/**
 * @brief Converts a binary value to its BCD (Binary-Coded Decimal) representation.
 *
 * This function converts a binary number (0–99) into BCD format by splitting
 * the tens and units digits and placing them into the upper and lower nibbles respectively.
 *
 * For example:
 * - Binary value 25 → (2 << 4) | 5 = 0x25 (BCD)
 *
 * @param a Binary value to convert (valid range: 0 to 99).
 * @return BCD-encoded 8-bit value.
 */
uint8_t Binary2BCD(uint8_t a){
    return ((a / 10) << 4) | (a % 10);
}

/**
 * @brief Converts a BCD (Binary-Coded Decimal) value to its binary equivalent.
 *
 * This function extracts the upper and lower nibbles of a BCD-encoded byte and
 * calculates the corresponding binary value.
 *
 * For example:
 * - BCD value 0x25 → (2 * 10) + 5 = 25 (binary)
 *
 * @param a BCD-encoded 8-bit value (e.g., 0x00 to 0x99).
 * @return Binary representation of the BCD value (0 to 99).
 */
uint8_t BCD2Binary(uint8_t a){
    return ((a >> 4) * 10) + (a & 0x0F);
}

/**
 * @brief Converts the upper nibble of a BCD value to its ASCII character.
 *
 * This function shifts the upper 4 bits (nibble) of a BCD-encoded byte to the
 * right and converts it to the corresponding ASCII digit character ('0' to '9').
 *
 * For example:
 * - BCD value 0x25 → upper nibble = 0x02 → returns '2'
 *
 * @param bcd A BCD-encoded byte.
 * @return ASCII character representing the upper digit (char '0' to '9').
 */
char BCD2UpperCh( char bcd){
  return ((bcd >> 4) + '0');
}  

/**
 * @brief Converts the lower nibble of a BCD value to its ASCII character.
 *
 * This function extracts the lower 4 bits (nibble) of a BCD-encoded byte
 * and converts it to its corresponding ASCII digit character ('0' to '9').
 *
 * For example:
 * - BCD value 0x25 → lower nibble = 0x05 → returns '5'
 *
 * @param bcd A BCD-encoded byte.
 * @return ASCII character representing the lower digit (char '0' to '9').
 */
char BCD2LowerCh( char bcd){
  return ((bcd & 0x0F) + '0');
} 

/**
 * @brief Sets the date in the RTC module.
 *
 * This function takes binary values for date, month, and year, converts them
 * into BCD format, and writes them to the corresponding RTC registers via I2C.
 *
 * Assumes the RTC uses BCD format for storing date values (e.g., DS1307, DS3231).
 *
 * @param date  Day of the month (1–31)
 * @param month Month number (1–12)
 * @param year  Two-digit year (e.g., 25 for 2025)
 *
 * @note Uses ESP-IDF's ESP_ERROR_CHECK macro to catch I2C write errors.
 *       This function does not modify the day-of-week register.
 *
 * @return void
 */
void setDate(uint8_t date, uint8_t month, uint8_t year){
    /**
     * Function to set date in RTC
     * @arguments: date, month and year
     * @returns nothing
     */

    uint8_t dtCounter  = Binary2BCD(date);
    uint8_t monCounter = Binary2BCD(month);
    uint8_t yrCounter  = Binary2BCD(year);

    ESP_ERROR_CHECK(RTC_WriteByte(0x04,dtCounter));
    ESP_ERROR_CHECK(RTC_WriteByte(0x05,monCounter));
    ESP_ERROR_CHECK(RTC_WriteByte(0x06,yrCounter));
}

/**
 * @brief Sets the time in the RTC module.
 *
 * This function converts the given binary values for hour, minute, and second
 * into BCD format and writes them to the appropriate RTC registers over I2C.
 * 
 * Assumes the RTC uses BCD format for time (e.g., DS1307, DS3231).
 * 
 * @param hour   Hour value in 24-hour format (0–23)
 * @param minute Minute value (0–59)
 * @param second Second value (0–59)
 * 
 * @note Uses ESP-IDF's ESP_ERROR_CHECK macro to ensure I2C writes succeed.
 * 
 * @return void
 */
void setTime(uint8_t hour, uint8_t minute, uint8_t second){
    /**
     * Function to set time in RTC
     * @arguments: hour, minute and second
     * @returns nothing
     */
    uint8_t secCounter = Binary2BCD(second);
    uint8_t minCounter = Binary2BCD(minute);
    uint8_t hrCounter  = Binary2BCD(hour);

    ESP_ERROR_CHECK(RTC_WriteByte(0x00,secCounter));
    ESP_ERROR_CHECK(RTC_WriteByte(0x01,minCounter));
    ESP_ERROR_CHECK(RTC_WriteByte(0x02,hrCounter));
}

/**
 * @brief Reads date and time from RTC and returns it as a struct tm.
 *
 * This function reads BCD-encoded time and date values from the RTC registers
 * (likely DS1307/DS3231), decodes them, and populates a standard `struct tm`.
 * 
 * The conversion handles:
 * - Seconds, minutes, and hours
 * - Day of the month, month (adjusted to 0–11 for struct tm)
 * - Year (assumed to be 2000–2099 and adjusted to struct tm format by adding 100)
 *
 * Note: This function does not calculate `tm_wday`, `tm_yday`, or `tm_isdst`.
 * You may use `mktime()` to compute them if needed.
 *
 * @return struct tm structure containing decoded date and time.
 */
/**
 * @brief Safely reads date and time from external RTC over I2C.
 *
 * @param[out] tm_time Pointer to struct tm to fill.
 * @return true if all I2C reads succeeded, false otherwise.
 */
bool readDateTime(struct tm *tm_time) {
    memset(tm_time, 0, sizeof(struct tm));

    int err = 0;
    uint8_t second = 0, minute = 0, hour = 0, day = 0, month = 0, year = 0;

    // Try reading each byte, set error flag if any read fails
    if ((err = RTC_ReadByte(0x00, &second)) != ESP_OK) return false;
    if ((err = RTC_ReadByte(0x01, &minute)) != ESP_OK) return false;
    if ((err = RTC_ReadByte(0x02, &hour))   != ESP_OK) return false;
    if ((err = RTC_ReadByte(0x04, &day))    != ESP_OK) return false;
    if ((err = RTC_ReadByte(0x05, &month))  != ESP_OK) return false;
    if ((err = RTC_ReadByte(0x06, &year))   != ESP_OK) return false;

    tm_time->tm_sec  = BCD2Binary(second);
    tm_time->tm_min  = BCD2Binary(minute);
    tm_time->tm_hour = BCD2Binary(hour);
    tm_time->tm_mday = BCD2Binary(day);
    tm_time->tm_mon  = BCD2Binary(month) - 1;
    tm_time->tm_year = BCD2Binary(year) + 100;

    return true;
}


// struct tm readDateTime(void){
//     struct tm tm_time = {0};

//     uint8_t second = RTC_ReadByte(0x00);
//     uint8_t minute = RTC_ReadByte(0x01);
//     uint8_t hour   = RTC_ReadByte(0x02);
//     uint8_t day    = RTC_ReadByte(0x04);
//     uint8_t month  = RTC_ReadByte(0x05);
//     uint8_t year   = RTC_ReadByte(0x06);

//     tm_time.tm_sec  = BCD2Binary(second);
//     tm_time.tm_min  = BCD2Binary(minute);
//     tm_time.tm_hour = BCD2Binary(hour);
//     tm_time.tm_mday = BCD2Binary(day);
//     tm_time.tm_mon  = BCD2Binary(month) - 1;   // struct tm months: 0–11
//     tm_time.tm_year = BCD2Binary(year) + 100;  // struct tm years since 1900 → add 2000-1900

//     // You may optionally calculate tm_wday, tm_yday using mktime if needed
//     return tm_time;
// }

// /**
//  * @brief Reads a single byte from a specified register of the RTC over I2C using the new ESP-IDF driver.
//  *
//  * This function performs a combined I2C transmit-receive operation using the `i2c_master_transmit_receive()` API.
//  * It first transmits the register address to the RTC, then receives one byte of data from that register.
//  *
//  * @param regAddr The register address in the RTC to read from.
//  * @return The byte read from the specified register.
//  *
//  * @note This function does not propagate I2C errors to the caller. In case of a transmission failure,
//  *       it returns zero. Consider modifying the return type or adding an output parameter to report errors
//  *       if reliability is critical.
//  *
//  * @warning Make sure `rtc_dev_handle` is properly initialized by calling `i2c_master_bus_add_device()` 
//  *          before using this function.
//  */
// uint8_t RTC_ReadByte(uint8_t regAddr) {
//     uint8_t data = 0;
//     esp_err_t err = i2c_master_transmit_receive(rtc_dev_handle,
//                                                 &regAddr, 1,   // Transmit: Register address
//                                                 &data, 1,      // Receive: One byte
//                                                 -1);           // Timeout (ticks), -1 for portMAX_DELAY

//     if (err != ESP_OK) {
//         // Optionally log or handle error here
//     }
//     return data;
// }


/**
 * @brief Reads a byte from a given RTC register address.
 *
 * @param regAddr Register address to read from
 * @param data Pointer to store the received byte
 * @return ESP_OK on success, ESP_FAIL on failure
 */
esp_err_t RTC_ReadByte(uint8_t regAddr, uint8_t *data) {
    if (!data) {
        return ESP_ERR_INVALID_ARG;
    }

    esp_err_t err = i2c_master_transmit_receive(
        rtc_dev_handle,
        &regAddr, 1,     // Transmit: register address
        data, 1,         // Receive: one byte
        -1               // Timeout: wait forever
    );

    if (err != ESP_OK) {
        ESP_LOGE("RTC", "I2C read failed for register 0x%02X: %s", regAddr, esp_err_to_name(err));
    }

    return err;
}


/**
 * @brief Writes a single byte to a specified register of the RTC over I2C.
 *
 * This function sends a two-byte buffer to the RTC device: the first byte is the 
 * target register address, and the second byte is the data to be written to that register.
 * It uses the `i2c_master_transmit()` API with the provided device handle.
 *
 * @param reg_addr The register address in the RTC to write to.
 * @param data     The byte of data to write to the specified register.
 * @return 
 * - ESP_OK on successful write
 * - Appropriate error code from the I2C driver in case of failure (e.g., NACK, timeout)
 *
 * @note Ensure that `rtc_dev_handle` is valid and properly initialized using
 *       `i2c_master_bus_add_device()` prior to calling this function.
 */
esp_err_t RTC_WriteByte(uint8_t reg_addr, uint8_t data) {
    uint8_t buf[2] = {reg_addr, data};
    return i2c_master_transmit(rtc_dev_handle, buf, sizeof(buf), -1);
}

/**
 * @brief Initializes the I2C master interface and connects the RTC device.
 *
 * This function sets up the I2C master bus and attaches the RTC (DS1307) device to it.
 * It uses the modern ESP-IDF I2C APIs (`i2c_new_master_bus` and `i2c_master_bus_add_device`)
 * to create and configure the bus and device handles. Internal pull-ups are enabled,
 * and glitch filtering is applied for signal reliability.
 *
 * @return 
 * - ESP_OK on successful initialization and device registration
 * - Appropriate error code if the bus or device setup fails
 *
 * @note This function must be called before performing any I2C read/write operations
 *       with the RTC. The device handle (`rtc_dev_handle`) will be used for all future
 *       I2C transactions with the RTC.
 */
esp_err_t i2c_init(void) {
    // Step 1: Define bus configuration
    i2c_master_bus_config_t bus_config = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = I2C_MASTER_NUM,
        .scl_io_num = I2C_MASTER_SCL_IO,
        .sda_io_num = I2C_MASTER_SDA_IO,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    // Step 2: Create I2C master bus
    esp_err_t err = i2c_new_master_bus(&bus_config, &i2c_bus_handle);
    if (err != ESP_OK) {
        ESP_LOGE("I2C", "Failed to create new I2C bus: %s", esp_err_to_name(err));
        return err;
    }

    // Step 3: Define RTC device config
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = DS1307_RTC_ADDR,
        .scl_speed_hz = I2C_MASTER_FREQ_HZ,
    };

    // Step 4: Attach RTC to I2C bus
    err = i2c_master_bus_add_device(i2c_bus_handle, &dev_cfg, &rtc_dev_handle);
    if (err != ESP_OK) {
        ESP_LOGE("I2C", "Failed to add RTC device to I2C bus: %s", esp_err_to_name(err));
    } else {
        ESP_LOGI("I2C", "I2C bus initialized successfully with RTC at 0x%02X", DS1307_RTC_ADDR);
    }

    return err;
}

// esp_err_t i2c_init(void) {
//     i2c_master_bus_config_t bus_config = {
//         .clk_source = I2C_CLK_SRC_DEFAULT,
//         .i2c_port = I2C_MASTER_NUM,
//         .scl_io_num = I2C_MASTER_SCL_IO,
//         .sda_io_num = I2C_MASTER_SDA_IO,
//         .glitch_ignore_cnt = 7,
//         .flags.enable_internal_pullup = true,
//     };

//     ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &i2c_bus_handle));

//     i2c_device_config_t dev_cfg = {
//         .dev_addr_length = I2C_ADDR_BIT_LEN_7,
//         .device_address = DS1307_RTC_ADDR,
//         .scl_speed_hz = I2C_MASTER_FREQ_HZ,
//     };
//     return i2c_master_bus_add_device(i2c_bus_handle, &dev_cfg, &rtc_dev_handle);
// }

/**
 * @brief Validates RTC date and time values in a struct tm.
 *
 * This function checks if the provided `struct tm` represents a valid
 * date and time typically expected from an RTC module.
 *
 * Valid ranges:
 * - Year: 2000 to 2099  (tm_year: 100 to 199)
 * - Month: 0 to 11      (January = 0)
 * - Day: 1 to 31
 * - Hour: 0 to 23
 * - Minute: 0 to 59
 * - Second: 0 to 59
 *
 * @param tm Pointer to a struct tm containing the RTC time to validate.
 * @return true if the date/time is invalid; false if valid.
 */
bool isInvalidRTCDateTime(struct tm *tm){
    if (tm->tm_year < 100 || tm->tm_year > 199) return true; // Year 2000–2099
    if (tm->tm_mon  < 0   || tm->tm_mon  > 11)  return true; // Month 0–11
    if (tm->tm_mday < 1   || tm->tm_mday > 31)  return true;
    if (tm->tm_hour < 0   || tm->tm_hour > 23)  return true;
    if (tm->tm_min  < 0   || tm->tm_min  > 59)  return true;
    if (tm->tm_sec  < 0   || tm->tm_sec  > 59)  return true;

    return false; // valid
}
