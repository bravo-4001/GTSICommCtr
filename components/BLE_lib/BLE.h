#ifndef BLE_APP_H
#define BLE_APP_H

#define WIFI_SCAN_LIST_SIZE 30
#define FIRST_TIME_TAG "FIRST_TIME_CONFIG"
//ADDED some functions
extern void ble_init(void);
extern void ble_app_main(void);
extern void ble_app_advertise(void);
extern bool wifi_connected; 
extern bool ssid_selection_done;
extern uint16_t rw_char_val_handle;
extern uint16_t conn_handle;
extern uint8_t ssid_read_index;
extern int valid_ssid_count;
extern char device_name[32];

 
extern void update_ble_device_name(void);

extern uint16_t ap_count;
extern wifi_ap_record_t ap_records[WIFI_SCAN_LIST_SIZE];
extern uint8_t valid_ssid_indices[WIFI_SCAN_LIST_SIZE];
extern bool wifi_scan_requested;
extern bool wifi_scan_done;
extern bool wifi_reconnect_requested;
// extern char selected_ssid[38];
// extern char selected_pass[38];
extern bool internet_check_requested;
extern bool ble_connected;
extern bool wifi_status_requested;
extern bool indicate_enabled;
extern bool internet_status;
#endif // BLE_App