#include "wifi-browser.h"

#include <string.h>

#include "wifi-model.h"
#include "wifi-networks-view.h"
#include "wifi-profiles-view.h"
#include "wifi-prompt.h"
#include "wifi-theme.h"
#include "wifi-widgets.h"

typedef struct {
    ReichwifiNetwork *network;   /* visible network for a new connection */
    char *profile_uuid;          /* saved profile being activated */
    char *hidden_ssid;           /* hidden network name for retry prefill */
    gboolean hidden;
    ReichwifiSecurity security;
} ConnectAttempt;

struct _ReichwifiBrowser {
    GtkOverlay parent_instance;
    ReichwifiBackend *backend;
    gboolean popup_mode;

    GtkWidget *root;
    GtkWidget *status_tag;
    GtkWidget *card;
    GtkWidget *card_title;
    GtkWidget *card_meta;
    GtkWidget *card_spinner;
    GtkWidget *card_action;
    GtkWidget *wifi_toggle;
    GtkWidget *scan_button;
    GtkWidget *hidden_button;
    GtkWidget *search_entry;
    GtkWidget *networks_tab;
    GtkWidget *profiles_tab;
    GtkWidget *stack;
    GtkWidget *networks_view;
    GtkWidget *profiles_view;
    GtkWidget *feedback;

    gboolean profiles_active;
    gboolean updating_tabs;

    gboolean wifi_enabled;
    gboolean can_scan;
    gboolean can_hidden;

    gboolean notice_active;
    guint notice_timeout_id;

    ConnectAttempt *attempt;
    ConnectAttempt *prompt_attempt;
    char *forget_uuid;
};

G_DEFINE_TYPE(ReichwifiBrowser, reichwifi_browser, GTK_TYPE_OVERLAY)

static void attempt_free(ConnectAttempt *attempt);

static void
update_feedback_summary(ReichwifiBrowser *self)
{
    ReichwifiSnapshot *snapshot = reichwifi_backend_snapshot(self->backend);
    GString *text = g_string_new("> ");

    if (!snapshot->nm_running) {
        g_string_append(text, snapshot->error != NULL ? snapshot->error
                                                      : "NetworkManager unavailable");
    } else if (!snapshot->has_device) {
        g_string_append(text, "no Wi-Fi adapter");
    } else if (!snapshot->wifi_enabled) {
        g_string_append(text, "Wi-Fi off");
    } else {
        const guint saved = snapshot->profiles->len;

        g_string_append_printf(text, "%u network%s  ·  %u saved",
                               snapshot->networks->len,
                               snapshot->networks->len == 1 ? "" : "s", saved);
        if (snapshot->scanning) {
            g_string_append(text, "  ·  scanning...");
        } else if (snapshot->last_scan > 0) {
            gint64 age = nm_utils_get_timestamp_msec() - snapshot->last_scan;

            if (age < 0)
                age = 0;
            age /= 1000;
            if (age < 60)
                g_string_append_printf(text, "  ·  scan %lds ago", (long) age);
            else if (age < 3600)
                g_string_append_printf(text, "  ·  scan %ldm ago", (long) (age / 60));
            else
                g_string_append_printf(text, "  ·  scan %ldh ago", (long) (age / 3600));
        } else {
            g_string_append(text, "  ·  not scanned");
        }
    }

    gtk_label_set_text(GTK_LABEL(self->feedback), text->str);
    reichwifi_widget_remove_class(self->feedback, "rw-feedback-info");
    reichwifi_widget_remove_class(self->feedback, "rw-feedback-success");
    reichwifi_widget_remove_class(self->feedback, "rw-feedback-error");
    g_string_free(text, TRUE);
    reichwifi_snapshot_free(snapshot);
}

static gboolean
on_notice_timeout(gpointer user_data)
{
    ReichwifiBrowser *self = user_data;

    self->notice_timeout_id = 0;
    self->notice_active = FALSE;
    update_feedback_summary(self);
    return G_SOURCE_REMOVE;
}

static void
show_notice(ReichwifiBrowser *self, gint level, const char *message)
{
    const char *css_class = "rw-feedback-info";
    guint seconds = 5;
    char *text;

    if (level == REICHWIFI_NOTICE_SUCCESS) {
        css_class = "rw-feedback-success";
    } else if (level == REICHWIFI_NOTICE_ERROR) {
        css_class = "rw-feedback-error";
        seconds = 8;
    }

    if (self->notice_timeout_id != 0) {
        g_source_remove(self->notice_timeout_id);
        self->notice_timeout_id = 0;
    }
    self->notice_active = TRUE;
    text = g_strdup_printf("> %s", message != NULL ? message : "");
    gtk_label_set_text(GTK_LABEL(self->feedback), text);
    g_free(text);
    reichwifi_widget_remove_class(self->feedback, "rw-feedback-info");
    reichwifi_widget_remove_class(self->feedback, "rw-feedback-success");
    reichwifi_widget_remove_class(self->feedback, "rw-feedback-error");
    reichwifi_widget_add_class(self->feedback, css_class);
    self->notice_timeout_id = g_timeout_add_seconds(seconds, on_notice_timeout, self);
}

