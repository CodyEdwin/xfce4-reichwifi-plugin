#pragma once

#include <glib.h>
#include <libnm/NetworkManager.h>

G_BEGIN_DECLS

typedef enum {
    REICHWIFI_FAILURE_UNKNOWN = 0,
    REICHWIFI_FAILURE_AUTH,
    REICHWIFI_FAILURE_NOT_FOUND,
    REICHWIFI_FAILURE_IP_CONFIG,
    REICHWIFI_FAILURE_REMOVED,
    REICHWIFI_FAILURE_TIMEOUT,
    REICHWIFI_FAILURE_CONFIG,
    REICHWIFI_FAILURE_CANCELLED
} ReichwifiFailureKind;

ReichwifiFailureKind reichwifi_failure_from_state(NMActiveConnectionStateReason active_reason,
                                                  NMDeviceStateReason device_reason);
gboolean reichwifi_failure_is_auth(ReichwifiFailureKind kind);
const char *reichwifi_failure_message(ReichwifiFailureKind kind);
gboolean reichwifi_error_is_scan_too_soon(const GError *error);
char *reichwifi_error_describe(const GError *error);

G_END_DECLS
