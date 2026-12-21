#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

/**
 * @brief Initializes the underlying TCP/IP stack, registers events, and connects to Wi-Fi.
 * Blocks execution until an IP address is securely leased from the DHCP server.
 */
void wifi_init_sta(void);

#endif // WIFI_MANAGER_H