static void
set_status(ReichwifiBrowser *self, const char *text, const char *variant)
{
    gtk_label_set_text(GTK_LABEL(self->status_tag), text);
    reichwifi_widget_remove_class(self->status_tag, "rw-status-ok");
    reichwifi_widget_remove_class(self->status_tag, "rw-status-warn");
    reichwifi_widget_remove_class(self->status_tag, "rw-status-off");
    reichwifi_widget_remove_class(self->status_tag, "rw-status-busy");
    if (variant != NULL)
        reichwifi_widget_add_class(self->status_tag, variant);
}

static void
set_card(ReichwifiBrowser *self, const char *title, const char *meta,
         const char *variant)
{
    gtk_label_set_text(GTK_LABEL(self->card_title), title != NULL ? title : "");
    gtk_label_set_text(GTK_LABEL(self->card_meta), meta != NULL ? meta : "");
    reichwifi_widget_remove_class(self->card, "rw-card-ok");
    reichwifi_widget_remove_class(self->card, "rw-card-off");
    reichwifi_widget_remove_class(self->card, "rw-card-warn");
    if (variant != NULL)
        reichwifi_widget_add_class(self->card, variant);
}

static char *
connected_meta_text(const ReichwifiSnapshot *snapshot)
{
    GString *meta = g_string_new(NULL);

    if (snapshot->device_name != NULL)
        g_string_append(meta, snapshot->device_name);
    if (snapshot->ip4_address != NULL) {
        if (meta->len > 0)
            g_string_append(meta, "  ·  ");
        g_string_append(meta, snapshot->ip4_address);
    }
    if (meta->len > 0)
        g_string_append(meta, "  ·  ");
    g_string_append_printf(meta, "%u%%  ·  %s", snapshot->strength,
                           reichwifi_security_label(snapshot->active_security));
    return g_string_free(meta, FALSE);
}

static void
render_views(ReichwifiBrowser *self, const ReichwifiSnapshot *snapshot)
{
    const char *filter = gtk_entry_get_text(GTK_ENTRY(self->search_entry));

    reichwifi_networks_view_render(REICHWIFI_NETWORKS_VIEW(self->networks_view),
                                   snapshot, filter);
    reichwifi_profiles_view_render(REICHWIFI_PROFILES_VIEW(self->profiles_view),
                                   snapshot, filter);
}

static void
render_views_only(ReichwifiBrowser *self)
{
    ReichwifiSnapshot *snapshot;

    if (self->backend == NULL)
        return;
    snapshot = reichwifi_backend_snapshot(self->backend);
    render_views(self, snapshot);
    reichwifi_snapshot_free(snapshot);
}

static void
update_toggle(ReichwifiBrowser *self, const ReichwifiSnapshot *snapshot, gboolean busy)
{
    const gboolean on = snapshot->wifi_enabled;

    gtk_button_set_label(GTK_BUTTON(self->wifi_toggle), on ? "WIFI: ON" : "WIFI: OFF");
    reichwifi_widget_remove_class(self->wifi_toggle, "rw-on");
    reichwifi_widget_remove_class(self->wifi_toggle, "rw-off");
    reichwifi_widget_add_class(self->wifi_toggle, on ? "rw-on" : "rw-off");
    gtk_widget_set_tooltip_text(self->wifi_toggle,
                                on ? "Turn Wi-Fi off" : "Turn Wi-Fi on");
    gtk_widget_set_sensitive(self->wifi_toggle,
                             !busy && snapshot->nm_running && snapshot->has_device &&
                             (snapshot->wifi_enabled || snapshot->hardware_enabled));
}

