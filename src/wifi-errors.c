#include "wifi-errors.h"

#include <string.h>

ReichwifiFailureKind
reichwifi_failure_from_state(NMActiveConnectionStateReason active_reason,
                             NMDeviceStateReason device_reason)
{
    switch (active_reason) {
    case NM_ACTIVE_CONNECTION_STATE_REASON_NO_SECRETS:
    case NM_ACTIVE_CONNECTION_STATE_REASON_LOGIN_FAILED:
        return REICHWIFI_FAILURE_AUTH;
    case NM_ACTIVE_CONNECTION_STATE_REASON_CONNECT_TIMEOUT:
    case NM_ACTIVE_CONNECTION_STATE_REASON_SERVICE_START_TIMEOUT:
        return REICHWIFI_FAILURE_TIMEOUT;
    case NM_ACTIVE_CONNECTION_STATE_REASON_CONNECTION_REMOVED:
        return REICHWIFI_FAILURE_REMOVED;
    case NM_ACTIVE_CONNECTION_STATE_REASON_IP_CONFIG_INVALID:
        return REICHWIFI_FAILURE_IP_CONFIG;
    default:
        break;
    }

    switch (device_reason) {
    case NM_DEVICE_STATE_REASON_NO_SECRETS:
    case NM_DEVICE_STATE_REASON_SUPPLICANT_DISCONNECT:
    case NM_DEVICE_STATE_REASON_SUPPLICANT_CONFIG_FAILED:
    case NM_DEVICE_STATE_REASON_SUPPLICANT_FAILED:
    case NM_DEVICE_STATE_REASON_SUPPLICANT_TIMEOUT:
        return REICHWIFI_FAILURE_AUTH;
    case NM_DEVICE_STATE_REASON_SSID_NOT_FOUND:
        return REICHWIFI_FAILURE_NOT_FOUND;
    case NM_DEVICE_STATE_REASON_IP_CONFIG_UNAVAILABLE:
    case NM_DEVICE_STATE_REASON_DHCP_START_FAILED:
    case NM_DEVICE_STATE_REASON_DHCP_ERROR:
    case NM_DEVICE_STATE_REASON_DHCP_FAILED:
        return REICHWIFI_FAILURE_IP_CONFIG;
    case NM_DEVICE_STATE_REASON_CONNECTION_REMOVED:
        return REICHWIFI_FAILURE_REMOVED;
    case NM_DEVICE_STATE_REASON_USER_REQUESTED:
        return REICHWIFI_FAILURE_CANCELLED;
    case NM_DEVICE_STATE_REASON_CONFIG_FAILED:
        return REICHWIFI_FAILURE_CONFIG;
    case NM_DEVICE_STATE_REASON_NONE:
    case NM_DEVICE_STATE_REASON_UNKNOWN:
    default:
        return REICHWIFI_FAILURE_UNKNOWN;
    }
}

gboolean
reichwifi_failure_is_auth(ReichwifiFailureKind kind)
{
    return kind == REICHWIFI_FAILURE_AUTH;
}

const char *
reichwifi_failure_message(ReichwifiFailureKind kind)
{
    switch (kind) {
    case REICHWIFI_FAILURE_AUTH:
        return "Authentication failed.";
    case REICHWIFI_FAILURE_NOT_FOUND:
        return "Network not found.";
    case REICHWIFI_FAILURE_IP_CONFIG:
        return "Could not obtain an IP address.";
    case REICHWIFI_FAILURE_REMOVED:
        return "Connection was removed.";
    case REICHWIFI_FAILURE_TIMEOUT:
        return "Connection timed out.";
    case REICHWIFI_FAILURE_CONFIG:
        return "Network configuration failed.";
    case REICHWIFI_FAILURE_CANCELLED:
        return "Connection cancelled.";
    case REICHWIFI_FAILURE_UNKNOWN:
    default:
        return "Connection failed.";
    }
}

gboolean
reichwifi_error_is_scan_too_soon(const GError *error)
{
    if (error == NULL || error->message == NULL)
        return FALSE;
    return strstr(error->message, "Scanning not allowed") != NULL ||
           strstr(error->message, "scanning not allowed") != NULL;
}

char *
reichwifi_error_describe(const GError *error)
{
    if (error == NULL)
        return g_strdup("Unknown error.");

    if (error->domain == NM_CLIENT_ERROR &&
        error->code == NM_CLIENT_ERROR_MANAGER_NOT_RUNNING)
        return g_strdup("NetworkManager is not running.");
    if (error->domain == NM_MANAGER_ERROR &&
        error->code == NM_MANAGER_ERROR_PERMISSION_DENIED)
        return g_strdup("Permission denied.");
    if (error->domain == NM_MANAGER_ERROR &&
        error->code == NM_MANAGER_ERROR_UNKNOWN_CONNECTION)
        return g_strdup("Profile no longer exists.");
    if (error->domain == NM_MANAGER_ERROR &&
        error->code == NM_MANAGER_ERROR_UNKNOWN_DEVICE)
        return g_strdup("Wi-Fi device is unavailable.");
    if (error->domain == NM_DEVICE_ERROR &&
        error->code == NM_DEVICE_ERROR_NOT_ALLOWED)
        return g_strdup("Operation not allowed.");
    if (error->domain == NM_DEVICE_ERROR &&
        error->code == NM_DEVICE_ERROR_NOT_ACTIVE)
        return g_strdup("Not connected.");
    if (g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
        return g_strdup("Operation cancelled.");

    return g_strdup(error->message != NULL ? error->message : "Unknown error.");
}
