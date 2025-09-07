#include "stdio.h"
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "WiFi.h"
#include "nvs_flash.h"
#include "main.h"
#include "host/ble_hs.h"
#include "host/ble_gatt.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "../components/BLE_lib/BLE.h"
#include "esp_netif.h"
#include "lwip/err.h"
#include "lwip/sockets.h"
#include "lwip/sys.h"
#include "lwip/netdb.h"
#include <netdb.h>
#include <sys/socket.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

bool connected_to_internet = false;
// Event group to signal when we are connected
EventGroupHandle_t event_group;
static bool autoconnect_enabled = true;
bool wifi_connected = false;
static const char *TAG = "WiFi";
bool auto_reconnect_pending = false;
bool wifi_scan_in_progress=false;
static TickType_t last_auto_reconnect_time = 0;
static bool wifi_connecting = false;

void send_data_indication(uint16_t conn_handle, uint16_t val_handle, uint8_t *data, size_t len, const char *description) {
    if (conn_handle == BLE_HS_CONN_HANDLE_NONE) {
        ESP_LOGE(BLE_TAG, "No active connection to send indication for %s", description);
        return;
    }
    
    struct os_mbuf *om = ble_hs_mbuf_from_flat(data, len);
    if (om == NULL) {
        ESP_LOGE(BLE_TAG, "Failed to allocate memory for indication: %s", description);
        return;
    }

    int rc = ble_gatts_indicate_custom(conn_handle, val_handle, om);
    if (rc != 0) {
        ESP_LOGE(BLE_TAG, "Failed to send indication for %s, error: %d", description, rc);
        // os_mbuf_free_chain(om);
    } else {
        ESP_LOGI(BLE_TAG, "Sent indication: %s", description);
    }
}


void wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        ESP_LOGI(WIFI_TAG, "WiFi STA Start - attempting to connect");
        wifi_connecting = true;
        esp_wifi_connect();
    }else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGI(WIFI_TAG, "WiFi STA Disconnected - reconnecting");
        auto_reconnect_pending = true;
       // esp_wifi_connect();
       last_auto_reconnect_time = xTaskGetTickCount();
        wifi_connected = false;
        wifi_connecting = false;
        connected_to_internet = false;  // <-- This was missing!
        connected_internet = false; // Reset the internet connection status
        if (ble_connected ) {
            uint8_t indicate_data[] = {0x04, 0x00};
            send_data_indication(conn_handle, rw_char_val_handle, indicate_data, sizeof(indicate_data), "0x04");
            // ble_gatts_indicate_custom(conn_handle, rw_char_val_handle, om);
            // ESP_LOGI(TAG, "Indication sent: Wi-Fi disconnected");

            uint8_t internet_indicate_data[] = {0x06, 0x00};
            send_data_indication(conn_handle, rw_char_val_handle, internet_indicate_data, sizeof(internet_indicate_data), " (0x02)");
            // ble_gatts_indicate_custom(conn_handle, rw_char_val_handle, om);
            // ESP_LOGI(TAG, "Indication sent: Internet disconnected");
        // xEventGroupSetBits(event_group, WIFI_FAIL_BIT);
        }
   
   }else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_CONNECTED) {
        ESP_LOGI(TAG, "Wi-Fi Connected");
        wifi_connected = true;
        auto_reconnect_pending = false;
        wifi_connecting = false;
       internet_check_requested = true;
        if ( ble_connected ) {
            uint8_t indicate_data[] = {0x04, 0x01};
            send_data_indication(conn_handle, rw_char_val_handle, indicate_data, sizeof(indicate_data), "WiFi DISCONNECTED (0x04)");
            //ble_gatts_indicate_custom(conn_handle, rw_char_val_handle, om);
            // ESP_LOGI(TAG, "Indication sent: Wi-Fi connected");
        }
    }
    else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(WIFI_TAG, "WiFi Connected - Got IP: " IPSTR, IP2STR(&event->ip_info.ip));
        wifi_status_requested = true;
        connected_to_internet = check_internet_status(); // Do it immediately
        if( ble_connected ){
        uint8_t indicate_data[] = {0x06, connected_to_internet ? 0x01 : 0x00};
        send_data_indication(conn_handle, rw_char_val_handle, indicate_data,sizeof(indicate_data), "WiFi scan complete (0x01)");
        //ble_gatts_indicate_custom(conn_handle, rw_char_val_handle, om);
        ESP_LOGI(TAG, "Indication sent: Internet %s", connected_to_internet ? "ACTIVE" : "INACTIVE");
        }
            
    }
}
 

