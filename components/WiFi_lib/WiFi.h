#ifndef WIFI_H
#define WIFI_H
extern void wifi_init(void);

extern void wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);
extern void wifi_scan();
extern void wifi_loop();
extern bool check_internet_status(void);
extern bool connected_to_internet;
extern bool wifi_connected;
// Define bits for WiFi connection sttatus..ss
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1
extern EventGroupHandle_t event_group;
typedef enum {
    WIFI_RECONNECT_MODE_AUTO = 0,
    WIFI_RECONNECT_MODE_SCAN_IN_PROGRESS,
    WIFI_RECONNECT_MODE_BLE_MANUAL_CONNECT
} wifi_reconnect_mode_t;

extern wifi_reconnect_mode_t wifi_mode;
//Add these global variables
extern bool auto_reconnect_enabled;
extern bool manual_operation_in_progress;
extern void send_data_indication(uint16_t conn_handle, uint16_t val_handle, uint8_t *data, size_t len, const char *description);
#endif //W