void
reichwifi_browser_refresh(ReichwifiBrowser *self)
{
    ReichwifiSnapshot *snapshot;
    gboolean connecting;
    gboolean can_scan;
    gboolean can_hidden;
    gboolean can_disconnect;
    char *meta = NULL;
    guint n_networks;
    guint n_profiles;

    g_return_if_fail(REICHWIFI_IS_BROWSER(self));
    if (self->backend == NULL)
        return;

    snapshot = reichwifi_backend_snapshot(self->backend);
    self->wifi_enabled = snapshot->wifi_enabled;
    connecting = snapshot->connecting && snapshot->wifi_enabled;
    can_scan = snapshot->nm_running && snapshot->has_device && snapshot->wifi_enabled &&
               !snapshot->busy && !snapshot->scanning;
    can_hidden = snapshot->nm_running && snapshot->has_device && snapshot->wifi_enabled &&
                 !snapshot->busy;
    can_disconnect = snapshot->connected && !snapshot->busy;
    self->can_scan = can_scan;
    self->can_hidden = can_hidden;

    if (!snapshot->nm_running || snapshot->error != NULL) {
        set_status(self, "[UNAVAILABLE]", "rw-status-off");
        set_card(self, "NetworkManager unavailable",
                 snapshot->error != NULL ? snapshot->error : "Not connected to the system bus.",
                 "rw-card-off");
    } else if (!snapshot->has_device) {
        set_status(self, "[NO ADAPTER]", "rw-status-off");
        set_card(self, "No Wi-Fi adapter", NULL, "rw-card-off");
    } else if (!snapshot->hardware_enabled) {
        set_status(self, "[DISABLED]", "rw-status-off");
        set_card(self, "Wi-Fi hardware is disabled", snapshot->device_name, "rw-card-off");
    } else if (!snapshot->wifi_enabled) {
        set_status(self, "[OFF]", "rw-status-off");
        set_card(self, "Wi-Fi is off", snapshot->device_name, "rw-card-off");
    } else if (connecting) {
        const char *name = snapshot->pending_name != NULL ? snapshot->pending_name
                                                          : "Connecting...";
        meta = g_strdup_printf("%s  ·  connecting...",
                               snapshot->device_name != NULL ? snapshot->device_name : "");
        set_status(self, "[CONNECTING]", "rw-status-busy");
        set_card(self, name, meta, NULL);
        g_free(meta);
        meta = NULL;
    } else if (snapshot->connected) {
        meta = connected_meta_text(snapshot);
        set_status(self, "[CONNECTED]", "rw-status-ok");
        set_card(self, snapshot->active_name != NULL ? snapshot->active_name
                                                     : "Connected",
                 meta, "rw-card-ok");
        g_free(meta);
        meta = NULL;
    } else {
        meta = g_strdup_printf("%s  ·  not connected",
                               snapshot->device_name != NULL ? snapshot->device_name : "");
        set_status(self, "[DISCONNECTED]", "rw-status-warn");
        set_card(self, "Not connected", meta, "rw-card-warn");
        g_free(meta);
        meta = NULL;
    }

    if (connecting) {
        gtk_widget_show(self->card_spinner);
        gtk_spinner_start(GTK_SPINNER(self->card_spinner));
    } else {
        gtk_spinner_stop(GTK_SPINNER(self->card_spinner));
        gtk_widget_hide(self->card_spinner);
    }

    if (snapshot->connected && !connecting) {
        gtk_widget_show(self->card_action);
        gtk_widget_set_sensitive(self->card_action, can_disconnect);
    } else {
        gtk_widget_hide(self->card_action);
    }

    update_toggle(self, snapshot, snapshot->busy);
    gtk_button_set_label(GTK_BUTTON(self->scan_button),
                         snapshot->scanning ? "SCANNING" : "SCAN");
    gtk_widget_set_sensitive(self->scan_button, can_scan);
    gtk_widget_set_sensitive(self->hidden_button, can_hidden);

    n_networks = snapshot->networks->len;
    n_profiles = snapshot->profiles->len;
    {
        char *label = g_strdup_printf("NETWORKS  %u", n_networks);

        gtk_button_set_label(GTK_BUTTON(self->networks_tab), label);
        g_free(label);
        label = g_strdup_printf("PROFILES  %u", n_profiles);
        gtk_button_set_label(GTK_BUTTON(self->profiles_tab), label);
        g_free(label);
    }

    render_views(self, snapshot);
    if (!self->notice_active)
        update_feedback_summary(self);
    reichwifi_snapshot_free(snapshot);
}

gboolean
reichwifi_browser_scan(ReichwifiBrowser *self)
{
    g_return_val_if_fail(REICHWIFI_IS_BROWSER(self), FALSE);
    if (self->backend == NULL)
        return FALSE;
    return reichwifi_backend_scan(self->backend);
}

void
reichwifi_browser_focus_default(ReichwifiBrowser *self)
{
    g_return_if_fail(REICHWIFI_IS_BROWSER(self));
    if (self->search_entry != NULL)
        gtk_widget_grab_focus(self->search_entry);
}

/* ------------------------------------------------------------------------- */
/* Connect attempts and prompts                                              */
/* ------------------------------------------------------------------------- */

static ConnectAttempt *
attempt_new(void)
{
    return g_new0(ConnectAttempt, 1);
}

static void
attempt_free(ConnectAttempt *attempt)
{
    if (attempt == NULL)
        return;
    if (attempt->network != NULL)
        reichwifi_network_free(attempt->network);
    g_free(attempt->profile_uuid);
    g_free(attempt->hidden_ssid);
    g_free(attempt);
}

static void
clear_attempt(ReichwifiBrowser *self)
{
    attempt_free(self->attempt);
    self->attempt = NULL;
}