static bool wifi_initialized = false;
void wifi_init(void) {
    wifi_initialized=true;
    event_group = xEventGroupCreate();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));

    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL));
   
    wifi_config_t wifi_config = {
    .sta = {
        .threshold.authmode = WIFI_AUTH_WPA2_PSK,
    },
    };
 
    strncpy((char *)wifi_config.sta.ssid, selected_ssid, sizeof(wifi_config.sta.ssid));
    strncpy((char *)wifi_config.sta.password, selected_pass, sizeof(wifi_config.sta.password));

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    // ESP_ERROR_CHECK(esp_wifi_set_auto_connect(true));
    ESP_ERROR_CHECK(esp_wifi_start());
    // ESP_ERROR_CHECK(esp_wifi_connect());
    
    ESP_LOGI(TAG, "WiFi initialization complete.");
}


void wifi_scan() {
    wifi_scan_in_progress = true;

    wifi_mode_t mode;
    esp_err_t err = esp_wifi_get_mode(&mode);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to get Wi-Fi mode: %s", esp_err_to_name(err));
        wifi_scan_in_progress = false;
        return;
    }

    if (mode != WIFI_MODE_STA && mode != WIFI_MODE_APSTA) {
        ESP_LOGW(TAG, "Skipping scan: invalid Wi-Fi mode");
        wifi_scan_in_progress = false;
        return;
    }

    wifi_scan_config_t scan_config = {
        .ssid = NULL,
        .bssid = NULL,
        .channel = 0,
        .show_hidden = false,
        .scan_type = WIFI_SCAN_TYPE_PASSIVE,
        .scan_time.passive = 120
    };

    ESP_LOGI(TAG, "Starting WiFi scan...");

    err = esp_wifi_set_bandwidth(ESP_IF_WIFI_STA, WIFI_BW_HT40);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Failed to set bandwidth: %s", esp_err_to_name(err));
    }

    err = esp_wifi_scan_start(&scan_config, true);  // blocking
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Scan start failed: %s", esp_err_to_name(err));
        wifi_scan_in_progress = false;
        return;
    }

    err = esp_wifi_scan_get_ap_num(&ap_count);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to get AP count: %s", esp_err_to_name(err));
        valid_ssid_count = 0;
        wifi_scan_in_progress = false;
        return;
    }

    err = esp_wifi_scan_get_ap_records(&ap_count, ap_records);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to get AP records: %s", esp_err_to_name(err));
        valid_ssid_count = 0;
        wifi_scan_in_progress = false;
        return;
    }

    if (ap_count == 0) {
        ESP_LOGI(TAG, "No WiFi networks found");
        valid_ssid_count = 0;
        wifi_scan_in_progress = false;
        return;
    }

    valid_ssid_count = 0;
    for (int i = 0; i < ap_count; i++) {
        char *current_ssid = (char *)ap_records[i].ssid;
        bool is_duplicate = false;

        for (int j = 0; j < i; j++) {
            if (strcmp(current_ssid, (char *)ap_records[j].ssid) == 0) {
                is_duplicate = true;
                break;
            }
        }

        if (!is_duplicate) {
            valid_ssid_indices[valid_ssid_count] = i;
            ESP_LOGI(TAG, "[%d] %s", valid_ssid_count + 1, ap_records[i].ssid);
            valid_ssid_count++;
        }
    }

    ssid_read_index = 0;
    wifi_scan_in_progress = false;
}

