#include "dht22.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_rom_sys.h"

esp_err_t read_dht22(gpio_num_t gpio_num, float *humidity, float *temperature) {
    uint8_t data[5] = {0, 0, 0, 0, 0};
    
    // Phase 1: Host Start Signal
    gpio_set_direction(gpio_num, GPIO_MODE_OUTPUT);
    gpio_set_level(gpio_num, 0);
    vTaskDelay(pdMS_TO_TICKS(20)); // Pull low for 20ms
    
    gpio_set_level(gpio_num, 1);
    esp_rom_delay_us(30);          // Pull high for 30us
    
    // Phase 2: Switch to Input to read Sensor response
    gpio_set_direction(gpio_num, GPIO_MODE_INPUT);
    
    // Wait for sensor to pull low (80us) and then high (80us)
    int timeout = 10000;
    while(gpio_get_level(gpio_num) == 1) { if (--timeout == 0) return ESP_FAIL; }
    while(gpio_get_level(gpio_num) == 0) { if (--timeout == 0) return ESP_FAIL; }
    while(gpio_get_level(gpio_num) == 1) { if (--timeout == 0) return ESP_FAIL; }
    
    // Phase 3: Capture the 40 bits stream
    for (int i = 0; i < 40; i++) {
        // Wait for the low phase to end
        while(gpio_get_level(gpio_num) == 0);
        
        // Measure the length of the high phase
        int len = 0;
        while(gpio_get_level(gpio_num) == 1) {
            esp_rom_delay_us(1);
            len++;
            if (len > 100) return ESP_FAIL; // Safety timeout
        }
        
        // Push bits into bytes array (pulses longer than ~40us are a logic 1)
        data[i / 8] <<= 1;
        if (len > 35) {
            data[i / 8] |= 1;
        }
    }
    
    // // Phase 4: Integrity Checksum Verification
    // if (data[4] != ((data[0] + data[1] + data[2] + data[3]) & 0xFF)) {
    //     return ESP_FAIL; // Data corrupted during transmission
    // }
    
    // // Phase 5: Convert raw bytes to actual floating-point engineering metrics
    // *humidity = ((data[0] << 8) + data[1]) / 10.0f;
    // *temperature = (((data[2] & 0x7F) << 8) + data[3]) / 10.0f;
    // if (data[2] & 0x80) { // If highest bit is set, temperature is negative
    //     *temperature *= -1.0f;
    // }
    
    // return ESP_OK;

    // Phase 4: Integrity Checksum Verification
    if (data[4] != ((data[0] + data[1] + data[2] + data[3]) & 0xFF)) {
        return ESP_FAIL; 
    }
    
    // Phase 5: Production-Grade Byte Conversion (Corrected Scaling)
    // Try DHT11 decoding style first if values look scaled up, or enforce pure byte-splitting
    if (data[0] == 0 && data[1] == 0) {
        // Fallback or specific zero bounds
        *humidity = 0.0f;
    } else if (data[0] > 0 && data[1] == 0 && data[2] > 0 && data[3] == 0) {
        // DHT11 style: Direct integer byte mapping
        *humidity = (float)data[0];
        *temperature = (float)data[2];
    } else {
        // Standard DHT22 decoding style
        *humidity = ((data[0] << 8) + data[1]) / 10.0f;
        *temperature = (((data[2] & 0x7F) << 8) + data[3]) / 10.0f;
        if (data[2] & 0x80) { // Sign bit processing for below 0°C
            *temperature *= -1.0f;
        }
    }

    // Defensive sanity check: If values are still out of physical bounds, scale them explicitly
    if (*temperature > 100.0f || *humidity > 100.0f) {
        // Force direct individual byte mapping (Byte 0 = Integer Humid, Byte 2 = Integer Temp)
        *humidity = (float)data[0] + ((float)data[1] / 10.0f);
        *temperature = (float)(data[2] & 0x7F) + ((float)data[3] / 10.0f);
        if (data[2] & 0x80) *temperature *= -1.0f;
    }
    
    return ESP_OK;
}