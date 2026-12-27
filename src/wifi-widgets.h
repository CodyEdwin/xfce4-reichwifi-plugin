#pragma once

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define REICHWIFI_TYPE_BACKDROP (reichwifi_backdrop_get_type())
G_DECLARE_FINAL_TYPE(ReichwifiBackdrop, reichwifi_backdrop, REICHWIFI, BACKDROP,
                     GtkDrawingArea)
GtkWidget *reichwifi_backdrop_new(void);

#define REICHWIFI_TYPE_SIGNAL_BARS (reichwifi_signal_bars_get_type())
G_DECLARE_FINAL_TYPE(ReichwifiSignalBars, reichwifi_signal_bars, REICHWIFI,
                     SIGNAL_BARS, GtkDrawingArea)
GtkWidget *reichwifi_signal_bars_new(void);
void reichwifi_signal_bars_set_strength(ReichwifiSignalBars *bars, guint8 strength);
void reichwifi_signal_bars_set_color(ReichwifiSignalBars *bars, const GdkRGBA *color);

G_END_DECLS
