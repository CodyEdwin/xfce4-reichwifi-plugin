#pragma once

#include <gtk/gtk.h>

#include "wifi-snapshot.h"

G_BEGIN_DECLS

#define REICHWIFI_TYPE_NETWORKS_VIEW (reichwifi_networks_view_get_type())
G_DECLARE_FINAL_TYPE(ReichwifiNetworksView, reichwifi_networks_view, REICHWIFI,
                     NETWORKS_VIEW, GtkBox)

GtkWidget *reichwifi_networks_view_new(void);
void reichwifi_networks_view_render(ReichwifiNetworksView *self,
                                    const ReichwifiSnapshot *snapshot,
                                    const char *filter);

G_END_DECLS