bool check_internet_status() {
    // Fast fail if WiFi is not connected
    if (!wifi_connected) {
        return false;
    }
    
    // Multiple reliable IP addresses
    const char* test_ips[] = {
        "8.8.8.8",       // Google DNS - very reliable
        "1.1.1.1",       // Cloudflare DNS - fast and reliable
        "208.67.222.222" // OpenDNS - good fallback
    };
    const int port = 53;  // DNS port - rarely blocked
    const int timeout_sec = 3;
    
    for (int i = 0; i < 3; i++) {
        struct sockaddr_in dest_addr;
        memset(&dest_addr, 0, sizeof(dest_addr));
        dest_addr.sin_family = AF_INET;
        dest_addr.sin_port = htons(port);
        dest_addr.sin_addr.s_addr = inet_addr(test_ips[i]);
        
        int sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock < 0) {
            continue; // Try next IP
        }
        
        // Set socket to non-blocking
        int flags = fcntl(sock, F_GETFL, 0);
        fcntl(sock, F_SETFL, flags | O_NONBLOCK);
        
        // Attempt connection
        int result = connect(sock, (struct sockaddr *)&dest_addr, sizeof(dest_addr));
        
        if (result == 0) {
            // Connected immediately
            close(sock);
            return true;
        } else if (errno == EINPROGRESS) {
            // Connection in progress - wait with timeout
            fd_set write_fds, error_fds;
            struct timeval timeout = {.tv_sec = timeout_sec, .tv_usec = 0};
            
            FD_ZERO(&write_fds);
            FD_ZERO(&error_fds);
            FD_SET(sock, &write_fds);
            FD_SET(sock, &error_fds);
            
            int select_result = select(sock + 1, NULL, &write_fds, &error_fds, &timeout);
            
            if (select_result > 0 && FD_ISSET(sock, &write_fds) && !FD_ISSET(sock, &error_fds)) {
                // Verify connection succeeded
                int error;
                socklen_t len = sizeof(error);
                if (getsockopt(sock, SOL_SOCKET, SO_ERROR, &error, &len) == 0 && error == 0) {
                    close(sock);
                    return true;
                }
            }
        }
        
        close(sock);
    }
    
    return false; // All attempts failed
}




// bool auto_reconnect_pending = false;


void conn_status(){
    if(check_internet_status()){
        connected_internet = true;
        ESP_LOGI(TAG, "Internet connection is active");
    }else{
        connected_internet = false;
        ESP_LOGI(TAG, "Internet connection is inactive");
    }
}

