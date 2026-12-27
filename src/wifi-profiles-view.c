#include "wifi-profiles-view.h"

#include "wifi-theme.h"

struct _ReichwifiProfilesView {
    GtkBox parent_instance;
    GtkWidget *list;
};

G_DEFINE_TYPE(ReichwifiProfilesView, reichwifi_profiles_view, GTK_TYPE_BOX)

enum {
    SIGNAL_CONNECT_REQUESTED,
    SIGNAL_DISCONNECT_REQUESTED,
    SIGNAL_FORGET_REQUESTED,
    SIGNAL_AUTOCONNECT_REQUESTED,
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
    if (snapshot->profiles->len == 0)
        return "No saved Wi-Fi profiles.";
    if (filter != NULL && *filter != '\0')
        return "No saved profiles match the filter.";
    return "No saved Wi-Fi profiles.";
}

static ReichwifiProfile *
button_profile(GtkButton *button)
{
    return g_object_get_data(G_OBJECT(button), "rw-profile");
}

static void
on_connect_clicked(GtkButton *button, gpointer user_data)
{
    ReichwifiProfilesView *self = user_data;
    ReichwifiProfile *profile = button_profile(button);

    if (profile != NULL)
        g_signal_emit(self, signals[SIGNAL_CONNECT_REQUESTED], 0, profile);
}

static void
on_disconnect_clicked(GtkButton *button, gpointer user_data)
{
    ReichwifiProfilesView *self = user_data;
    ReichwifiProfile *profile = button_profile(button);

    if (profile != NULL)
        g_signal_emit(self, signals[SIGNAL_DISCONNECT_REQUESTED], 0, profile);
}

static void
on_forget_clicked(GtkButton *button, gpointer user_data)
{
    ReichwifiProfilesView *self = user_data;
    ReichwifiProfile *profile = button_profile(button);

    if (profile != NULL)
        g_signal_emit(self, signals[SIGNAL_FORGET_REQUESTED], 0, profile);
}

static void
on_autoconnect_clicked(GtkButton *button, gpointer user_data)
{
    ReichwifiProfilesView *self = user_data;
    ReichwifiProfile *profile = button_profile(button);

    if (profile != NULL) {
        const gboolean enabled = !profile->autoconnect;
        g_signal_emit(self, signals[SIGNAL_AUTOCONNECT_REQUESTED], 0, profile, enabled);
    }
}

static void
attach_profile(GtkWidget *button, const ReichwifiProfile *profile)
{
    g_object_set_data_full(G_OBJECT(button), "rw-profile",
                           reichwifi_profile_copy(profile),
                           (GDestroyNotify) reichwifi_profile_free);
}