static void on_password_prompt_done(ReichwifiPromptKind kind, gboolean accepted,
                                    const ReichwifiPromptValues *values,
                                    gpointer user_data);
static void on_hidden_prompt_done(ReichwifiPromptKind kind, gboolean accepted,
                                  const ReichwifiPromptValues *values,
                                  gpointer user_data);
static void on_forget_prompt_done(ReichwifiPromptKind kind, gboolean accepted,
                                  const ReichwifiPromptValues *values,
                                  gpointer user_data);

static void
show_password_prompt(ReichwifiBrowser *self, ConnectAttempt *attempt, const char *message)
{
    ReichwifiPromptOptions options = {0};

    if (attempt == NULL || attempt->network == NULL || self->prompt_attempt != NULL) {
        attempt_free(attempt);
        return;
    }
    options.name = attempt->network->name;
    options.security = attempt->network->security;
    options.message = message;
    self->prompt_attempt = attempt;
    if (!reichwifi_prompt_show(GTK_OVERLAY(self), REICHWIFI_PROMPT_PASSWORD, &options,
                               on_password_prompt_done, self)) {
        attempt_free(self->prompt_attempt);
        self->prompt_attempt = NULL;
    }
}

static void
show_hidden_prompt(ReichwifiBrowser *self, ConnectAttempt *attempt, const char *message)
{
    ReichwifiPromptOptions options = {0};

    if (attempt == NULL || self->prompt_attempt != NULL) {
        attempt_free(attempt);
        return;
    }
    options.initial_ssid = attempt->hidden_ssid;
    options.message = message;
    self->prompt_attempt = attempt;
    if (!reichwifi_prompt_show(GTK_OVERLAY(self), REICHWIFI_PROMPT_HIDDEN, &options,
                               on_hidden_prompt_done, self)) {
        attempt_free(self->prompt_attempt);
        self->prompt_attempt = NULL;
    }
}

static void
on_password_prompt_done(ReichwifiPromptKind kind, gboolean accepted,
                        const ReichwifiPromptValues *values, gpointer user_data)
{
    ReichwifiBrowser *self = user_data;
    ConnectAttempt *attempt = self->prompt_attempt;
    (void) kind;

    self->prompt_attempt = NULL;
    if (attempt == NULL)
        return;

    if (accepted && values != NULL && values->password != NULL) {
        if (reichwifi_backend_connect_network(self->backend, attempt->network,
                                              values->password)) {
            clear_attempt(self);
            self->attempt = attempt;
            return;
        }
    }
    attempt_free(attempt);
}

static void
on_hidden_prompt_done(ReichwifiPromptKind kind, gboolean accepted,
                      const ReichwifiPromptValues *values, gpointer user_data)
{
    ReichwifiBrowser *self = user_data;
    ConnectAttempt *attempt = self->prompt_attempt;
    (void) kind;

    self->prompt_attempt = NULL;
    if (attempt == NULL)
        return;

    if (accepted && values != NULL && values->ssid != NULL) {
        if (reichwifi_backend_connect_hidden(self->backend, values->ssid,
                                             values->password)) {
            attempt->hidden = TRUE;
            attempt->security = values->password != NULL && *values->password != '\0'
                                    ? REICHWIFI_SECURITY_WPA2
                                    : REICHWIFI_SECURITY_OPEN;
            g_free(attempt->hidden_ssid);
            attempt->hidden_ssid = g_strdup(values->ssid);
            clear_attempt(self);
            self->attempt = attempt;
            return;
        }
    }
    attempt_free(attempt);
}

static void
on_forget_prompt_done(ReichwifiPromptKind kind, gboolean accepted,
                      const ReichwifiPromptValues *values, gpointer user_data)
{
    ReichwifiBrowser *self = user_data;
    char *uuid = self->forget_uuid;
    (void) kind;
    (void) values;

    self->forget_uuid = NULL;
    if (accepted && uuid != NULL)
        reichwifi_backend_forget_profile(self->backend, uuid);
    g_free(uuid);
}

static void
show_forget_prompt(ReichwifiBrowser *self, const ReichwifiProfile *profile)
{
    ReichwifiPromptOptions options = {0};

    if (profile == NULL || reichwifi_prompt_is_open(GTK_OVERLAY(self)))
        return;
    options.name = profile->name;
    self->forget_uuid = g_strdup(profile->uuid);
    if (!reichwifi_prompt_show(GTK_OVERLAY(self), REICHWIFI_PROMPT_FORGET, &options,
                               on_forget_prompt_done, self)) {
        g_clear_pointer(&self->forget_uuid, g_free);
    }
}

