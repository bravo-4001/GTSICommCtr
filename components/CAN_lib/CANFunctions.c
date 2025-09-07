/**
 * File: CAN Functions
 * Author: Shikha Singhal
*/

#include "CANFunctions.h"

#define CAN_TAG                "CAN"

/**
 * @brief Initializes and starts the CAN (TWAI) driver on the ESP32.
 *
 * This function configures the CAN bus timing, acceptance filter, and general settings,
 * then installs and starts the TWAI driver with the given GPIO pins for TX and RX.
 *
 * - Sets baud rate to 500 kbps using `TWAI_TIMING_CONFIG_500KBITS()`
 * - Accepts all messages with `TWAI_FILTER_CONFIG_ACCEPT_ALL()`
 * - Uses default general configuration in normal mode on specified GPIO pins
 * - Logs success or failure of driver installation and start using ESP_LOGI
 *
 * @note TX_GPIO_NUM and RX_GPIO_NUM must be defined appropriately before calling this function.
 *
 * @return void
 */
void CAN_Init(void){
    static const twai_timing_config_t t_config = TWAI_TIMING_CONFIG_500KBITS();
    static const twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();
    static const twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT(TX_GPIO_NUM, RX_GPIO_NUM, TWAI_MODE_NORMAL);
    
    // Install TWAI driver
    if (twai_driver_install(&g_config, &t_config, &f_config) == ESP_OK) 
       ESP_LOGI(CAN_TAG, "Driver installed");
    else 
       ESP_LOGI(CAN_TAG, "Failed to install driver");

    // Start TWAI driver
    if (twai_start() == ESP_OK) 
        ESP_LOGI(CAN_TAG, "Driver started");
    else 
        ESP_LOGI(CAN_TAG, "Failed to start driver");
}

/**
 * @brief Sends a CAN message using the TWAI driver.
 *
 * Configures a TWAI message frame with the given identifier, data length code (DLC),
 * and data payload, then queues it for transmission.
 *
 * @param identifier  29-bit extended CAN identifier for the message.
 * @param dlc         Data Length Code (number of bytes in the message, 0–8).
 * @param data        Pointer to the data bytes to send.
 *
 * @return uint8_t    0 if message was successfully queued for transmission,
 *                    1 if transmission failed (e.g., TX queue full).
 *
 * @note The function uses zero timeout (pdMS_TO_TICKS(0)) for immediate return.
 *       Extended frame format (29-bit) is always used (extd = 1).
 */
uint8_t CANSendMessage(uint32_t identifier, uint8_t dlc, uint8_t *data){
    // Configure message to transmit
    twai_message_t tx_message;
    
    tx_message.identifier = identifier;
    tx_message.extd = 1;
    tx_message.rtr = 0;
    tx_message.data_length_code = dlc;
    for (size_t i = 0; i < dlc; i++) {
        tx_message.data[i] = data[i];
    }

    // Queue message for transmission
    if (twai_transmit(&tx_message, pdMS_TO_TICKS(0)) == ESP_OK) {
        // printf("Message queued for transmission\n");
        return 0;
    } 
    else{
        // printf("Failed to queue message for transmission\n");
        return 1;
    }
}