static GtkWidget *
make_profile_row(ReichwifiProfilesView *self, const ReichwifiProfile *profile,
                 const gboolean interactive)
{
    GtkWidget *row = gtk_list_box_row_new();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *text = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget *title = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *name = reichwifi_text_label_new(profile->name, "rw-row-name");
    GtkWidget *meta;
    GtkWidget *actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);
    GtkWidget *auto_button;
    GtkWidget *connect_button;
    GtkWidget *forget_button;
    char *meta_text;

    reichwifi_widget_add_class(row, "rw-row");
    if (profile->active)
        reichwifi_widget_add_class(row, "rw-row-active");
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), FALSE);
    gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(row), FALSE);

    gtk_label_set_ellipsize(GTK_LABEL(name), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(GTK_LABEL(name), 16);
    gtk_widget_set_hexpand(name, TRUE);
    gtk_box_pack_start(GTK_BOX(title), name, TRUE, TRUE, 0);
    if (profile->active) {
        GtkWidget *tag = reichwifi_text_label_new("CONNECTED", "rw-tag");

        reichwifi_widget_add_class(tag, "rw-tag-active");
        gtk_box_pack_start(GTK_BOX(title), tag, FALSE, FALSE, 0);
    }

    meta_text = g_strdup_printf("%s  ·  %s", reichwifi_security_label(profile->security),
                                profile->in_range ? "in range" : "not in range");
    meta = reichwifi_text_label_new(meta_text, "rw-row-meta");
    g_free(meta_text);
    gtk_label_set_ellipsize(GTK_LABEL(meta), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(text), title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(text), meta, FALSE, FALSE, 0);
    gtk_widget_set_hexpand(text, TRUE);
    gtk_box_pack_start(GTK_BOX(box), text, TRUE, TRUE, 0);

    auto_button = gtk_button_new_with_label(reichwifi_autoconnect_label(profile->autoconnect));
    reichwifi_widget_add_class(auto_button, "rw-btn");
    reichwifi_widget_add_class(auto_button, "rw-btn-sm");
    reichwifi_widget_add_class(auto_button, "rw-toggle-sm");
    reichwifi_widget_add_class(auto_button, "rw-toggle");
    reichwifi_widget_add_class(auto_button, profile->autoconnect ? "rw-on" : "rw-off");
    gtk_widget_set_tooltip_text(auto_button,
                                profile->autoconnect ? "Disable auto-connect"
                                                     : "Enable auto-connect");
    gtk_widget_set_valign(auto_button, GTK_ALIGN_CENTER);
    attach_profile(auto_button, profile);
    g_signal_connect(auto_button, "clicked", G_CALLBACK(on_autoconnect_clicked), self);
    gtk_box_pack_start(GTK_BOX(actions), auto_button, FALSE, FALSE, 0);

    connect_button = gtk_button_new_with_label(profile->active ? "DISCONNECT" : "CONNECT");
    reichwifi_widget_add_class(connect_button, "rw-btn");
    reichwifi_widget_add_class(connect_button, "rw-btn-sm");
    reichwifi_widget_add_class(connect_button,
                               profile->active ? "rw-btn-danger" : "rw-btn-accent");
    gtk_widget_set_valign(connect_button, GTK_ALIGN_CENTER);
    gtk_widget_set_size_request(connect_button, 80, -1);
    attach_profile(connect_button, profile);
    g_signal_connect(connect_button, "clicked",
                     G_CALLBACK(profile->active ? on_disconnect_clicked
                                                : on_connect_clicked), self);
    gtk_box_pack_start(GTK_BOX(actions), connect_button, FALSE, FALSE, 0);

    forget_button = gtk_button_new_with_label("FORGET");
    reichwifi_widget_add_class(forget_button, "rw-btn");
    reichwifi_widget_add_class(forget_button, "rw-btn-sm");
    reichwifi_widget_add_class(forget_button, "rw-btn-danger");
    gtk_widget_set_valign(forget_button, GTK_ALIGN_CENTER);
    gtk_widget_set_size_request(forget_button, 56, -1);
    attach_profile(forget_button, profile);
    g_signal_connect(forget_button, "clicked", G_CALLBACK(on_forget_clicked), self);
    gtk_box_pack_start(GTK_BOX(actions), forget_button, FALSE, FALSE, 0);

    if (!interactive) {
        gtk_widget_set_sensitive(auto_button, FALSE);
        gtk_widget_set_sensitive(connect_button, FALSE);
        gtk_widget_set_sensitive(forget_button, FALSE);
    }
    gtk_widget_set_valign(actions, GTK_ALIGN_CENTER);
    gtk_box_pack_end(GTK_BOX(box), actions, FALSE, FALSE, 0);

    gtk_container_add(GTK_CONTAINER(row), box);
    return row;
}

void
reichwifi_profiles_view_render(ReichwifiProfilesView *self,
                               const ReichwifiSnapshot *snapshot,
                               const char *filter)
{
    guint shown = 0;
    const gboolean interactive = !snapshot->busy;

    g_return_if_fail(REICHWIFI_IS_PROFILES_VIEW(self));
    g_return_if_fail(snapshot != NULL);

    clear_list(self->list);
    for (guint i = 0; i < snapshot->profiles->len; i++) {
        const ReichwifiProfile *profile = g_ptr_array_index(snapshot->profiles, i);

        if (!reichwifi_text_matches(profile->name, filter))
            continue;
        gtk_container_add(GTK_CONTAINER(self->list),
                          make_profile_row(self, profile, interactive));
        shown++;
    }
    if (shown == 0)
        add_empty_row(self->list, empty_message(snapshot, filter));
    gtk_widget_show_all(self->list);
}

static void
reichwifi_profiles_view_class_init(ReichwifiProfilesViewClass *klass)
{
    signals[SIGNAL_CONNECT_REQUESTED] = g_signal_new(
        "connect-requested", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
        NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_POINTER);
    signals[SIGNAL_DISCONNECT_REQUESTED] = g_signal_new(
        "disconnect-requested", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
        NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_POINTER);
    signals[SIGNAL_FORGET_REQUESTED] = g_signal_new(
        "forget-requested", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
        NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_POINTER);
    signals[SIGNAL_AUTOCONNECT_REQUESTED] = g_signal_new(
        "autoconnect-requested", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
        NULL, NULL, NULL, G_TYPE_NONE, 2, G_TYPE_POINTER, G_TYPE_BOOLEAN);
}

static void
reichwifi_profiles_view_init(ReichwifiProfilesView *self)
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
reichwifi_profiles_view_new(void)
{
    ReichwifiProfilesView *view = g_object_new(REICHWIFI_TYPE_PROFILES_VIEW, NULL);

    gtk_widget_set_hexpand(GTK_WIDGET(view), TRUE);
    return GTK_WIDGET(view);
}
