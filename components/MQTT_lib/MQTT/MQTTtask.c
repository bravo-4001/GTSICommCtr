//MQTTtask.c
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_event.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "MQTT.h"
#include "../components/MQTT_lib/Operations/ValidateMessage.h"
#include "../components/WiFi_lib/WiFi.h"
#include "esp_timer.h"  // Include for esp_timer_get_time()
#include "../../main/main.h"
#include "../Operations/FormMessage.h"

//MQTT broker configuration
#define MQTT_BROKER_URI "mqtt://broker.hivemq.com"
char mqtt_sub_topic[50] = "serverData/"; //ESP32 will receive data from Server/Broker
char mqtt_pub_topic[50] =  "inverterData/"; //ESP32 will receive publish messages to Server/Broker

// Added for testing 
// #define MQTT_BROKER_URI "mqtt://13.127.194.179:1883"
// char mqtt_sub_topic[50] = "serverToInverter1231/"; //ESP32 will receive data from Server/Broker
// char mqtt_pub_topic[50] =  "inverterData1111/"; //ESP32 will receive publish messages to Server/Broker

transmit tx ={
    .ConfigurationData = 0,       // Flag to send configuration data
    .InverterPeriodicData = 0,    // Flag to send inverter periodic data
    .GridPowerPeriodicData = 0,   // Flag to send grid power periodic data
    .InverterFaultData = 0                 // Flag to send fault information
};

// Event group to signal MQTT connection status
static EventGroupHandle_t mqtt_event_group;

esp_mqtt_client_handle_t mqtt_client = NULL;  // Global definition

// Define bits for connection status
#define MQTT_CONNECTED_BIT BIT0
#define MQTT_FAIL_BIT      BIT1

// Flag to ensure configuration data is sent only once
char *msg = NULL;  // Message to be sent
char *last_sent_message = NULL;  // Store the last sent message
uint32_t msg_start_time = 0;
uint8_t retry_count = 0;

void publish_message(void){
    bool isMsgInverterPeriodicData = false;
    uint8_t retry_count_limit = 3;
    if(msg == NULL){
        msg = get_queued_request_messages();
    }
    if(msg){
        if((strstr(msg, "InverterPeriodicData"))){
            isMsgInverterPeriodicData = true;
            retry_count_limit = 2;
        }
        // ESP_LOGI(MQTT_TAG, "Message start time %lu", msg_start_time);
        if(isMsgInverterPeriodicData && last_sent_message != NULL && msg != NULL && !strcmp(last_sent_message, msg) &&
        ((esp_log_timestamp() - msg_start_time) / 1000) < RETRY_INTERVAL_10_SEC){
            ESP_LOGI(MQTT_TAG, "Message is InverterPeriodicData to the last sent message, delaying 10 sec before retry...");
        }
        else if(last_sent_message != NULL && msg != NULL && !strcmp(last_sent_message, msg) &&
        ((esp_log_timestamp() - msg_start_time) / 1000) < RETRY_INTERVAL){
            ESP_LOGI(MQTT_TAG, "Message is identical to the last sent message, delaying 20 sec before retry...");
        }
        else{
            msg_start_time = 0;

            if(esp_mqtt_client_publish(mqtt_client, mqtt_pub_topic, msg, strlen(msg), 1, 0) != -1){
                ESP_LOGW(SPIFFS_TAG, "Message sent: %s", msg);
                msg_start_time = esp_log_timestamp(); // in milliseconds
                if(last_sent_message != NULL){
                    if(!strcmp(last_sent_message, msg)){
                        if (msg && (strstr(msg, "GridPowerPeriodicData") || strstr(msg, "InverterPeriodicData"))) {
                            retry_count++;
                            ESP_LOGW(SPIFFS_TAG, "Retry Count: %u", retry_count);
                            if (retry_count >= retry_count_limit) {
                                retry_count = 0;
                                ESP_LOGW(SPIFFS_TAG, "Deleting Entry");
                                if(delete_request_message(last_sent_message)){
                                    if(file_entries > 0)
                                        file_entries--;
                                }
                            }
                        }
                    }
                    else{
                        retry_count = 0; 
                    }
                }
                free(last_sent_message);  // Free the old message
                last_sent_message = strdup(msg);  // Store the new message
            }
        }
        free(msg);
        msg = NULL;
    }//end of Msg is not NULL
}

// Helper function to round float to 2 decimal places
double round_to_2dp(float value) {
    char buffer[16];
    snprintf(buffer, sizeof(buffer), "%.2f", value);
    return strtod(buffer, NULL);
}

