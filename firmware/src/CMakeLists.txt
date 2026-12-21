
# idf_component_register(SRCS "main.c" "dht22.c" "wifi_manager.c" "mqtt_manager.c"
#                     INCLUDE_DIRS "."
#                     REQUIRES mqtt tcp_transport)

# idf_component_register(SRCS "main.c" "dht22.c" "wifi_manager.c" "mqtt_manager.c"
#                     INCLUDE_DIRS "."
#                     REQUIRES mqtt tcp_transport
#                     EMBED_TXTFILES "hivemq_ca.pem")

# idf_component_register(SRCS "main.c" "dht22.c" "wifi_manager.c" "mqtt_manager.c"
#                     INCLUDE_DIRS "."
#                     REQUIRES mqtt tcp_transport
#                     EMBED_FILES "hivemq_ca.pem")

# idf_component_register(SRCS "main.c" "dht22.c" "wifi_manager.c" "mqtt_manager.c"
#                     INCLUDE_DIRS "."
#                     REQUIRES mqtt tcp_transport
#                     EMBED_FILES "hivemq_ca.pem")

idf_component_register(SRCS "main.c" "dht22.c" "wifi_manager.c" "mqtt_manager.c"
                    INCLUDE_DIRS "."
                    REQUIRES mqtt tcp_transport esp-tls)