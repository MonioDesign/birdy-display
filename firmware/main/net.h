/* The home Wi-Fi: join it, stay on it, and say why not when it can't. */
#pragma once

#include <stdbool.h>

typedef enum {
    NET_JOINING,     /* trying, or trying again */
    NET_CONNECTED,   /* has an address */
    NET_NOT_FOUND,   /* no network by that name in range (or not on 2.4 GHz) */
    NET_REFUSED,     /* found it, but it wouldn't let us in: most likely the password */
} net_state_t;

/* Start joining `ssid` (an empty password for an open network), retrying for as long as it takes. */
void net_start(const char *ssid, const char *password);
net_state_t net_state(void);
/* The address it was given, "192.168.1.40", or "" without one. */
const char *net_address(void);
