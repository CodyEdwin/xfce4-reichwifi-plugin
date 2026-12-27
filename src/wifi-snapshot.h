#pragma once

#include <libnm/NetworkManager.h>

#include "wifi-model.h"

G_BEGIN_DECLS

typedef struct {
    gboolean nm_running;
    gboolean has_device;
    gboolean wifi_enabled;
    gboolean hardware_enabled;
    gboolean connected;
    gboolean connecting;
    gboolean scanning;
    gboolean busy;
    gint64 last_scan;
    char *device_name;
    char *active_name;
    char *active_uuid;
    char *ip4_address;
    char *gateway;
    guint8 strength;
    guint32 frequency;
    guint32 bitrate;
    ReichwifiSecurity active_security;
    char *pending_name;
    char *pending_uuid;
    char *error;
    GPtrArray *networks;   /* ReichwifiNetwork*, normalized */
    GPtrArray *profiles;   /* ReichwifiProfile*, sorted */
} ReichwifiSnapshot;

typedef struct {
    gboolean scanning;
    gboolean busy;
    const char *pending_name;
    const char *pending_uuid;
    const char *client_error;
} ReichwifiLiveState;

/* Builds an immutable read-model snapshot from libnm state. The returned
 * snapshot owns copies of all values and must be freed with
 * reichwifi_snapshot_free(). */
ReichwifiSnapshot *reichwifi_snapshot_capture(NMClient *client,
                                              NMDeviceWifi *device,
                                              const ReichwifiLiveState *live);
void reichwifi_snapshot_free(ReichwifiSnapshot *snapshot);

G_END_DECLS
