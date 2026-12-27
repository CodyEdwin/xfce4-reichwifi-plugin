#include "wifi-networks-view.h"

#include "wifi-theme.h"
#include "wifi-widgets.h"

struct _ReichwifiNetworksView {
    GtkBox parent_instance;
    GtkWidget *list;
};

G_DEFINE_TYPE(ReichwifiNetworksView, reichwifi_networks_view, GTK_TYPE_BOX)

enum {
    SIGNAL_CONNECT_REQUESTED,
    SIGNAL_DISCONNECT_REQUESTED,
    N_SIGNALS
};

static guint signals[N_SIGNALS];

static void
clear_list(GtkWidget *list)
{
    GList *children = gtk_container_get_children(GTK_CONTAINER(list));

    for (GList *item = children; item != NULL; item = item->next)
        gtk_widget_destroy(GTK_WIDGET(item->data));
    g_list_free(children);
}

static void
add_empty_row(GtkWidget *list, const char *text)
{
    GtkWidget *row = gtk_list_box_row_new();
    GtkWidget *label = reichwifi_text_label_new(text, "rw-empty");

    gtk_label_set_xalign(GTK_LABEL(label), 0.5f);
    gtk_label_set_line_wrap(GTK_LABEL(label), TRUE);
    gtk_label_set_justify(GTK_LABEL(label), GTK_JUSTIFY_CENTER);
    gtk_widget_set_halign(label, GTK_ALIGN_CENTER);
    gtk_container_add(GTK_CONTAINER(row), label);
    reichwifi_widget_add_class(row, "rw-empty-row");
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), FALSE);
    gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(row), FALSE);
    gtk_container_add(GTK_CONTAINER(list), row);
}

static const char *
empty_message(const ReichwifiSnapshot *snapshot, const char *filter)
{
    if (snapshot->error != NULL)
        return snapshot->error;
    if (!snapshot->nm_running)
        return "NetworkManager is not running.";
    if (!snapshot->has_device)
        return "No Wi-Fi adapter found.";
    if (!snapshot->wifi_enabled)
        return "Wi-Fi is off.";
    if (snapshot->networks->len == 0)
        return snapshot->scanning ? "Scanning..." : "No networks found.";
    if (filter != NULL && *filter != '\0')
        return "No networks match the filter.";
    return "No networks found.";
}

static char *
network_meta_text(const ReichwifiNetwork *network)
{
    GString *meta = g_string_new(NULL);
    char *rate = reichwifi_rate_label(network->max_bitrate);
    const guint channel = reichwifi_channel_for_frequency(network->frequency);

    g_string_append_printf(meta, "%u%%  ·  %s", network->strength,
                           reichwifi_security_label(network->security));
    if (channel > 0)
        g_string_append_printf(meta, "  ·  ch %u", channel);
    if (g_strcmp0(rate, "?") != 0)
        g_string_append_printf(meta, "  ·  %s", rate);
    g_free(rate);
    return g_string_free(meta, FALSE);
}

static void
set_bars(GtkWidget *bars, guint8 strength, gboolean active)
{
    GdkRGBA color;
    const char *hex;
    char *tooltip;

    if (active)
        hex = RW_COLOR_GREEN;
    else if (strength >= 60)
        hex = RW_COLOR_CYAN;
    else if (strength >= 35)
        hex = RW_COLOR_AMBER;
    else
        hex = RW_COLOR_RED;

    gdk_rgba_parse(&color, hex);
    reichwifi_signal_bars_set_strength(REICHWIFI_SIGNAL_BARS(bars), strength);
    reichwifi_signal_bars_set_color(REICHWIFI_SIGNAL_BARS(bars), &color);
    tooltip = g_strdup_printf("Signal %u%%", strength);
    gtk_widget_set_tooltip_text(bars, tooltip);
    g_free(tooltip);
}

