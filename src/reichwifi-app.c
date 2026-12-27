#include <gtk/gtk.h>
#include <stdio.h>
#include <string.h>

#include "wifi-backend.h"
#include "wifi-browser.h"
#include "wifi-theme.h"

#ifndef RW_VERSION
#define RW_VERSION "0.0.0"
#endif

static gboolean
on_window_key(GtkWidget *widget, GdkEventKey *event, gpointer user_data)
{
    GtkWidget *browser = user_data;

    if (reichwifi_browser_handle_key(REICHWIFI_BROWSER(browser), event))
        return TRUE;
    if (event->keyval == GDK_KEY_Escape) {
        gtk_widget_destroy(widget);
        return TRUE;
    }
    return FALSE;
}

static gboolean
initial_scan_cb(gpointer user_data)
{
    ReichwifiBackend *backend = user_data;

    reichwifi_backend_scan(backend);
    g_object_unref(backend);
    return G_SOURCE_REMOVE;
}

static void
on_activate(GtkApplication *application, gpointer user_data)
{
    GtkWindow *existing;
    GtkWidget *window;
    GtkWidget *browser;
    ReichwifiBackend *backend;
    gboolean initial_scan_armed;

    (void) user_data;
    existing = gtk_application_get_active_window(application);
    if (existing != NULL) {
        gtk_window_present(existing);
        return;
    }

    reichwifi_theme_install();
    window = gtk_application_window_new(application);
    gtk_window_set_title(GTK_WINDOW(window), "ReichWiFi");
    gtk_window_set_icon_name(GTK_WINDOW(window), "reichwifi");
    gtk_window_set_default_size(GTK_WINDOW(window), 480, 660);
    gtk_widget_set_name(window, "rw-window");

    backend = reichwifi_backend_new();
    browser = reichwifi_browser_new(backend, FALSE);
    initial_scan_armed = GPOINTER_TO_INT(
        g_object_get_data(G_OBJECT(application), "rw-initial-scan-armed"));
    if (!initial_scan_armed) {
        g_object_set_data(G_OBJECT(application), "rw-initial-scan-armed",
                          GINT_TO_POINTER(1));
        g_timeout_add(1200, initial_scan_cb, g_object_ref(backend));
    }

    gtk_container_add(GTK_CONTAINER(window), browser);
    g_object_set_data_full(G_OBJECT(window), "rw-backend", backend, g_object_unref);
    g_signal_connect(window, "key-press-event", G_CALLBACK(on_window_key), browser);

    gtk_widget_show_all(window);
    reichwifi_browser_focus_default(REICHWIFI_BROWSER(browser));
}

int
main(int argc, char **argv)
{
    GtkApplication *application;
    int status;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--version") == 0 || strcmp(argv[i], "-V") == 0) {
            g_print("reichwifi-browser %s\n", RW_VERSION);
            return 0;
        }
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            g_print("Usage: reichwifi-browser [OPTION]\n\n"
                    "Open the ReichWiFi network browser.\n\n"
                    "Options:\n"
                    "  -h, --help       Show this help\n"
                    "  -V, --version    Show the version\n");
            return 0;
        }
    }

    application = gtk_application_new("org.reichwifi.Browser",
                                      G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(application, "activate", G_CALLBACK(on_activate), NULL);
    status = g_application_run(G_APPLICATION(application), argc, argv);
    g_object_unref(application);
    return status;
}
