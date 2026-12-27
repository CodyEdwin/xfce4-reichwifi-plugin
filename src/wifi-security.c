#include "wifi-security.h"

#include <string.h>

#define WPA_PSK (NM_802_11_AP_SEC_KEY_MGMT_PSK)
#define WPA_SAE (NM_802_11_AP_SEC_KEY_MGMT_SAE)
#define WPA_OWE (NM_802_11_AP_SEC_KEY_MGMT_OWE | NM_802_11_AP_SEC_KEY_MGMT_OWE_TM)
#define WPA_ENTERPRISE \
    (NM_802_11_AP_SEC_KEY_MGMT_802_1X | NM_802_11_AP_SEC_KEY_MGMT_EAP_SUITE_B_192)
#define WPA_WEP_MASK \
    (NM_802_11_AP_SEC_PAIR_WEP40 | NM_802_11_AP_SEC_PAIR_WEP104 | \
     NM_802_11_AP_SEC_GROUP_WEP40 | NM_802_11_AP_SEC_GROUP_WEP104)

/* WPA2/WPA3 transition APs advertise both PSK and SAE in the RSN element. */
ReichwifiSecurity
reichwifi_security_classify(NM80211ApFlags ap_flags,
                            NM80211ApSecurityFlags wpa_flags,
                            NM80211ApSecurityFlags rsn_flags)
{
    const guint rsn = (guint) rsn_flags;
    const guint wpa = (guint) wpa_flags;

    if ((rsn & WPA_ENTERPRISE) != 0 || (wpa & WPA_ENTERPRISE) != 0)
        return REICHWIFI_SECURITY_ENTERPRISE;

    if ((rsn & WPA_SAE) != 0)
        return (rsn & WPA_PSK) != 0 ? REICHWIFI_SECURITY_WPA2_WPA3
                                    : REICHWIFI_SECURITY_WPA3;

    if ((rsn & WPA_PSK) != 0 || (wpa & WPA_PSK) != 0)
        return (rsn & WPA_PSK) != 0 ? REICHWIFI_SECURITY_WPA2
                                    : REICHWIFI_SECURITY_WPA;

    if ((rsn & WPA_OWE) != 0 || (wpa & WPA_OWE) != 0)
        return REICHWIFI_SECURITY_OWE;

    /* Some APs only advertise cipher bits or the privacy flag, mostly WEP. */
    if ((rsn & WPA_WEP_MASK) != 0 || (wpa & WPA_WEP_MASK) != 0)
        return REICHWIFI_SECURITY_WEP;

    if ((ap_flags & NM_802_11_AP_FLAGS_PRIVACY) != 0)
        return REICHWIFI_SECURITY_WEP;

    if (rsn != 0)
        return REICHWIFI_SECURITY_WPA2;

    if (wpa != 0)
        return REICHWIFI_SECURITY_WPA;

    return REICHWIFI_SECURITY_OPEN;
}

const char *
reichwifi_security_label(ReichwifiSecurity security)
{
    switch (security) {
    case REICHWIFI_SECURITY_OPEN:
        return "OPEN";
    case REICHWIFI_SECURITY_OWE:
        return "OWE";
    case REICHWIFI_SECURITY_WEP:
        return "WEP";
    case REICHWIFI_SECURITY_WPA:
        return "WPA";
    case REICHWIFI_SECURITY_WPA2:
        return "WPA2";
    case REICHWIFI_SECURITY_WPA3:
        return "WPA3";
    case REICHWIFI_SECURITY_WPA2_WPA3:
        return "WPA2/3";
    case REICHWIFI_SECURITY_ENTERPRISE:
        return "802.1X";
    case REICHWIFI_SECURITY_UNKNOWN:
    default:
        return "UNKNOWN";
    }
}

gboolean
reichwifi_security_needs_password(ReichwifiSecurity security)
{
    return security == REICHWIFI_SECURITY_WPA ||
           security == REICHWIFI_SECURITY_WPA2 ||
           security == REICHWIFI_SECURITY_WPA3 ||
           security == REICHWIFI_SECURITY_WPA2_WPA3;
}

gboolean
reichwifi_security_supported_for_new(ReichwifiSecurity security)
{
    switch (security) {
    case REICHWIFI_SECURITY_OPEN:
    case REICHWIFI_SECURITY_OWE:
    case REICHWIFI_SECURITY_WPA:
    case REICHWIFI_SECURITY_WPA2:
    case REICHWIFI_SECURITY_WPA3:
    case REICHWIFI_SECURITY_WPA2_WPA3:
        return TRUE;
    case REICHWIFI_SECURITY_UNKNOWN:
    case REICHWIFI_SECURITY_WEP:
    case REICHWIFI_SECURITY_ENTERPRISE:
    default:
        return FALSE;
    }
}

const char *
reichwifi_security_key_mgmt(ReichwifiSecurity security)
{
    switch (security) {
    case REICHWIFI_SECURITY_WPA:
    case REICHWIFI_SECURITY_WPA2:
    case REICHWIFI_SECURITY_WPA2_WPA3:
        return "wpa-psk";
    case REICHWIFI_SECURITY_WPA3:
        return "sae";
    case REICHWIFI_SECURITY_OWE:
        return "owe";
    case REICHWIFI_SECURITY_OPEN:
    case REICHWIFI_SECURITY_WEP:
    case REICHWIFI_SECURITY_ENTERPRISE:
    case REICHWIFI_SECURITY_UNKNOWN:
    default:
        return NULL;
    }
}

static gboolean
is_hex_passphrase(const char *password, gsize length)
{
    if (length != 64)
        return FALSE;

    for (gsize i = 0; i < length; i++) {
        if (!g_ascii_isxdigit(password[i]))
            return FALSE;
    }
    return TRUE;
}

gboolean
reichwifi_security_password_valid(ReichwifiSecurity security,
                                  const char *password)
{
    gsize length;

    if (!reichwifi_security_supported_for_new(security))
        return FALSE;

    if (!reichwifi_security_needs_password(security))
        return TRUE;

    if (password == NULL)
        return FALSE;

    length = strlen(password);
    if (security == REICHWIFI_SECURITY_WPA3)
        return length >= 8 && length <= 63;

    if (length == 64)
        return is_hex_passphrase(password, length);

    if (length < 8 || length > 63)
        return FALSE;

    for (gsize i = 0; i < length; i++) {
        const guchar c = (guchar) password[i];
        if (c < 0x20 || c == 0x7f)
            return FALSE;
    }
    return TRUE;
}