static void
on_connect_clicked(GtkButton *button, gpointer user_data)
{
    ReichwifiNetworksView *self = user_data;
    ReichwifiNetwork *network = g_object_get_data(G_OBJECT(button), "rw-network");

    if (network != NULL)
        g_signal_emit(self, signals[SIGNAL_CONNECT_REQUESTED], 0, network);
}

static void
on_disconnect_clicked(GtkButton *button, gpointer user_data)
{
    ReichwifiNetworksView *self = user_data;
    ReichwifiNetwork *network = g_object_get_data(G_OBJECT(button), "rw-network");

    if (network != NULL)
        g_signal_emit(self, signals[SIGNAL_DISCONNECT_REQUESTED], 0, network);
}

static GtkWidget *
make_action_button(ReichwifiNetworksView *self, const ReichwifiNetwork *network,
                   const gboolean pending, const gboolean interactive)
{
    GtkWidget *button;

    if (pending) {
        button = gtk_button_new_with_label("CONNECTING");
        gtk_widget_set_sensitive(button, FALSE);
    } else if (network->active) {
        button = gtk_button_new_with_label("DISCONNECT");
        reichwifi_widget_add_class(button, "rw-btn-danger");
        g_signal_connect(button, "clicked", G_CALLBACK(on_disconnect_clicked), self);
    } else {
        button = gtk_button_new_with_label("CONNECT");
        reichwifi_widget_add_class(button, "rw-btn-accent");
        g_signal_connect(button, "clicked", G_CALLBACK(on_connect_clicked), self);
        if (!reichwifi_security_supported_for_new(network->security)) {
            char *tooltip = g_strdup_printf("%s setup is not supported here.",
                                            reichwifi_security_label(network->security));
            gtk_widget_set_tooltip_text(button, tooltip);
            g_free(tooltip);
            gtk_widget_set_sensitive(button, FALSE);
        }
    }
    reichwifi_widget_add_class(button, "rw-btn");
    reichwifi_widget_add_class(button, "rw-btn-sm");
    gtk_widget_set_valign(button, GTK_ALIGN_CENTER);
    gtk_widget_set_size_request(button, 94, -1);
    if (!interactive)
        gtk_widget_set_sensitive(button, FALSE);
    if (!pending)
        g_object_set_data_full(G_OBJECT(button), "rw-network",
                               reichwifi_network_copy(network),
                               (GDestroyNotify) reichwifi_network_free);
    return button;
}

static GtkWidget *
make_network_row(ReichwifiNetworksView *self, const ReichwifiNetwork *network,
                 const ReichwifiSnapshot *snapshot, const gboolean pending)
{
    GtkWidget *row = gtk_list_box_row_new();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *bars = reichwifi_signal_bars_new();
    GtkWidget *text = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget *title = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *name;
    GtkWidget *meta;
    GtkWidget *button;
    char *meta_text = network_meta_text(network);
    const gboolean interactive = !snapshot->busy;

    reichwifi_widget_add_class(row, "rw-row");
    if (network->active)
        reichwifi_widget_add_class(row, "rw-row-active");
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), FALSE);
    gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(row), FALSE);

    set_bars(bars, network->strength, network->active);
    gtk_box_pack_start(GTK_BOX(box), bars, FALSE, FALSE, 0);

    name = reichwifi_text_label_new(network->name, "rw-row-name");
    gtk_label_set_ellipsize(GTK_LABEL(name), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(GTK_LABEL(name), 20);
    gtk_widget_set_hexpand(name, TRUE);
    gtk_box_pack_start(GTK_BOX(title), name, TRUE, TRUE, 0);

    if (pending) {
        GtkWidget *tag = reichwifi_text_label_new("CONNECTING", "rw-tag");
        reichwifi_widget_add_class(tag, "rw-tag-busy");
        gtk_box_pack_start(GTK_BOX(title), tag, FALSE, FALSE, 0);
    } else if (network->active) {
        GtkWidget *tag = reichwifi_text_label_new("CONNECTED", "rw-tag");
        reichwifi_widget_add_class(tag, "rw-tag-active");
        gtk_box_pack_start(GTK_BOX(title), tag, FALSE, FALSE, 0);
    } else if (network->saved) {
        GtkWidget *tag = reichwifi_text_label_new("SAVED", "rw-tag");
        reichwifi_widget_add_class(tag, "rw-tag-saved");
        gtk_box_pack_start(GTK_BOX(title), tag, FALSE, FALSE, 0);
    }

    meta = reichwifi_text_label_new(meta_text, "rw-row-meta");
    gtk_label_set_ellipsize(GTK_LABEL(meta), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(text), title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(text), meta, FALSE, FALSE, 0);
    gtk_widget_set_hexpand(text, TRUE);
    gtk_box_pack_start(GTK_BOX(box), text, TRUE, TRUE, 0);

    button = make_action_button(self, network, pending, interactive);
    gtk_box_pack_end(GTK_BOX(box), button, FALSE, FALSE, 0);

    gtk_container_add(GTK_CONTAINER(row), box);
    g_free(meta_text);
    return row;
}

