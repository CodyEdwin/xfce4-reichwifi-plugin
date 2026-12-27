#include "wifi-prompt.h"

#include <string.h>

#include "wifi-theme.h"

#define PROMPT_KEY "reichwifi-prompt"

typedef struct {
    GtkOverlay *overlay;
    GtkWidget *layer;
    GtkWidget *ssid_entry;
    GtkWidget *password_entry;
    GtkWidget *show_button;
    GtkWidget *error_label;
    GtkWidget *primary_button;
    GtkWidget *cancel_button;
    ReichwifiPromptKind kind;
    ReichwifiSecurity security;
    ReichwifiPromptDone done;
    gpointer user_data;
    char *name;
    gboolean password_visible;
    gboolean closing;
} Prompt;

static void
prompt_free(gpointer data)
{
    Prompt *prompt = data;

    if (prompt == NULL)
        return;
    if (prompt->layer != NULL) {
        g_signal_handlers_disconnect_by_data(prompt->layer, prompt);
        if (prompt->ssid_entry != NULL)
            g_signal_handlers_disconnect_by_data(prompt->ssid_entry, prompt);
        if (prompt->password_entry != NULL)
            g_signal_handlers_disconnect_by_data(prompt->password_entry, prompt);
        if (prompt->show_button != NULL)
            g_signal_handlers_disconnect_by_data(prompt->show_button, prompt);
        if (prompt->primary_button != NULL)
            g_signal_handlers_disconnect_by_data(prompt->primary_button, prompt);
        if (prompt->cancel_button != NULL)
            g_signal_handlers_disconnect_by_data(prompt->cancel_button, prompt);
        gtk_widget_destroy(prompt->layer);
        prompt->layer = NULL;
    }
    g_free(prompt->name);
    g_free(prompt);
}

static void
prompt_set_error(Prompt *prompt, const char *message)
{
    gtk_label_set_text(GTK_LABEL(prompt->error_label),
                       message != NULL ? message : "");
}

static void
prompt_finish(Prompt *prompt, gboolean accepted)
{
    ReichwifiPromptKind kind;
    ReichwifiPromptDone done;
    gpointer user_data;
    ReichwifiPromptValues values = {0};
    GtkOverlay *overlay;

    if (prompt == NULL || prompt->closing)
        return;
    prompt->closing = TRUE;

    kind = prompt->kind;
    done = prompt->done;
    user_data = prompt->user_data;
    overlay = prompt->overlay;

    if (accepted) {
        if (prompt->ssid_entry != NULL)
            values.ssid = g_strdup(gtk_entry_get_text(GTK_ENTRY(prompt->ssid_entry)));
        if (prompt->password_entry != NULL)
            values.password = g_strdup(gtk_entry_get_text(GTK_ENTRY(prompt->password_entry)));
    }

    g_object_set_data(G_OBJECT(overlay), PROMPT_KEY, NULL);
    if (done != NULL)
        done(kind, accepted, accepted ? &values : NULL, user_data);
    g_free(values.ssid);
    g_free(values.password);
}

static const char *
password_requirement(ReichwifiSecurity security)
{
    if (security == REICHWIFI_SECURITY_WPA3)
        return "Password must be 8-63 characters.";
    return "Password must be 8-63 characters or 64 hex digits.";
}

static void
prompt_submit(Prompt *prompt)
{
    if (prompt->kind == REICHWIFI_PROMPT_PASSWORD) {
        const char *password = gtk_entry_get_text(GTK_ENTRY(prompt->password_entry));

        if (!reichwifi_security_password_valid(prompt->security, password)) {
            prompt_set_error(prompt, password_requirement(prompt->security));
            gtk_widget_grab_focus(prompt->password_entry);
            return;
        }
        prompt_finish(prompt, TRUE);
        return;
    }

    if (prompt->kind == REICHWIFI_PROMPT_HIDDEN) {
        const char *ssid = gtk_entry_get_text(GTK_ENTRY(prompt->ssid_entry));
        const char *password = gtk_entry_get_text(GTK_ENTRY(prompt->password_entry));
        const gsize ssid_length = ssid != NULL ? strlen(ssid) : 0;

        if (ssid_length == 0 || ssid_length > 32) {
            prompt_set_error(prompt, "SSID must be 1-32 bytes.");
            gtk_widget_grab_focus(prompt->ssid_entry);
            return;
        }
        if (password != NULL && *password != '\0' &&
            !reichwifi_security_password_valid(REICHWIFI_SECURITY_WPA2, password)) {
            prompt_set_error(prompt, password_requirement(REICHWIFI_SECURITY_WPA2));
            gtk_widget_grab_focus(prompt->password_entry);
            return;
        }
        prompt_finish(prompt, TRUE);
        return;
    }

    prompt_finish(prompt, TRUE);
}

static void
on_submit_clicked(GtkButton *button, gpointer user_data)
{
    (void) button;
    prompt_submit(user_data);
}

