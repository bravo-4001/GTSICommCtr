#ifndef CAN_FUNCTIONS_H
#define CAN_FUNCTIONS_H

//#include "../../main/main.h"
#include <stdio.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "esp_err.h"
#include "esp_log.h"
#include "driver/twai.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "main.h"
#include "esp_flash.h"



/* --------------------- Definitions and static variables ------------------ */
#define TX_GPIO_NUM             32
#define RX_GPIO_NUM             33

extern void CAN_Init(void);
extern uint8_t CANSendMessage(uint32_t identifier, uint8_t dlc, uint8_t *data);

#endif // CAN_FUNCTIONS_H