void wifi_loop() {
    // 1. Handle Wi-Fi status request (0x05)
    if (wifi_status_requested) {
        wifi_status_requested = false;

        uint8_t indicate_data[40] = {0};
        indicate_data[0] = 0x05;
        indicate_data[1] = wifi_connected ? 0x01 : 0x00;

        if (wifi_connected && strlen(selected_ssid) > 0) {
            size_t ssid_len = strlen(selected_ssid);
            ssid_len = ssid_len > 37 ? 37 : ssid_len;
            memcpy(indicate_data + 2, selected_ssid, ssid_len);
        }

        if (ble_connected) {
            send_data_indication(conn_handle, rw_char_val_handle, indicate_data, sizeof(indicate_data), "WiFi status (0x05)");
        }
    }


    // 3. Handle manual Wi-Fi reconnect
    if (wifi_reconnect_requested) {
        wifi_reconnect_requested = false;
        auto_reconnect_pending = false;

        if (wifi_connecting) {
            ESP_LOGW(BLE_TAG, "Cancelling in-progress Wi-Fi connect");
            esp_wifi_disconnect();
            vTaskDelay(pdMS_TO_TICKS(100));
            wifi_connecting = false;
        }

        wifi_config_t wifi_config = {0};
        strncpy((char *)wifi_config.sta.ssid, selected_ssid, sizeof(wifi_config.sta.ssid));
        strncpy((char *)wifi_config.sta.password, selected_pass, sizeof(wifi_config.sta.password));
        wifi_config.sta.ssid[sizeof(wifi_config.sta.ssid) - 1] = '\0';
        wifi_config.sta.password[sizeof(wifi_config.sta.password) - 1] = '\0';

        if (wifi_connected) {
            esp_wifi_disconnect();
            vTaskDelay(pdMS_TO_TICKS(100));
            wifi_connected = false;
        }

        ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_STA, &wifi_config));

        esp_err_t err = esp_wifi_connect();
        if (err == ESP_OK) {
            wifi_connecting = true;
            ESP_LOGI(TAG, "Manual Wi-Fi connect initiated");
        } else {
            ESP_LOGE(TAG, "Manual connect failed: %s", esp_err_to_name(err));
        }
    }

    // 4. Handle on-demand internet status request (0x06)
    if (internet_status) {
        internet_status = false;

        uint8_t indicate_data[2] = {0x06, connected_internet ? 0x01 : 0x00};

        if (ble_connected) {
            send_data_indication(conn_handle, rw_char_val_handle, indicate_data, sizeof(indicate_data), "Internet status (0x06)");
        }

        ESP_LOGI(BLE_TAG, "Returned cached internet status: %s", connected_internet ? "ACTIVE" : "INACTIVE");
    }

    // 5. Periodically check internet status (every 30 seconds)
    static TickType_t last_check_time = 0;
    static bool previous_internet_status = false;
    TickType_t now = xTaskGetTickCount();

    if (wifi_connected && (now - last_check_time > pdMS_TO_TICKS(30000))) {
        last_check_time = now;

        conn_status();  // sets connected_internet
        bool current_status = connected_internet;

        if (current_status != previous_internet_status) {
            previous_internet_status = current_status;

            if (ble_connected) {
                uint8_t indicate_data[2] = {0x06, current_status ? 0x01 : 0x00};
                send_data_indication(conn_handle, rw_char_val_handle, indicate_data, sizeof(indicate_data), "Internet status change (0x06)");
            }
        }
    }

    // 6. Auto-reconnect (every 20 sec if needed)
    static TickType_t last_auto_reconnect_time = 0;
    TickType_t now2 = xTaskGetTickCount();

    if (!wifi_connected &&
        strlen(selected_ssid) > 0 && strlen(selected_pass) > 0 &&
        (now2 - last_auto_reconnect_time > pdMS_TO_TICKS(20000))) {
        wifi_scan_requested = false;
        ESP_LOGI(BLE_TAG, "Attempting auto-reconnect to saved Wi-Fi: %s", selected_ssid);

        wifi_config_t wifi_config = {0};
        strncpy((char *)wifi_config.sta.ssid, selected_ssid, sizeof(wifi_config.sta.ssid));
        strncpy((char *)wifi_config.sta.password, selected_pass, sizeof(wifi_config.sta.password));
        wifi_config.sta.ssid[sizeof(wifi_config.sta.ssid) - 1] = '\0';
        wifi_config.sta.password[sizeof(wifi_config.sta.password) - 1] = '\0';

        ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_STA, &wifi_config));

        esp_err_t err = esp_wifi_connect();
        // wifi_status_requested = true;
        if (err == ESP_OK) {
            // wifi_connecting = true;
        } else {
            ESP_LOGW(BLE_TAG, "Auto-reconnect failed: %s", esp_err_to_name(err));
        }

        last_auto_reconnect_time = now2;
    }


    // 2. Handle Wi-Fi scan request (0x01)
    if (wifi_scan_requested) {
        uint8_t temp_wifi_connecting = wifi_connecting;
        wifi_connecting = false;
        if (wifi_connecting) {
            ESP_LOGW(BLE_TAG, "Deferring scan: reconnect in progress");
        } else {
            ESP_LOGI(TAG, "Wi-Fi scan requested.");
            wifi_scan();
            wifi_scan_requested = false;
            wifi_scan_done = true;

            uint8_t indicate_data[20] = {0};
            indicate_data[0] = 0x01;
            indicate_data[1] = ap_count & 0xFF;

            if (ble_connected) {
                send_data_indication(conn_handle, rw_char_val_handle, indicate_data, sizeof(indicate_data), "WiFi scan complete (0x01)");
            }

            wifi_connecting = temp_wifi_connecting;
        }
    }

}