static void
on_cancel_clicked(GtkButton *button, gpointer user_data)
{
    (void) button;
    prompt_finish(user_data, FALSE);
}

static void
on_entry_activate(GtkEntry *entry, gpointer user_data)
{
    (void) entry;
    prompt_submit(user_data);
}

static void
on_show_clicked(GtkButton *button, gpointer user_data)
{
    Prompt *prompt = user_data;

    prompt->password_visible = !prompt->password_visible;
    gtk_entry_set_visibility(GTK_ENTRY(prompt->password_entry), prompt->password_visible);
    gtk_button_set_label(button, prompt->password_visible ? "HIDE" : "SHOW");
    gtk_widget_grab_focus(prompt->password_entry);
    gtk_editable_set_position(GTK_EDITABLE(prompt->password_entry), -1);
}

static GtkWidget *
make_entry(const char *placeholder, gboolean password, GtkWidget **out_entry)
{
    GtkWidget *entry = gtk_entry_new();

    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), placeholder);
    gtk_entry_set_visibility(GTK_ENTRY(entry), !password);
    gtk_entry_set_input_purpose(GTK_ENTRY(entry),
                                password ? GTK_INPUT_PURPOSE_PASSWORD
                                         : GTK_INPUT_PURPOSE_FREE_FORM);
    reichwifi_widget_add_class(entry, "rw-entry");
    gtk_widget_set_hexpand(entry, TRUE);
    if (out_entry != NULL)
        *out_entry = entry;
    return entry;
}

static GtkWidget *
make_password_row(Prompt *prompt, const char *placeholder)
{
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *entry = make_entry(placeholder, TRUE, &prompt->password_entry);
    GtkWidget *show = gtk_button_new_with_label("SHOW");

    reichwifi_widget_add_class(show, "rw-btn");
    reichwifi_widget_add_class(show, "rw-btn-sm");
    gtk_widget_set_valign(show, GTK_ALIGN_CENTER);
    prompt->show_button = show;

    gtk_box_pack_start(GTK_BOX(row), entry, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row), show, FALSE, FALSE, 0);
    return row;
}

gboolean
reichwifi_prompt_is_open(GtkOverlay *overlay)
{
    return overlay != NULL &&
           g_object_get_data(G_OBJECT(overlay), PROMPT_KEY) != NULL;
}

void
reichwifi_prompt_cancel(GtkOverlay *overlay)
{
    Prompt *prompt;

    if (overlay == NULL)
        return;
    prompt = g_object_get_data(G_OBJECT(overlay), PROMPT_KEY);
    if (prompt != NULL)
        prompt_finish(prompt, FALSE);
}

void
reichwifi_prompt_set_error(GtkOverlay *overlay, const char *message)
{
    Prompt *prompt;

    if (overlay == NULL)
        return;
    prompt = g_object_get_data(G_OBJECT(overlay), PROMPT_KEY);
    if (prompt != NULL)
        prompt_set_error(prompt, message);
}