static void
start_connect_network(ReichwifiBrowser *self, const ReichwifiNetwork *network)
{
    ConnectAttempt *attempt;

    if (self->backend == NULL || network == NULL)
        return;

    if (network->saved && network->connection_uuid != NULL) {
        attempt = attempt_new();
        attempt->profile_uuid = g_strdup(network->connection_uuid);
        if (reichwifi_backend_connect_profile(self->backend, network->connection_uuid)) {
            clear_attempt(self);
            self->attempt = attempt;
        } else {
            attempt_free(attempt);
        }
        return;
    }

    attempt = attempt_new();
    attempt->network = reichwifi_network_copy(network);
    attempt->security = network->security;

    if (reichwifi_security_needs_password(network->security)) {
        show_password_prompt(self, attempt, NULL);
        return;
    }

    if (reichwifi_backend_connect_network(self->backend, network, NULL)) {
        clear_attempt(self);
        self->attempt = attempt;
    } else {
        attempt_free(attempt);
    }
}

static void
on_backend_connect_failed(ReichwifiBackend *backend, const char *name,
                          const char *message, gboolean retryable, gpointer user_data)
{
    ReichwifiBrowser *self = user_data;
    ConnectAttempt *attempt;
    (void) backend;
    (void) name;

    attempt = self->attempt;
    self->attempt = NULL;
    if (attempt == NULL)
        return;

    if (retryable && attempt->hidden) {
        show_hidden_prompt(self, attempt, message);
        return;
    }
    if (retryable && attempt->network != NULL &&
        reichwifi_security_needs_password(attempt->network->security)) {
        show_password_prompt(self, attempt, message);
        return;
    }
    attempt_free(attempt);
}

static void
on_backend_notice(ReichwifiBackend *backend, gint level, const gchar *message,
                  gpointer user_data)
{
    ReichwifiBrowser *self = user_data;
    (void) backend;

    if (level == REICHWIFI_NOTICE_SUCCESS)
        clear_attempt(self);
    show_notice(self, level, message);
}

static void
on_backend_changed(ReichwifiBackend *backend, gpointer user_data)
{
    (void) backend;
    reichwifi_browser_refresh(user_data);
}

/* ------------------------------------------------------------------------- */
/* Widget callbacks                                                          */
/* ------------------------------------------------------------------------- */

static void
on_networks_connect(ReichwifiNetworksView *view, ReichwifiNetwork *network,
                    gpointer user_data)
{
    (void) view;
    start_connect_network(user_data, network);
}

static void
on_networks_disconnect(ReichwifiNetworksView *view, ReichwifiNetwork *network,
                       gpointer user_data)
{
    ReichwifiBrowser *self = user_data;
    (void) view;
    (void) network;
    reichwifi_backend_disconnect(self->backend);
}

static void
on_profiles_connect(ReichwifiProfilesView *view, ReichwifiProfile *profile,
                    gpointer user_data)
{
    ReichwifiBrowser *self = user_data;
    ConnectAttempt *attempt;
    (void) view;

    if (profile == NULL || profile->uuid == NULL)
        return;
    attempt = attempt_new();
    attempt->profile_uuid = g_strdup(profile->uuid);
    if (reichwifi_backend_connect_profile(self->backend, profile->uuid)) {
        clear_attempt(self);
        self->attempt = attempt;
    } else {
        attempt_free(attempt);
    }
}

static void
on_profiles_disconnect(ReichwifiProfilesView *view, ReichwifiProfile *profile,
                       gpointer user_data)
{
    ReichwifiBrowser *self = user_data;
    (void) view;
    (void) profile;
    reichwifi_backend_disconnect(self->backend);
}

static void
on_profiles_forget(ReichwifiProfilesView *view, ReichwifiProfile *profile,
                   gpointer user_data)
{
    (void) view;
    show_forget_prompt(user_data, profile);
}

static void
on_profiles_autoconnect(ReichwifiProfilesView *view, ReichwifiProfile *profile,
                        gboolean enabled, gpointer user_data)
{
    ReichwifiBrowser *self = user_data;
    (void) view;

    if (profile != NULL && profile->uuid != NULL)
        reichwifi_backend_set_autoconnect(self->backend, profile->uuid, enabled);
}

static void
on_card_action_clicked(GtkButton *button, gpointer user_data)
{
    ReichwifiBrowser *self = user_data;
    (void) button;
    reichwifi_backend_disconnect(self->backend);
}

static void
on_toggle_clicked(GtkButton *button, gpointer user_data)
{
    ReichwifiBrowser *self = user_data;
    (void) button;
    reichwifi_backend_set_wifi_enabled(self->backend, !self->wifi_enabled);
}

static void
on_scan_clicked(GtkButton *button, gpointer user_data)
{
    (void) button;
    reichwifi_browser_scan(user_data);
}

