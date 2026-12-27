#include <gtk/gtk.h>
#include <libxfce4panel/libxfce4panel.h>

#include "wifi-backend.h"
#include "wifi-browser.h"
#include "wifi-model.h"
#include "wifi-snapshot.h"
#include "wifi-theme.h"

#ifndef RW_VERSION
#define RW_VERSION "0.0.0"
#endif

typedef struct {
    XfcePanelPlugin *plugin;
    GtkWidget *button;
    GtkWidget *image;
    GtkWidget *menu;
    GtkWidget *menu_open;
    GtkWidget *menu_wifi;
    GtkWidget *menu_scan;
    GtkWidget *menu_about;
    GtkWidget *popup_window;
    GtkWidget *browser;
    ReichwifiBackend *backend;
} WifiPlugin;

static const char *
plugin_state_icon(const ReichwifiSnapshot *snapshot)
{
    static const char *const signal_icons[] = {
        "reichwifi-signal-0",
        "reichwifi-signal-1",
        "reichwifi-signal-2",
        "reichwifi-signal-3",
        "reichwifi-signal-4",
    };

    if (!snapshot->nm_running || snapshot->error != NULL || !snapshot->has_device)
        return "reichwifi-offline";
    if (!snapshot->hardware_enabled || !snapshot->wifi_enabled)
        return "reichwifi-disabled";
    if (snapshot->connecting)
        return "reichwifi-scanning";
    if (snapshot->connected)
        return signal_icons[reichwifi_strength_level(snapshot->strength)];
    if (snapshot->scanning)
        return "reichwifi-scanning";
    return "reichwifi-disconnected";
}

static char *
plugin_tooltip_text(const ReichwifiSnapshot *snapshot)
{
    if (!snapshot->nm_running || snapshot->error != NULL)
        return g_strdup(snapshot->error != NULL ? snapshot->error
                                                : "NetworkManager unavailable");
    if (!snapshot->has_device)
        return g_strdup("No Wi-Fi adapter");
    if (!snapshot->hardware_enabled)
        return g_strdup("Wi-Fi hardware disabled");
    if (!snapshot->wifi_enabled)
        return g_strdup("Wi-Fi off");
    if (snapshot->connecting) {
        if (snapshot->pending_name != NULL)
            return g_strdup_printf("Connecting to %s...", snapshot->pending_name);
        return g_strdup("Connecting...");
    }
    if (snapshot->connected) {
        const char *name = snapshot->active_name != NULL ? snapshot->active_name
                                                         : "Connected";
        if (snapshot->ip4_address != NULL)
            return g_strdup_printf("%s\n%s  ·  %u%%", name, snapshot->ip4_address,
                                   snapshot->strength);
        return g_strdup_printf("%s\n%u%%", name, snapshot->strength);
    }
    if (snapshot->scanning)
        return g_strdup("Scanning for networks...");
    return g_strdup("Not connected");
}

static void
update_ui(WifiPlugin *self)
{
    ReichwifiSnapshot *snapshot = reichwifi_backend_snapshot(self->backend);
    const char *icon_name = plugin_state_icon(snapshot);
    gint icon_size = xfce_panel_plugin_get_icon_size(self->plugin);
    char *tooltip = plugin_tooltip_text(snapshot);
    const gboolean can_scan = snapshot->nm_running && snapshot->has_device &&
                              snapshot->wifi_enabled && !snapshot->busy &&
                              !snapshot->scanning;
    const gboolean can_toggle = snapshot->nm_running && snapshot->has_device &&
                                !snapshot->busy &&
                                (snapshot->wifi_enabled || snapshot->hardware_enabled);

    if (icon_size <= 0)
        icon_size = 16;
    gtk_image_set_from_icon_name(GTK_IMAGE(self->image), icon_name, GTK_ICON_SIZE_BUTTON);
    gtk_image_set_pixel_size(GTK_IMAGE(self->image), icon_size);
    gtk_widget_set_tooltip_text(self->button, tooltip);
    g_free(tooltip);

    if (self->menu_wifi != NULL) {
        gtk_menu_item_set_label(GTK_MENU_ITEM(self->menu_wifi),
                                snapshot->wifi_enabled ? "Turn Wi-Fi Off"
                                                       : "Turn Wi-Fi On");
        gtk_widget_set_sensitive(self->menu_wifi, can_toggle);
    }
    if (self->menu_scan != NULL) {
        gtk_menu_item_set_label(GTK_MENU_ITEM(self->menu_scan),
                                snapshot->scanning ? "Scanning..." : "Rescan");
        gtk_widget_set_sensitive(self->menu_scan, can_scan);
    }
    reichwifi_snapshot_free(snapshot);
}