gboolean
reichwifi_prompt_show(GtkOverlay *overlay, ReichwifiPromptKind kind,
                      const ReichwifiPromptOptions *options,
                      ReichwifiPromptDone done, gpointer user_data)
{
    Prompt *prompt;
    GtkWidget *card;
    GtkWidget *title;
    GtkWidget *desc = NULL;
    GtkWidget *error;
    GtkWidget *buttons;
    GtkWidget *cancel;
    GtkWidget *primary;
    char *title_text = NULL;
    char *desc_text = NULL;
    const char *primary_label = "CONNECT";
    gboolean danger = FALSE;
    gboolean has_password = FALSE;

    if (overlay == NULL || reichwifi_prompt_is_open(overlay))
        return FALSE;

    reichwifi_theme_install();
    prompt = g_new0(Prompt, 1);
    prompt->overlay = overlay;
    prompt->kind = kind;
    prompt->security = options != NULL ? options->security : REICHWIFI_SECURITY_UNKNOWN;
    prompt->done = done;
    prompt->user_data = user_data;
    prompt->name = g_strdup(options != NULL ? options->name : NULL);

    prompt->layer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    reichwifi_widget_add_class(prompt->layer, "rw-prompt-layer");
    gtk_widget_set_halign(prompt->layer, GTK_ALIGN_FILL);
    gtk_widget_set_valign(prompt->layer, GTK_ALIGN_FILL);
    gtk_widget_set_hexpand(prompt->layer, TRUE);
    gtk_widget_set_vexpand(prompt->layer, TRUE);

    card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 9);
    reichwifi_widget_add_class(card, "rw-prompt");
    gtk_widget_set_halign(card, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(card, GTK_ALIGN_CENTER);
    gtk_widget_set_size_request(card, 346, -1);
    gtk_widget_set_margin_start(card, 24);
    gtk_widget_set_margin_end(card, 24);
    gtk_widget_set_margin_top(card, 24);
    gtk_widget_set_margin_bottom(card, 24);
    gtk_box_pack_start(GTK_BOX(prompt->layer), card, TRUE, TRUE, 0);

    switch (kind) {
    case REICHWIFI_PROMPT_PASSWORD:
        title_text = g_strdup("AUTHENTICATE");
        desc_text = g_strdup_printf("\"%s\"  ·  %s",
                                    options != NULL && options->name != NULL
                                        ? options->name
                                        : "Unknown",
                                    reichwifi_security_label(prompt->security));
        has_password = TRUE;
        break;
    case REICHWIFI_PROMPT_HIDDEN:
        title_text = g_strdup("HIDDEN NETWORK");
        desc_text = g_strdup("Leave password empty for an open network.");
        has_password = TRUE;
        break;
    case REICHWIFI_PROMPT_FORGET:
    default:
        title_text = g_strdup("FORGET NETWORK");
        desc_text = g_strdup_printf("Remove saved profile \"%s\"?",
                                    options != NULL && options->name != NULL
                                        ? options->name
                                        : "Unknown");
        primary_label = "FORGET";
        danger = TRUE;
        break;
    }

    if (danger)
        reichwifi_widget_add_class(card, "rw-prompt-danger");

    title = reichwifi_text_label_new(title_text, "rw-prompt-title");
    gtk_widget_set_margin_bottom(title, 2);
    gtk_box_pack_start(GTK_BOX(card), title, FALSE, FALSE, 0);
    g_free(title_text);

    if (desc_text != NULL) {
        desc = reichwifi_text_label_new(desc_text, "rw-prompt-desc");
        gtk_label_set_line_wrap(GTK_LABEL(desc), TRUE);
        gtk_label_set_max_width_chars(GTK_LABEL(desc), 44);
        gtk_box_pack_start(GTK_BOX(card), desc, FALSE, FALSE, 0);
    }
    g_free(desc_text);

    if (kind == REICHWIFI_PROMPT_HIDDEN) {
        GtkWidget *ssid_label = reichwifi_text_label_new("SSID", "rw-field-label");
        GtkWidget *ssid = make_entry("SSID", FALSE, &prompt->ssid_entry);

        gtk_widget_set_margin_top(ssid_label, 2);
        gtk_box_pack_start(GTK_BOX(card), ssid_label, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(card), ssid, FALSE, FALSE, 0);
        if (options != NULL && options->initial_ssid != NULL)
            gtk_entry_set_text(GTK_ENTRY(ssid), options->initial_ssid);
        g_signal_connect(ssid, "activate", G_CALLBACK(on_entry_activate), prompt);
    }

    if (has_password) {
        GtkWidget *row = make_password_row(prompt, "password");

        if (kind == REICHWIFI_PROMPT_HIDDEN) {
            GtkWidget *pw_label = reichwifi_text_label_new("PASSWORD", "rw-field-label");
            gtk_box_pack_start(GTK_BOX(card), pw_label, FALSE, FALSE, 0);
        }
        g_signal_connect(prompt->show_button, "clicked",
                         G_CALLBACK(on_show_clicked), prompt);
        g_signal_connect(prompt->password_entry, "activate",
                         G_CALLBACK(on_entry_activate), prompt);
        gtk_box_pack_start(GTK_BOX(card), row, FALSE, FALSE, 0);
    }

    error = reichwifi_text_label_new(options != NULL ? options->message : NULL,
                                     "rw-prompt-error");
    gtk_label_set_line_wrap(GTK_LABEL(error), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(error), 46);
    gtk_widget_set_no_show_all(error, TRUE);
    gtk_widget_show(error);
    prompt->error_label = error;
    gtk_box_pack_start(GTK_BOX(card), error, FALSE, FALSE, 0);

    buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_halign(buttons, GTK_ALIGN_END);
    gtk_widget_set_margin_top(buttons, 4);

    cancel = gtk_button_new_with_label("CANCEL");
    reichwifi_widget_add_class(cancel, "rw-btn");
    primary = gtk_button_new_with_label(primary_label);
    reichwifi_widget_add_class(primary, "rw-btn");
    reichwifi_widget_add_class(primary, danger ? "rw-btn-danger" : "rw-btn-primary");
    prompt->cancel_button = cancel;
    prompt->primary_button = primary;

    g_signal_connect(cancel, "clicked", G_CALLBACK(on_cancel_clicked), prompt);
    g_signal_connect(primary, "clicked", G_CALLBACK(on_submit_clicked), prompt);
    gtk_box_pack_start(GTK_BOX(buttons), cancel, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(buttons), primary, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card), buttons, FALSE, FALSE, 0);

    g_object_set_data_full(G_OBJECT(overlay), PROMPT_KEY, prompt, prompt_free);
    gtk_overlay_add_overlay(overlay, prompt->layer);
    gtk_widget_show_all(prompt->layer);

    if (prompt->ssid_entry != NULL)
        gtk_widget_grab_focus(prompt->ssid_entry);
    else if (prompt->password_entry != NULL)
        gtk_widget_grab_focus(prompt->password_entry);
    else
        gtk_widget_grab_focus(cancel);

    return TRUE;
}