static void
on_hidden_clicked(GtkButton *button, gpointer user_data)
{
    ReichwifiBrowser *self = user_data;
    ConnectAttempt *attempt;
    (void) button;

    if (reichwifi_prompt_is_open(GTK_OVERLAY(self)))
        return;
    attempt = attempt_new();
    attempt->hidden = TRUE;
    show_hidden_prompt(self, attempt, NULL);
}

static void
on_search_changed(GtkEditable *editable, gpointer user_data)
{
    (void) editable;
    render_views_only(user_data);
}

static void
on_tab_clicked(GtkToggleButton *button, gpointer user_data)
{
    ReichwifiBrowser *self = user_data;
    gboolean profiles;

    if (self->updating_tabs)
        return;
    profiles = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "rw-profiles-tab"));
    self->profiles_active = profiles;
    self->updating_tabs = TRUE;
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(self->networks_tab), !profiles);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(self->profiles_tab), profiles);
    self->updating_tabs = FALSE;
    gtk_stack_set_visible_child_name(GTK_STACK(self->stack),
                                     profiles ? "profiles" : "networks");
}

/* ------------------------------------------------------------------------- */
/* Keyboard and lifecycle                                                    */
/* ------------------------------------------------------------------------- */

gboolean
reichwifi_browser_handle_key(ReichwifiBrowser *self, GdkEventKey *event)
{
    const gboolean ctrl = (event->state & GDK_CONTROL_MASK) != 0;

    g_return_val_if_fail(REICHWIFI_IS_BROWSER(self), FALSE);

    if (event->keyval == GDK_KEY_Escape) {
        if (reichwifi_prompt_is_open(GTK_OVERLAY(self))) {
            reichwifi_prompt_cancel(GTK_OVERLAY(self));
            return TRUE;
        }
        if (gtk_widget_has_focus(self->search_entry) &&
            *gtk_entry_get_text(GTK_ENTRY(self->search_entry)) != '\0') {
            gtk_entry_set_text(GTK_ENTRY(self->search_entry), "");
            return TRUE;
        }
        return FALSE;
    }

    if (ctrl && (event->keyval == GDK_KEY_f || event->keyval == GDK_KEY_F)) {
        gtk_widget_grab_focus(self->search_entry);
        gtk_editable_set_position(GTK_EDITABLE(self->search_entry), -1);
        return TRUE;
    }

    if (event->keyval == GDK_KEY_F5 ||
        (ctrl && (event->keyval == GDK_KEY_r || event->keyval == GDK_KEY_R))) {
        if (self->can_scan)
            reichwifi_browser_scan(self);
        return TRUE;
    }
    return FALSE;
}

void
reichwifi_browser_dismiss(ReichwifiBrowser *self)
{
    g_return_if_fail(REICHWIFI_IS_BROWSER(self));
    if (reichwifi_prompt_is_open(GTK_OVERLAY(self)))
        reichwifi_prompt_cancel(GTK_OVERLAY(self));
}

static gboolean
on_key_press(GtkWidget *widget, GdkEventKey *event, gpointer user_data)
{
    (void) user_data;
    return reichwifi_browser_handle_key(REICHWIFI_BROWSER(widget), event);
}

static GtkWidget *
make_button(const char *label, const char *const *classes, gsize n_classes)
{
    GtkWidget *button = gtk_button_new_with_label(label);

    for (gsize i = 0; i < n_classes; i++)
        reichwifi_widget_add_class(button, classes[i]);
    gtk_widget_set_valign(button, GTK_ALIGN_CENTER);
    return button;
}

static void
reichwifi_browser_dispose(GObject *object)
{
    ReichwifiBrowser *self = REICHWIFI_BROWSER(object);

    if (self->notice_timeout_id != 0) {
        g_source_remove(self->notice_timeout_id);
        self->notice_timeout_id = 0;
    }
    if (self->backend != NULL) {
        g_signal_handlers_disconnect_by_data(self->backend, self);
        g_clear_object(&self->backend);
    }
    clear_attempt(self);
    attempt_free(self->prompt_attempt);
    self->prompt_attempt = NULL;
    g_clear_pointer(&self->forget_uuid, g_free);
    G_OBJECT_CLASS(reichwifi_browser_parent_class)->dispose(object);
}

static gboolean
reichwifi_browser_draw(GtkWidget *widget, cairo_t *cr)
{
    reichwifi_backdrop_paint(cr, gtk_widget_get_allocated_width(widget),
                             gtk_widget_get_allocated_height(widget));
    return GTK_WIDGET_CLASS(reichwifi_browser_parent_class)->draw(widget, cr);
}

static void
reichwifi_browser_class_init(ReichwifiBrowserClass *klass)
{
    GObjectClass *object_class = G_OBJECT_CLASS(klass);
    GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);

    object_class->dispose = reichwifi_browser_dispose;
    widget_class->draw = reichwifi_browser_draw;
}

