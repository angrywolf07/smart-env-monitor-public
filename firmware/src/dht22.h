#ifndef DHT22_H
#define DHT22_H

#include "driver/gpio.h"

/**
 * @brief Reads temperature and humidity from a DHT22 sensor using microsecond hardware timers.
 * @param gpio_num The GPIO pin connected to the sensor data line.
 * @param humidity Pointer to float where humidity data will be stored.
 * @param temperature Pointer to float where temperature data will be stored.
 * @return esp_err_t ESP_OK on successful reading and checksum verification, ESP_FAIL otherwise.
 */
esp_err_t read_dht22(gpio_num_t gpio_num, float *humidity, float *temperature);

#endif // DHT22_H