// void wifi_loop() {
//    conn_status();
//     if(wifi_status_requested){
//         wifi_status_requested=false;
//          uint8_t indicate_data[40] = {0};
//             indicate_data[0] = 0x05;
//             indicate_data[1] = wifi_connected ? 0x01 : 0x00;
//              if (wifi_connected && strlen(selected_ssid) >0) {
//                 size_t ssid_len = strlen(selected_ssid);
//                 ssid_len = ssid_len > 37 ? 37 : ssid_len;
//                 memcpy(indicate_data + 2, selected_ssid, ssid_len);
//             } 
//             if( ble_connected ){
//             send_data_indication(conn_handle, rw_char_val_handle, indicate_data,sizeof(indicate_data), "WiFi status");
//             }
//     }
//     // if (wifi_scan_requested) {
          
//     //     ESP_LOGI(TAG, "Wi-Fi scan requested.");
//     //         if (wifi_connecting) {
//     //             ESP_LOGW(BLE_TAG, "Deferring scan: reconnect or scan in progress");
//     //             // DON'T clear wifi_scan_requested — it will retry on next loop
//     //             return;
//     //         }
//     //     wifi_scan(); // Perform the scan
//     //     wifi_scan_requested = false; // Reset the flag
//     //     wifi_scan_done = true; // Mark scan as done
        
//     //     // Send the indication
//     //     uint8_t indicate_data[20] = {0};
//     //     indicate_data[0] = 0x01;
//     //     indicate_data[1] = ap_count & 0xFF; // Use updated ap_count
//     //     if( ble_connected ){
//     //     send_data_indication(conn_handle, rw_char_val_handle, indicate_data, sizeof(indicate_data), "WiFi scan complete (0x01)");
//     //     }
//     // }
//     if (wifi_scan_requested) {
//     if (wifi_connecting) {
//         ESP_LOGW(BLE_TAG, "Deferring scan: reconnect in progress");
        
//         // Do NOT clear wifi_scan_requested — it'll retry next loop
//     } else {
//         ESP_LOGI(TAG, "Wi-Fi scan requested.");
//         wifi_scan(); // Perform the scan
//         wifi_scan_requested = false; // Reset the flag
//         wifi_scan_done = true;

//         // Send indication
//         uint8_t indicate_data[20] = {0};
//         indicate_data[0] = 0x01;
//         indicate_data[1] = ap_count & 0xFF;
//         if (ble_connected) {
//             send_data_indication(conn_handle, rw_char_val_handle, indicate_data, sizeof(indicate_data), "WiFi scan complete (0x01)");
//         }
//     }
// }
//     if (wifi_reconnect_requested) {
//             wifi_reconnect_requested = false;

//             // ✅ 1. Cancel auto-reconnect and ongoing connection
//             auto_reconnect_pending = false;

//             if (wifi_connecting) {
//                 ESP_LOGW(BLE_TAG, "Cancelling in-progress Wi-Fi connect");
//                 esp_wifi_disconnect();  // Cancel in-progress connect attempt
//                 vTaskDelay(pdMS_TO_TICKS(100));  // Let it settle
//                 wifi_connecting = false;
//             }

//             // ✅ 2. Prepare new config
//             wifi_config_t wifi_config = {0};
//             strncpy((char *)wifi_config.sta.ssid, selected_ssid, sizeof(wifi_config.sta.ssid));
//             strncpy((char *)wifi_config.sta.password, selected_pass, sizeof(wifi_config.sta.password));
//             wifi_config.sta.ssid[sizeof(wifi_config.sta.ssid) - 1] = '\0';
//             wifi_config.sta.password[sizeof(wifi_config.sta.password) - 1] = '\0';

//             // ✅ 3. Force disconnect if still connected
//             if (wifi_connected) {
//                 esp_wifi_disconnect();
//                 vTaskDelay(pdMS_TO_TICKS(100));  // Allow time to process disconnect
//                 wifi_connected = false;
//             }

