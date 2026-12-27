#pragma once

#include <gtk/gtk.h>

#include "wifi-backend.h"

G_BEGIN_DECLS

#define REICHWIFI_TYPE_BROWSER (reichwifi_browser_get_type())
G_DECLARE_FINAL_TYPE(ReichwifiBrowser, reichwifi_browser, REICHWIFI, BROWSER, GtkOverlay)

GtkWidget *reichwifi_browser_new(ReichwifiBackend *backend, gboolean popup_mode);
void reichwifi_browser_refresh(ReichwifiBrowser *self);
gboolean reichwifi_browser_scan(ReichwifiBrowser *self);
gboolean reichwifi_browser_handle_key(ReichwifiBrowser *self, GdkEventKey *event);
void reichwifi_browser_dismiss(ReichwifiBrowser *self);
void reichwifi_browser_focus_default(ReichwifiBrowser *self);

G_END_DECLS