static void
on_backend_changed(gpointer instance, gpointer user_data)
{
    (void) instance;
    update_ui(user_data);
}

static void
on_popup_hide(GtkWidget *window, gpointer user_data)
{
    WifiPlugin *self = user_data;

    (void) window;
    if (self->browser != NULL)
        reichwifi_browser_dismiss(REICHWIFI_BROWSER(self->browser));
}

static void
ensure_popup(WifiPlugin *self)
{
    GtkWidget *window;

    if (self->popup_window != NULL)
        return;

    window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_widget_set_name(window, "rw-window");
    reichwifi_theme_install();
    self->browser = reichwifi_browser_new(self->backend, TRUE);
    gtk_container_add(GTK_CONTAINER(window), self->browser);
    gtk_widget_show(self->browser);
    g_signal_connect(window, "hide", G_CALLBACK(on_popup_hide), self);
    self->popup_window = window;
}

static void
toggle_popup(WifiPlugin *self)
{
    ensure_popup(self);
    if (gtk_widget_get_visible(self->popup_window)) {
        gtk_widget_hide(self->popup_window);
        return;
    }

    reichwifi_browser_refresh(REICHWIFI_BROWSER(self->browser));
    xfce_panel_plugin_popup_window(self->plugin, GTK_WINDOW(self->popup_window),
                                   self->button);
    reichwifi_browser_focus_default(REICHWIFI_BROWSER(self->browser));
}

static void
on_button_clicked(GtkButton *button, gpointer user_data)
{
    (void) button;
    toggle_popup(user_data);
}

static gboolean
on_button_press(GtkWidget *widget, GdkEventButton *event, gpointer user_data)
{
    WifiPlugin *self = user_data;

    if (event->type == GDK_BUTTON_PRESS && event->button == 3) {
        update_ui(self);
        xfce_panel_plugin_popup_menu(self->plugin, GTK_MENU(self->menu), widget,
                                     (GdkEvent *) event);
        return TRUE;
    }
    return FALSE;
}

static void
on_menu_open(GtkMenuItem *item, gpointer user_data)
{
    (void) item;
    toggle_popup(user_data);
}

static void
on_menu_wifi(GtkMenuItem *item, gpointer user_data)
{
    WifiPlugin *self = user_data;
    ReichwifiSnapshot *snapshot = reichwifi_backend_snapshot(self->backend);

    (void) item;
    if (snapshot->nm_running) {
        reichwifi_backend_set_wifi_enabled(self->backend, !snapshot->wifi_enabled);
    }
    reichwifi_snapshot_free(snapshot);
}

static void
on_menu_scan(GtkMenuItem *item, gpointer user_data)
{
    WifiPlugin *self = user_data;

    (void) item;
    reichwifi_backend_scan(self->backend);
}

static void
on_menu_about(GtkMenuItem *item, gpointer user_data)
{
    (void) item;
    (void) user_data;
    gtk_show_about_dialog(NULL,
                          "program-name", "ReichWiFi",
                          "version", RW_VERSION,
                          "comments", "Wi-Fi panel plugin and network browser",
                          "logo-icon-name", "reichwifi",
                          "license-type", GTK_LICENSE_MIT_X11,
                          "website", "https://github.com/CodyEdwin/xfce4-reichwifi-plugin",
                          "website-label", "github.com/CodyEdwin/xfce4-reichwifi-plugin",
                          NULL);
}

