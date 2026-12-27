#pragma once

#include <libnm/NetworkManager.h>

#include "wifi-security.h"

G_BEGIN_DECLS

/* Builds a new Wi-Fi connection profile for an open, OWE, WPA-PSK, WPA2-PSK,
 * WPA3-SAE or WPA2/WPA3 transition network. Returns NULL when the SSID is
 * empty, the security type is unsupported for new connections, or the
 * passphrase is invalid. The returned connection is owned by the caller. */
NMConnection *reichwifi_connection_build(GBytes *ssid,
                                         ReichwifiSecurity security,
                                         const char *password,
                                         gboolean hidden,
                                         gboolean autoconnect);

G_END_DECLS
