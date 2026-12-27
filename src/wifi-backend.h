#pragma once

#include <glib-object.h>

#include "wifi-snapshot.h"

G_BEGIN_DECLS

#define REICHWIFI_TYPE_BACKEND (reichwifi_backend_get_type())
G_DECLARE_FINAL_TYPE(ReichwifiBackend, reichwifi_backend, REICHWIFI, BACKEND, GObject)

typedef enum {
    REICHWIFI_NOTICE_INFO = 0,
    REICHWIFI_NOTICE_SUCCESS = 1,
    REICHWIFI_NOTICE_ERROR = 2
} ReichwifiNoticeLevel;

ReichwifiBackend *reichwifi_backend_new(void);

/* Returns a freshly built snapshot owned by the caller. */
ReichwifiSnapshot *reichwifi_backend_snapshot(ReichwifiBackend *self);

gboolean reichwifi_backend_scan(ReichwifiBackend *self);
void reichwifi_backend_set_wifi_enabled(ReichwifiBackend *self, gboolean enabled);
gboolean reichwifi_backend_connect_network(ReichwifiBackend *self,
                                           const ReichwifiNetwork *network,
                                           const char *password);
gboolean reichwifi_backend_connect_hidden(ReichwifiBackend *self,
                                          const char *ssid,
                                          const char *password);
gboolean reichwifi_backend_connect_profile(ReichwifiBackend *self, const char *uuid);
gboolean reichwifi_backend_disconnect(ReichwifiBackend *self);
gboolean reichwifi_backend_forget_profile(ReichwifiBackend *self, const char *uuid);
gboolean reichwifi_backend_set_autoconnect(ReichwifiBackend *self, const char *uuid,
                                           gboolean enabled);

G_END_DECLS