void
reichwifi_networks_view_render(ReichwifiNetworksView *self,
                               const ReichwifiSnapshot *snapshot,
                               const char *filter)
{
    guint shown = 0;

    g_return_if_fail(REICHWIFI_IS_NETWORKS_VIEW(self));
    g_return_if_fail(snapshot != NULL);

    clear_list(self->list);

    for (guint i = 0; i < snapshot->networks->len; i++) {
        const ReichwifiNetwork *network = g_ptr_array_index(snapshot->networks, i);
        gboolean pending;

        if (!reichwifi_text_matches(network->name, filter))
            continue;
        pending = snapshot->connecting && snapshot->pending_name != NULL &&
                  g_strcmp0(snapshot->pending_name, network->name) == 0;
        gtk_container_add(GTK_CONTAINER(self->list),
                          make_network_row(self, network, snapshot, pending));
        shown++;
    }

    if (shown == 0)
        add_empty_row(self->list, empty_message(snapshot, filter));
    gtk_widget_show_all(self->list);
}

static void
reichwifi_networks_view_class_init(ReichwifiNetworksViewClass *klass)
{
    signals[SIGNAL_CONNECT_REQUESTED] = g_signal_new(
        "connect-requested", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
        NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_POINTER);
    signals[SIGNAL_DISCONNECT_REQUESTED] = g_signal_new(
        "disconnect-requested", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
        NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_POINTER);
}

static void
reichwifi_networks_view_init(ReichwifiNetworksView *self)
{
    GtkWidget *scroller;

    gtk_orientable_set_orientation(GTK_ORIENTABLE(self), GTK_ORIENTATION_VERTICAL);

    scroller = gtk_scrolled_window_new(NULL, NULL);
    reichwifi_widget_add_class(scroller, "rw-scroll");
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroller), GTK_POLICY_NEVER,
                                   GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scroller), TRUE);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scroller), 150);
    gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scroller), 348);
    gtk_widget_set_hexpand(scroller, TRUE);
    gtk_widget_set_vexpand(scroller, TRUE);

    self->list = gtk_list_box_new();
    reichwifi_widget_add_class(self->list, "rw-list");
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(self->list), GTK_SELECTION_NONE);
    gtk_list_box_set_activate_on_single_click(GTK_LIST_BOX(self->list), FALSE);
    gtk_container_add(GTK_CONTAINER(scroller), self->list);

    gtk_box_pack_start(GTK_BOX(self), scroller, TRUE, TRUE, 0);
}

GtkWidget *
reichwifi_networks_view_new(void)
{
    ReichwifiNetworksView *view = g_object_new(REICHWIFI_TYPE_NETWORKS_VIEW, NULL);

    gtk_widget_set_hexpand(GTK_WIDGET(view), TRUE);
    return GTK_WIDGET(view);
}
