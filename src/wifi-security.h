#pragma once

#include <glib.h>
#include <libnm/NetworkManager.h>

G_BEGIN_DECLS

typedef enum {
    REICHWIFI_SECURITY_UNKNOWN = 0,
    REICHWIFI_SECURITY_OPEN,
    REICHWIFI_SECURITY_OWE,
    REICHWIFI_SECURITY_WEP,
    REICHWIFI_SECURITY_WPA,
    REICHWIFI_SECURITY_WPA2,
    REICHWIFI_SECURITY_WPA3,
    REICHWIFI_SECURITY_WPA2_WPA3,
    REICHWIFI_SECURITY_ENTERPRISE
} ReichwifiSecurity;

ReichwifiSecurity reichwifi_security_classify(NM80211ApFlags ap_flags,
                                              NM80211ApSecurityFlags wpa_flags,
                                              NM80211ApSecurityFlags rsn_flags);
const char       *reichwifi_security_label(ReichwifiSecurity security);
gboolean          reichwifi_security_needs_password(ReichwifiSecurity security);
gboolean          reichwifi_security_supported_for_new(ReichwifiSecurity security);
const char       *reichwifi_security_key_mgmt(ReichwifiSecurity security);
gboolean          reichwifi_security_password_valid(ReichwifiSecurity security,
                                                    const char *password);

G_END_DECLS