void mqtt_loop(void){
    if (sendFirstTimeMQTTCfgData == true && pecParams.canComm == 1) {
        ESP_LOGI(MQTT_TAG, "Sending ConfigurationData: First-time MQTT config send. canComm = %d", pecParams.canComm);
        tx.ConfigurationData = 1;
    } 
    else if (updateParams.source == SRC_BLE && updateParams.nvsUpdate == 1 && updateParams.mqttUpdate == 0) {
        ESP_LOGI(MQTT_TAG, "Sending ConfigurationData: BLE-triggered update. source = %d, nvsUpdate = %d, mqttUpdate = %d",
                updateParams.source, updateParams.nvsUpdate, updateParams.mqttUpdate);
        tx.ConfigurationData = 1;
    }

    //******************************************************************************/
    // Time Based Logic for sending periodic data
    //******************************************************************************/
    if(flag.is_mqtt_broker_connected && sendFirstTimeMQTTCfgData == false){
        // We need to queue periodic messages only if broker is connected
        int64_t now_us = esp_timer_get_time();
        // Check if 30 seconds have passed since the last inverter data request
        if(tx.InverterPeriodicData == 0){
            static int64_t last_inv_data_time_us = 0;
            if ((now_us - last_inv_data_time_us) >= 30000000) {
                tx.InverterPeriodicData = 1; // Set flag to send inverter periodic data
                last_inv_data_time_us = now_us;
            }
        }

        // Check if 5 minutes have passed since the last GridPowerPeriodicData request
        if(tx.GridPowerPeriodicData == 0){
            static int64_t last_grid_power_data_time_us = 0;
            if ((now_us - last_grid_power_data_time_us) >= 5*60000000) {
                if(flag.is_nvs_data_loaded)
                    tx.GridPowerPeriodicData = 1; // Set flag to send inverter periodic data
                last_grid_power_data_time_us = now_us;
            }
        }
        //******************************************************************************/
    }

    // Code for transmission of InverterFaultData --> fault is cleared and InverterConfiguration data message in queues in file for transmission
    if(invFault.faultStatus == CLEARED){
        tx.InverterFaultData = 1;
    }

    // Code to create payload 
    if(tx.ConfigurationData) {
        ESP_LOGI(MQTT_TAG, "In create req Sending ConfigurationData: First-time MQTT config send. canComm = %d", pecParams.canComm);

        create_configuration_data_request();
        tx.ConfigurationData = 0;
        if(updateParams.source == SRC_BLE) 
            updateParams.mqttUpdate = 1;
    }
    if (tx.InverterPeriodicData) {
        create_inverter_periodic_data_request();
        tx.InverterPeriodicData = 0; 
        // // Test code
        // int fault_count = 0;
        // inverterFaultStruct *faults = read_all_faults_from_file(&fault_count);

        // for (int i = 0; i < fault_count; i++) {
        //     ESP_LOGI(MAIN_TAG, "Entry %d - Code: %u, Occurred: %s, Cleared: %s",
        //             i, faults[i].faultCode, faults[i].occurredAt, faults[i].clearedAt);
        // }
        // if(fault_count >0)
        //     free(faults);
    }
    if(tx.GridPowerPeriodicData && (flag.is_date_time_set == true || flag.is_external_date_time_set == true)){
        create_grid_power_periodic_data_request();
        tx.GridPowerPeriodicData = 0; 
    }
    if(tx.InverterFaultData){
        if(sendFirstTimeMQTTCfgData == false){
            create_inverter_fault_data_request();
        }
        tx.InverterFaultData = 0;
        invFault.faultStatus = IDLE;
    }
    //Publish message to MQTT broker
    if(flag.is_mqtt_broker_connected && flag.is_serial_number_updated){
        // Only if serial number is updated we need to publish data on broker
        publish_message();
    }
}

// Task handle for MQTT receiver task
TaskHandle_t mqtt_task_handler = NULL;

// Structure to hold received message data
typedef struct {
    char data[MQTT_MESSAGE_BUFFER_SIZE]; // Static buffer for JSON message
    uint32_t length;                    // Message length
} mqtt_message_t;

static mqtt_message_t mqtt_received_message;

static void mqtt_task(void *Parameters)
{
    while (1) {
        // Wait for notifications from mqtt_event_handler
        if (ulTaskNotifyTake(pdTRUE, portMAX_DELAY)) {
            ESP_LOGI(MQTT_TAG, "Processing message in task: %s", mqtt_received_message.data);

            // Validate the JSON message
            char *error_uuid = NULL;
            ErrorMessageCodeEnumType result = validate_json_string(mqtt_received_message.data, &error_uuid);

            if (result == VALID_MSG) {
                ESP_LOGI(MQTT_TAG, "Message validated successfully, UUID: %s", error_uuid ? error_uuid : "None");
            } 
            else {
                ESP_LOGE(MQTT_TAG, "Message validation failed, error code: %d", result);
                send_json_call_error(error_uuid, result);
            }

            // Clean up UUID if allocated
            if (error_uuid) {
                free(error_uuid);
                //error_uuid = NULL;
            }
        }
    }
}

