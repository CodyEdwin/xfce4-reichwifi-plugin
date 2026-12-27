#pragma once

#include <gtk/gtk.h>

#include "wifi-snapshot.h"

G_BEGIN_DECLS

#define REICHWIFI_TYPE_PROFILES_VIEW (reichwifi_profiles_view_get_type())
G_DECLARE_FINAL_TYPE(ReichwifiProfilesView, reichwifi_profiles_view, REICHWIFI,
                     PROFILES_VIEW, GtkBox)

GtkWidget *reichwifi_profiles_view_new(void);
void reichwifi_profiles_view_render(ReichwifiProfilesView *self,
                                    const ReichwifiSnapshot *snapshot,
                                    const char *filter);

G_END_DECLS
