#ifndef I2C_FUNCTIONS_H
#define I2C_FUNCTIONS_H

#include <stdio.h>
#include "esp_log.h"
#include <time.h>
#include "driver/i2c_master.h"

#define I2C_MASTER_SCL_IO           22                         /*!< GPIO number used for I2C master clock */
#define I2C_MASTER_SDA_IO           21                         /*!< GPIO number used for I2C master data  */
#define I2C_MASTER_NUM              0                          /*!< I2C master i2c port number, the number of i2c peripheral interfaces available will depend on the chip */
#define I2C_MASTER_FREQ_HZ          100000                     /*!< I2C master clock frequency */
#define I2C_MASTER_TX_BUF_DISABLE   0                          /*!< I2C master doesn't need buffer */
#define I2C_MASTER_RX_BUF_DISABLE   0                          /*!< I2C master doesn't need buffer */
#define I2C_MASTER_TIMEOUT_MS       1000

#define DS1307_RTC_ADDR             0x68                   /*!< Slave address of the External RTC sensor */


#define SCL_IO_PIN 22
#define SDA_IO_PIN 21
#define MASTER_FREQUENCY 100000
#define PORT_NUMBER -1
#define LENGTH 48

// Function Declarations
extern bool readDateTime(struct tm *tm_time);
// extern uint8_t RTC_ReadByte(uint8_t reg_addr);
extern esp_err_t RTC_ReadByte(uint8_t regAddr, uint8_t *data); 
extern esp_err_t RTC_WriteByte(uint8_t reg_addr, uint8_t data);
extern esp_err_t i2c_init(void);
void setTime(uint8_t hour, uint8_t minute, uint8_t second);
void setDate(uint8_t date, uint8_t month, uint8_t year);

#endif // I2C_FUNCTIONS_H