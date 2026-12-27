#pragma once

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define RW_COLOR_BG "#070a0f"
#define RW_COLOR_CYAN "#35d6f5"
#define RW_COLOR_GREEN "#42f58d"
#define RW_COLOR_AMBER "#ffc857"
#define RW_COLOR_RED "#ff5470"
#define RW_COLOR_MAGENTA "#ff45c8"
#define RW_COLOR_TEXT "#dbe9f7"
#define RW_COLOR_MUTED "#7890a8"

/* Loads the scoped ReichWiFi stylesheet once for the default screen. */
void reichwifi_theme_install(void);

void reichwifi_widget_add_class(GtkWidget *widget, const char *css_class);
void reichwifi_widget_remove_class(GtkWidget *widget, const char *css_class);
void reichwifi_widget_set_class(GtkWidget *widget, const char *css_class, gboolean active);
GtkWidget *reichwifi_text_label_new(const char *text, const char *css_class);

G_END_DECLS