static GtkWidget *
add_menu_item(GtkWidget *menu, const char *label, GCallback callback, WifiPlugin *self)
{
    GtkWidget *item = gtk_menu_item_new_with_label(label);

    g_signal_connect(item, "activate", callback, self);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    return item;
}

static gboolean
on_size_changed(XfcePanelPlugin *plugin, gint size, gpointer user_data)
{
    WifiPlugin *self = user_data;

    (void) plugin;
    (void) size;
    update_ui(self);
    return TRUE;
}

static void
on_free_data(XfcePanelPlugin *plugin, gpointer user_data)
{
    WifiPlugin *self = user_data;

    (void) plugin;
    if (self->backend != NULL)
        g_signal_handlers_disconnect_by_data(self->backend, self);
    if (self->popup_window != NULL) {
        g_signal_handlers_disconnect_by_data(self->popup_window, self);
        gtk_widget_destroy(self->popup_window);
        self->popup_window = NULL;
        self->browser = NULL;
    }
    if (self->menu != NULL) {
        gtk_widget_destroy(self->menu);
        self->menu = NULL;
    }
    g_clear_object(&self->backend);
    g_free(self);
}

static void
wifi_plugin_construct(XfcePanelPlugin *plugin)
{
    WifiPlugin *self = g_new0(WifiPlugin, 1);
    GtkWidget *separator;

    self->plugin = plugin;
    self->backend = reichwifi_backend_new();

    self->button = xfce_panel_create_button();
    gtk_widget_set_can_focus(self->button, FALSE);
    gtk_widget_set_has_window(self->button, FALSE);
    self->image = gtk_image_new();
    gtk_container_add(GTK_CONTAINER(self->button), self->image);
    gtk_container_add(GTK_CONTAINER(plugin), self->button);
    xfce_panel_plugin_add_action_widget(plugin, self->button);
    xfce_panel_plugin_set_small(plugin, TRUE);

    self->menu = gtk_menu_new();
    self->menu_open = add_menu_item(self->menu, "Open Wi-Fi Browser",
                                    G_CALLBACK(on_menu_open), self);
    separator = gtk_separator_menu_item_new();
    gtk_menu_shell_append(GTK_MENU_SHELL(self->menu), separator);
    self->menu_wifi = add_menu_item(self->menu, "Turn Wi-Fi Off",
                                    G_CALLBACK(on_menu_wifi), self);
    self->menu_scan = add_menu_item(self->menu, "Rescan",
                                    G_CALLBACK(on_menu_scan), self);
    separator = gtk_separator_menu_item_new();
    gtk_menu_shell_append(GTK_MENU_SHELL(self->menu), separator);
    self->menu_about = add_menu_item(self->menu, "About ReichWiFi",
                                     G_CALLBACK(on_menu_about), self);
    gtk_widget_show_all(self->menu);
    xfce_panel_plugin_register_menu(plugin, GTK_MENU(self->menu));

    g_signal_connect(self->button, "clicked", G_CALLBACK(on_button_clicked), self);
    g_signal_connect(self->button, "button-press-event", G_CALLBACK(on_button_press), self);
    g_signal_connect(plugin, "size-changed", G_CALLBACK(on_size_changed), self);
    g_signal_connect(plugin, "free-data", G_CALLBACK(on_free_data), self);
    g_signal_connect(self->backend, "changed", G_CALLBACK(on_backend_changed), self);
    g_signal_connect(self->backend, "busy-changed", G_CALLBACK(on_backend_changed), self);

    update_ui(self);
    gtk_widget_show_all(self->button);
}

XFCE_PANEL_PLUGIN_REGISTER(wifi_plugin_construct);
