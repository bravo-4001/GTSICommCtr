    
#include "driver/gptimer.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/gpio.h"
#include "CAN.h"
#include "../../main/main.h"

typedef struct {
    uint64_t event_count;
} timer_event_t;

// Timer callback function (called every 1 ms)
static bool IRAM_ATTR timer_1_ms_cb(gptimer_handle_t timer, const gptimer_alarm_event_data_t *edata, void *user_ctx) {
    if (can_task_handler != NULL) {
        xTaskNotifyGive(can_task_handler);
    }
    return true;
}

void timer_init(void){

    gpio_config_t io_conf = {
        .pin_bit_mask = 1ULL << 5, // Bitmask for the pin
        .mode = GPIO_MODE_OUTPUT,                // Set as output mode
        .pull_up_en = GPIO_PULLUP_DISABLE,       // No pull-up
        .pull_down_en = GPIO_PULLDOWN_DISABLE,   // No pull-down
        .intr_type = GPIO_INTR_DISABLE           // No interrupt
    };
    gpio_config(&io_conf);
    gptimer_handle_t gptimer = NULL;
    gptimer_config_t timer_config = {
        .clk_src = GPTIMER_CLK_SRC_DEFAULT,
        .direction = GPTIMER_COUNT_UP,
        .resolution_hz = 1000000, // 1 tick = 1 us
    };
    ESP_ERROR_CHECK(gptimer_new_timer(&timer_config, &gptimer));

    gptimer_event_callbacks_t cbs = {
        .on_alarm = timer_1_ms_cb,
    };
    ESP_ERROR_CHECK(gptimer_register_event_callbacks(gptimer, &cbs, NULL));

    ESP_ERROR_CHECK(gptimer_enable(gptimer));

    // Set alarm to fire every 1 ms (1000 us) with auto-reload
    gptimer_alarm_config_t alarm_config = {
        .reload_count = 0,
        .alarm_count = 1000,  // 1 ms = 1000 us
        .flags.auto_reload_on_alarm = true,
    };
    ESP_ERROR_CHECK(gptimer_set_alarm_action(gptimer, &alarm_config));
    xTaskCreatePinnedToCore(can_task, "can_task", 4096, NULL, 5, &can_task_handler, 1);
    ESP_ERROR_CHECK(gptimer_start(gptimer));
    
}