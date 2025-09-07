//MQTT.h
#ifndef MQTT_H
#define MQTT_H

#include "cJSON.h"
#include "mqtt_client.h"
#define MQTT_MESSAGE_BUFFER_SIZE 2048 // Size of the static buffer for JSON message

extern double round_to_2dp(float value);
extern void mqtt_loop(void);
extern esp_mqtt_client_handle_t mqtt_client;
extern void mqtt_init(void);
extern TaskHandle_t mqtt_task_handler; // Task handle for MQTT task4
extern uint8_t process_configuration_data_request(cJSON *payload, const char *messageId);
extern uint8_t process_energy_data_request(cJSON *payload, const char *messageId);
extern void create_configuration_data_request(void);
extern void create_inverter_periodic_data_request(void);
extern void create_grid_power_periodic_data_request(void);
extern void  create_inverter_fault_data_request(void);

typedef struct {
    uint8_t ConfigurationData       : 1;
    uint8_t InverterPeriodicData    : 1;
    uint8_t GridPowerPeriodicData   : 1;
    uint8_t InverterFaultData       : 1;
} transmit;

extern transmit tx; // Flags to control which data to send

extern char mqtt_pub_topic[]; 
extern char mqtt_sub_topic[]; 
// extern void delete_entry(const char *msg);
#endif // MQTT_H