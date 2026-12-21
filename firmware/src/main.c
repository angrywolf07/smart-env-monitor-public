#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_timer.h" // Used for monotonic time sampling (ts)

// System Interfaces Architecture
#include "dht22.h" 
#include "wifi_manager.h"
#include "mqtt_manager.h"

#define DHT22_GPIO_PIN    GPIO_NUM_22   
#define SAMPLE_DELAY_MS   30000         

#define THERMAL_CALIBRATION_OFFSET   -4.5f
#include "secrets.h"
_Static_assert(sizeof(MQTT_HOST) > 1 && sizeof(MQTT_USERNAME) > 1 && sizeof(MQTT_PASSWORD) > 1, "Configure MQTT credentials");
#define TELEMETRY_TOPIC              "smart_monitor/weather"

static const char *TAG = "ENV_MONITOR_MCU";

void telemetry_sensor_task(void *pvParameters) {
    float temperature = 0.0f;
    float humidity = 0.0f;
    char json_buffer[256];

    while (1) {
        ESP_LOGI(TAG, "Scanning communication lines on GPIO %d...", DHT22_GPIO_PIN);
        
        if (read_dht22(DHT22_GPIO_PIN, &humidity, &temperature) == ESP_OK) {
            float calibrated_temp = temperature + THERMAL_CALIBRATION_OFFSET;
            
            ESP_LOGI(TAG, "Metrics Captured -> Raw Temp: %.1f°C | Calibrated: %.1f°C | Humidity: %.1f%%", 
                     temperature, calibrated_temp, humidity);

            // Fetch high-resolution timestamp since boot in milliseconds for JSON "ts" property
            int64_t timestamp_ms = esp_timer_get_time() / 1000;

            // Enforce the precise professional JSON format contract requested
            snprintf(json_buffer, sizeof(json_buffer), 
                     "{\"device\":\"esp32\", \"temp\":%.1f, \"humidity\":%.1f, \"ts\":%lld}", 
                     calibrated_temp, humidity, timestamp_ms);

            // Dispatch payload out asynchronously over the wireless thread interface
            mqtt_publish_telemetry(TELEMETRY_TOPIC, json_buffer);

        } else {
            ESP_LOGE(TAG, "Checksum integrity failure or timeout. Sensor data dropped.");
        }

        vTaskDelay(pdMS_TO_TICKS(SAMPLE_DELAY_MS));
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "Bootstrapping Smart Environmental Monitor Workspace...");
    
    // Initialize NVS - Native storage required by WiFi stack driver
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Bootstrap network interfaces
    wifi_init_sta();
    mqtt_app_start("mqtts://" MQTT_HOST ":8883", MQTT_USERNAME, MQTT_PASSWORD);
    
    // Launch background task processing pipeline on isolated Application Core 1
    xTaskCreatePinnedToCore(telemetry_sensor_task, "telemetry_sensor_task", 4096, NULL, 5, NULL, 1);
}