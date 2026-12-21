#ifndef MQTT_MANAGER_H
#define MQTT_MANAGER_H

void mqtt_app_start(const char* broker_uri, const char* username, const char* password);
void mqtt_publish_telemetry(const char* topic, const char* json_payload);

#endif // MQTT_MANAGER_H