//             // ✅ 4. Apply config and connect
//             ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_STA, &wifi_config));

//             esp_err_t err = esp_wifi_connect();
//             if (err == ESP_OK) {
//                 wifi_connecting = true;
//                 ESP_LOGI(TAG, "Manual Wi-Fi connect initiated");
//             } else {
//                 ESP_LOGE(TAG, "Manual connect failed: %s", esp_err_to_name(err));
//             }
//          }


//     if(internet_status){
//        internet_status=false;
//                 // Immediately return current status without triggering async check
//                 uint8_t indicate_data[2] = {0};
//                 indicate_data[0] = 0x06;
                
//                 // CRITICAL FIX: Check WiFi status first
//                 if (!wifi_connected && ble_connected ) {
//                     connected_to_internet = false;
//                     indicate_data[1] = 0x00;
//                 } else {
//                     // Trigger async check for next time, but return current status now
//                     internet_check_requested = true;
//                         // if(internet_check_requested){
//                         //         internet_check_requested=false;
//                         //         if(check_internet_status()){
//                         //         ESP_LOGE(TAG,"ACTIVE");
//                         //         connected_to_internet=true;
//                         //     } else{
//                         //         ESP_LOGE(TAG,"INACTIVE");
//                         //         connected_to_internet=false;
//                         //     }// Function should return bool
//                         //     }
//                     indicate_data[1] = connected_to_internet ? 0x01 : 0x00;
//                 }
//                 if(ble_connected ){
//                 send_data_indication(conn_handle, rw_char_val_handle, indicate_data, sizeof(indicate_data), "(0x06)");
//                 }

    
//               ESP_LOGI(BLE_TAG, "Returned internet status: %s", (indicate_data[1] ? "ACTIVE" : "INACTIVE"));

//     }

//     static bool previous_internet_status = false;
//     static TickType_t last_check_time = 0;
//     TickType_t now = xTaskGetTickCount();

//     if (wifi_connected && (now - last_check_time > pdMS_TO_TICKS(10000))) {
//         last_check_time = now;
//         bool current_status = check_internet_status();

//         if (current_status != previous_internet_status) {
//             previous_internet_status = current_status;
//             connected_to_internet = current_status;
//             if( ble_connected ){
//             uint8_t indicate_data[2] = {0x06, current_status ? 0x01 : 0x00};
//             send_data_indication(conn_handle, rw_char_val_handle, indicate_data,sizeof(indicate_data), "internet status 0x06");
//             }
//         }
//     }

//     // 5. Auto-reconnect (every 30 sec if Wi-Fi is lost and no new SSID is selected)
//     TickType_t now2 = xTaskGetTickCount();  // ✅ This is correct inside a function

// if (!wifi_connected && !wifi_scan_requested && !wifi_scan_in_progress &&
//     strlen(selected_ssid) > 0 && strlen(selected_pass) > 0 &&
//     auto_reconnect_pending && !wifi_connecting &&
//     (now2 - last_auto_reconnect_time > pdMS_TO_TICKS(20000))) {

//     ESP_LOGI(BLE_TAG, "Attempting auto-reconnect to saved Wi-Fi: %s", selected_ssid);
//     // wifi_status_requested=true;
//     wifi_config_t wifi_config = {0};
//     strncpy((char *)wifi_config.sta.ssid, selected_ssid, sizeof(wifi_config.sta.ssid));
//     strncpy((char *)wifi_config.sta.password, selected_pass, sizeof(wifi_config.sta.password));
//     wifi_config.sta.ssid[sizeof(wifi_config.sta.ssid)-1] = '\0';
//     wifi_config.sta.password[sizeof(wifi_config.sta.password)-1] = '\0';

//     ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_STA, &wifi_config));

//     esp_err_t err = esp_wifi_connect();
//     wifi_status_requested=true;
//     if (err == ESP_OK) {
//         wifi_connecting = true;
//     } else {
//         ESP_LOGW(TAG, "Auto-reconnect failed: %s", esp_err_to_name(err));
//     }

//     last_auto_reconnect_time = now2;
// }

// }