static void mqtt_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = event_data;
    esp_mqtt_client_handle_t client = event->client;

    if (event_id == MQTT_EVENT_CONNECTED) 
    {
        ESP_LOGI(MQTT_TAG, "MQTT client connected to broker: %s", MQTT_BROKER_URI);
        // Set the event group bit for connection
        ESP_LOGI(MQTT_TAG, "Connected to MQTT broker: %s", MQTT_BROKER_URI);
        xEventGroupSetBits(mqtt_event_group, MQTT_CONNECTED_BIT);
        // Subscribe to topic after connecting
        esp_mqtt_client_subscribe(client, mqtt_sub_topic, 0);
        ESP_LOGI(MQTT_TAG, "Subscribed to topic: %s", mqtt_sub_topic);
        // Added for testing
        flag.is_mqtt_broker_connected = true; // Set flag when connected
    } 
    else if (event_id == MQTT_EVENT_DISCONNECTED) 
    {
        ESP_LOGE(MQTT_TAG, "Disconnected from MQTT broker: %s", MQTT_BROKER_URI);
        xEventGroupSetBits(mqtt_event_group, MQTT_FAIL_BIT);
        // Added for testing
        flag.is_mqtt_broker_connected = false; // Set flag when connected
    } 
    else if (event_id == MQTT_EVENT_ERROR) 
    {
        ESP_LOGE(MQTT_TAG, "MQTT error occurred");
        xEventGroupSetBits(mqtt_event_group, MQTT_FAIL_BIT);
    }
    else if (event_id == MQTT_EVENT_DATA) {
        ESP_LOGI(MQTT_TAG, "Entered MQTT DATA");
        // Check if data is received
        if (event->data_len > 0) {
            if (event->data_len >= MQTT_MESSAGE_BUFFER_SIZE) {
                ESP_LOGE(MQTT_TAG, "Received message too large (%d bytes), max is %d bytes", event->data_len, MQTT_MESSAGE_BUFFER_SIZE - 1);
                return;
            }

            // Copy to global buffer
            mqtt_received_message.length = event->data_len;
            memcpy(mqtt_received_message.data, event->data, event->data_len);
            mqtt_received_message.data[event->data_len] = '\0'; // Null-terminate

            // Notify task to process it
            if (mqtt_task_handler != NULL) {
                xTaskNotifyGive(mqtt_task_handler);
            }
        } 
        else {
            ESP_LOGW(MQTT_TAG, "Received empty MQTT message");
        }
    }
}

void mqtt_init(void){
    ESP_LOGI(MQTT_TAG, "Initializing MQTT client...");

    // Append serial number to each topic string
    strcat(mqtt_sub_topic, serial_number);
    strcat(mqtt_pub_topic, serial_number);

    // Log the topics
    ESP_LOGI(MQTT_TAG, "MQTT Subscribe Topic: %s", mqtt_sub_topic);
    ESP_LOGI(MQTT_TAG, "MQTT Publish Topic: %s", mqtt_pub_topic);
    // Create event group
    mqtt_event_group = xEventGroupCreate();
    if (mqtt_event_group == NULL) {
        ESP_LOGE(MQTT_TAG, "Failed to create MQTT event group");
        return;
    }

    // Configure MQTT client
    // esp_mqtt_client_config_t mqtt_cfg = {
    //     .broker.address.uri = MQTT_BROKER_URI,     // Required
    //     .session.disable_clean_session = true,     // Optional, based on your needs
    //     .buffer.size = 4096,                       // MQTT TX/RX buffer size (default used if not set)
    //     .buffer.out_size = 4096,                   // Optional, fallback to .size if unset
    //     .task.stack_size = 9126,                   // Match with menuconfig
    //     .session.keepalive = 120,
    // };

    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = MQTT_BROKER_URI,
        .session.disable_clean_session = true,
        .session.keepalive = 120,
        .session.message_retransmit_timeout = 7000,
        .network.timeout_ms = 15000,
        .network.disable_auto_reconnect = false,
        .buffer.size = 4096,
        .buffer.out_size = 4096,
        .task.stack_size = 9126,
    };



    // Initialize MQTT client
    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    if (mqtt_client == NULL) {
        ESP_LOGE(MQTT_TAG, "Failed to initialize MQTT client");
        xEventGroupSetBits(mqtt_event_group, MQTT_FAIL_BIT);
        return;
    }

    // Register event handler
    ESP_ERROR_CHECK(esp_mqtt_client_register_event(mqtt_client, MQTT_EVENT_ANY, mqtt_event_handler, NULL));

    // Create MQTT task pinned to core 0
    xTaskCreatePinnedToCore(mqtt_task, "mqtt_task", 9126, NULL, 5, &mqtt_task_handler, 0);
    ESP_LOGI(MQTT_TAG, "MQTT task created on core 0");

    // Start MQTT client
    ESP_ERROR_CHECK(esp_mqtt_client_start(mqtt_client));

    ESP_LOGI(MQTT_TAG, "MQTT initialization complete. Waiting for connection...");
}