#pragma once

#include <gtk/gtk.h>

G_BEGIN_DECLS

/* Paints the dark grid/glow backdrop. Used by the browser's draw handler. */
void reichwifi_backdrop_paint(cairo_t *cr, double width, double height);

#define REICHWIFI_TYPE_SIGNAL_BARS (reichwifi_signal_bars_get_type())
G_DECLARE_FINAL_TYPE(ReichwifiSignalBars, reichwifi_signal_bars, REICHWIFI,
                     SIGNAL_BARS, GtkDrawingArea)
GtkWidget *reichwifi_signal_bars_new(void);
void reichwifi_signal_bars_set_strength(ReichwifiSignalBars *bars, guint8 strength);
void reichwifi_signal_bars_set_color(ReichwifiSignalBars *bars, const GdkRGBA *color);

G_END_DECLS
