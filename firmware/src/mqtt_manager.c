#include "mqtt_manager.h"
#include "mqtt_client.h"
#include "esp_log.h"
#include "esp_crt_bundle.h"

static const char *TAG = "MQTT_MANAGER";
static esp_mqtt_client_handle_t client = NULL;
static bool is_connected = false;

static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data) {
    esp_mqtt_event_handle_t event = event_data;
    switch ((esp_mqtt_event_id_t)event_id) {
        case MQTT_EVENT_CONNECTED:
            ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED: Broker link established.");
            is_connected = true;
            break;
        case MQTT_EVENT_DISCONNECTED:
            ESP_LOGW(TAG, "MQTT_EVENT_DISCONNECTED: Retrying broker link...");
            is_connected = false;
            break;
        case MQTT_EVENT_PUBLISHED:
            ESP_LOGI(TAG, "MQTT_EVENT_PUBLISHED, msg_id=%d", event->msg_id);
            break;
        case MQTT_EVENT_ERROR:
            ESP_LOGE(TAG, "MQTT_EVENT_ERROR Occurred.");
            if (event->error_handle) {
                ESP_LOGE(TAG, "TLS error: 0x%x, connect return code: %d",
                         event->error_handle->esp_tls_last_esp_err,
                         event->error_handle->connect_return_code);
            }
            break;
        default:
            break;
    }
}

void mqtt_app_start(const char* broker_uri, const char* username, const char* password) {
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = broker_uri,
        .broker.verification.crt_bundle_attach = esp_crt_bundle_attach,
        .credentials.username = username,
        .credentials.authentication.password = password,
    };

    client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(client);
}

void mqtt_publish_telemetry(const char* topic, const char* json_payload) {
    if (client != NULL && is_connected) {
        int msg_id = esp_mqtt_client_publish(client, topic, json_payload, 0, 1, 0);
        ESP_LOGI(TAG, "Payload queued, msg_id=%d", msg_id);
    } else {
        ESP_LOGW(TAG, "Cannot publish telemetry: Client disconnected from broker.");
    }
}