static void
reichwifi_browser_init(ReichwifiBrowser *self)
{
    GtkWidget *topline;
    GtkWidget *header;
    GtkWidget *title;
    GtkWidget *card_text;
    GtkWidget *card_action;
    GtkWidget *toolbar;
    GtkWidget *tabs;
    GtkWidget *content;
    GtkWidget *footer;
    static const char *const btn_classes[] = {"rw-btn"};
    static const char *const toggle_classes[] = {"rw-btn", "rw-toggle"};
    static const char *const tab_classes[] = {"rw-tab"};

    reichwifi_theme_install();
    reichwifi_widget_add_class(GTK_WIDGET(self), "rw-browser");
    gtk_widget_set_size_request(GTK_WIDGET(self), 472, -1);

    self->root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(self), self->root);
    gtk_widget_set_halign(self->root, GTK_ALIGN_FILL);
    gtk_widget_set_valign(self->root, GTK_ALIGN_FILL);
    gtk_widget_set_hexpand(self->root, TRUE);
    gtk_widget_set_vexpand(self->root, TRUE);

    topline = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    reichwifi_widget_add_class(topline, "rw-topline");
    gtk_box_pack_start(GTK_BOX(self->root), topline, FALSE, FALSE, 0);

    header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    reichwifi_widget_add_class(header, "rw-header");
    title = reichwifi_text_label_new("Wi-Fi", "rw-title");
    gtk_widget_set_hexpand(title, TRUE);
    gtk_box_pack_start(GTK_BOX(header), title, TRUE, TRUE, 0);
    self->status_tag = reichwifi_text_label_new("[CONNECTING]", "rw-status-tag");
    gtk_label_set_xalign(GTK_LABEL(self->status_tag), 0.5f);
    gtk_widget_set_valign(self->status_tag, GTK_ALIGN_CENTER);
    gtk_box_pack_end(GTK_BOX(header), self->status_tag, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(self->root), header, FALSE, FALSE, 0);

    self->card = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    reichwifi_widget_add_class(self->card, "rw-card");
    card_text = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_hexpand(card_text, TRUE);
    self->card_title = reichwifi_text_label_new("Connecting to NetworkManager...",
                                                 "rw-card-title");
    gtk_label_set_ellipsize(GTK_LABEL(self->card_title), PANGO_ELLIPSIZE_END);
    self->card_meta = reichwifi_text_label_new("", "rw-card-meta");
    gtk_label_set_ellipsize(GTK_LABEL(self->card_meta), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(card_text), self->card_title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card_text), self->card_meta, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(self->card), card_text, TRUE, TRUE, 0);

    self->card_spinner = gtk_spinner_new();
    reichwifi_widget_add_class(self->card_spinner, "rw-spinner");
    gtk_widget_set_valign(self->card_spinner, GTK_ALIGN_CENTER);
    gtk_widget_set_no_show_all(self->card_spinner, TRUE);
    gtk_box_pack_end(GTK_BOX(self->card), self->card_spinner, FALSE, FALSE, 0);

    card_action = gtk_button_new_with_label("DISCONNECT");
    reichwifi_widget_add_class(card_action, "rw-btn");
    reichwifi_widget_add_class(card_action, "rw-btn-sm");
    reichwifi_widget_add_class(card_action, "rw-btn-danger");
    gtk_widget_set_valign(card_action, GTK_ALIGN_CENTER);
    gtk_widget_set_no_show_all(card_action, TRUE);
    self->card_action = card_action;
    g_signal_connect(card_action, "clicked", G_CALLBACK(on_card_action_clicked), self);
    gtk_box_pack_end(GTK_BOX(self->card), card_action, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(self->root), self->card, FALSE, FALSE, 0);

    toolbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    reichwifi_widget_add_class(toolbar, "rw-toolbar");

    self->wifi_toggle = make_button("WIFI: OFF", toggle_classes, G_N_ELEMENTS(toggle_classes));
    g_signal_connect(self->wifi_toggle, "clicked", G_CALLBACK(on_toggle_clicked), self);
    gtk_box_pack_start(GTK_BOX(toolbar), self->wifi_toggle, FALSE, FALSE, 0);

    self->scan_button = make_button("SCAN", btn_classes, G_N_ELEMENTS(btn_classes));
    g_signal_connect(self->scan_button, "clicked", G_CALLBACK(on_scan_clicked), self);
    gtk_box_pack_start(GTK_BOX(toolbar), self->scan_button, FALSE, FALSE, 0);

    self->hidden_button = make_button("HIDDEN", btn_classes, G_N_ELEMENTS(btn_classes));
    gtk_widget_set_tooltip_text(self->hidden_button, "Connect to a hidden network");
    g_signal_connect(self->hidden_button, "clicked", G_CALLBACK(on_hidden_clicked), self);
    gtk_box_pack_start(GTK_BOX(toolbar), self->hidden_button, FALSE, FALSE, 0);

    self->search_entry = gtk_entry_new();
    reichwifi_widget_add_class(self->search_entry, "rw-search");
    gtk_entry_set_placeholder_text(GTK_ENTRY(self->search_entry), "filter");
    gtk_widget_set_hexpand(self->search_entry, TRUE);
    gtk_widget_set_valign(self->search_entry, GTK_ALIGN_CENTER);
    g_signal_connect(self->search_entry, "changed", G_CALLBACK(on_search_changed), self);
    gtk_box_pack_start(GTK_BOX(toolbar), self->search_entry, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(self->root), toolbar, FALSE, FALSE, 0);

    tabs = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    reichwifi_widget_add_class(tabs, "rw-tabs");
    self->networks_tab = gtk_toggle_button_new_with_label("NETWORKS  0");
    self->profiles_tab = gtk_toggle_button_new_with_label("PROFILES  0");
    reichwifi_widget_add_class(self->networks_tab, tab_classes[0]);
    reichwifi_widget_add_class(self->profiles_tab, tab_classes[0]);
    gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(self->networks_tab), FALSE);
    gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(self->profiles_tab), FALSE);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(self->networks_tab), TRUE);
    g_object_set_data(G_OBJECT(self->networks_tab), "rw-profiles-tab", GINT_TO_POINTER(0));
    g_object_set_data(G_OBJECT(self->profiles_tab), "rw-profiles-tab", GINT_TO_POINTER(1));
    g_signal_connect(self->networks_tab, "toggled", G_CALLBACK(on_tab_clicked), self);
    g_signal_connect(self->profiles_tab, "toggled", G_CALLBACK(on_tab_clicked), self);
    gtk_box_pack_start(GTK_BOX(tabs), self->networks_tab, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(tabs), self->profiles_tab, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(self->root), tabs, FALSE, FALSE, 0);

    content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    reichwifi_widget_add_class(content, "rw-content");
    self->stack = gtk_stack_new();
    self->networks_view = reichwifi_networks_view_new();
    self->profiles_view = reichwifi_profiles_view_new();
    gtk_stack_add_named(GTK_STACK(self->stack), self->networks_view, "networks");
    gtk_stack_add_named(GTK_STACK(self->stack), self->profiles_view, "profiles");
    gtk_stack_set_visible_child_name(GTK_STACK(self->stack), "networks");
    gtk_box_pack_start(GTK_BOX(content), self->stack, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(self->root), content, TRUE, TRUE, 0);

    g_signal_connect(self->networks_view, "connect-requested",
                     G_CALLBACK(on_networks_connect), self);
    g_signal_connect(self->networks_view, "disconnect-requested",
                     G_CALLBACK(on_networks_disconnect), self);
    g_signal_connect(self->profiles_view, "connect-requested",
                     G_CALLBACK(on_profiles_connect), self);
    g_signal_connect(self->profiles_view, "disconnect-requested",
                     G_CALLBACK(on_profiles_disconnect), self);
    g_signal_connect(self->profiles_view, "forget-requested",
                     G_CALLBACK(on_profiles_forget), self);
    g_signal_connect(self->profiles_view, "autoconnect-requested",
                     G_CALLBACK(on_profiles_autoconnect), self);

    footer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    reichwifi_widget_add_class(footer, "rw-footer");
    self->feedback = reichwifi_text_label_new("> starting...", "rw-feedback");
    gtk_label_set_ellipsize(GTK_LABEL(self->feedback), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(footer), self->feedback, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(self->root), footer, FALSE, FALSE, 0);

    gtk_widget_show_all(self->root);
    gtk_stack_set_visible_child_name(GTK_STACK(self->stack), "networks");
    gtk_widget_hide(self->card_spinner);
    gtk_widget_hide(self->card_action);
    g_signal_connect(self, "key-press-event", G_CALLBACK(on_key_press), NULL);
    gtk_widget_show(GTK_WIDGET(self));
}

GtkWidget *
reichwifi_browser_new(ReichwifiBackend *backend, gboolean popup_mode)
{
    ReichwifiBrowser *self;

    g_return_val_if_fail(REICHWIFI_IS_BACKEND(backend), NULL);
    self = g_object_new(REICHWIFI_TYPE_BROWSER, NULL);
    self->backend = g_object_ref(backend);
    self->popup_mode = popup_mode;

    g_signal_connect(backend, "changed", G_CALLBACK(on_backend_changed), self);
    g_signal_connect(backend, "busy-changed", G_CALLBACK(on_backend_changed), self);
    g_signal_connect(backend, "notice", G_CALLBACK(on_backend_notice), self);
    g_signal_connect(backend, "connect-failed",
                     G_CALLBACK(on_backend_connect_failed), self);

    reichwifi_browser_refresh(self);
    return GTK_WIDGET(self);
}
