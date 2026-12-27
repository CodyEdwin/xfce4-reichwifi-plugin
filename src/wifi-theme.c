#include "wifi-theme.h"

static const char *const reichwifi_css_chunks[] = {
    ".rw-browser {\n"
    "  color: #dbe9f7;\n"
    "  font-family: \"JetBrainsMono Nerd Font\", \"JetBrains Mono\", monospace;\n"
    "  font-size: 10pt;\n"
    "  border: 1px solid #223a52;\n"
    "}\n"
    ".rw-topline {\n"
    "  min-height: 2px;\n"
    "  background-image: linear-gradient(to right, #ff45c8, #35d6f5, #42f58d);\n"
    "}\n"
    ".rw-header { padding: 12px 16px 9px 16px; }\n"
    ".rw-title { font-size: 13pt; font-weight: 700; color: #eef9ff; }\n"
    ".rw-status-tag {\n"
    "  font-size: 8pt; font-weight: 700; padding: 2px 7px; border-radius: 2px;\n"
    "  border: 1px solid #2b465f; color: #8fb7d6; background-color: rgba(20, 38, 55, 0.7);\n"
    "}\n"
    ".rw-status-ok { color: #42f58d; border-color: #1e5a3d; background-color: rgba(66, 245, 141, 0.08); }\n"
    ".rw-status-warn { color: #ffc857; border-color: #5a431c; background-color: rgba(255, 200, 87, 0.08); }\n"
    ".rw-status-off { color: #ff7a8e; border-color: #5b2333; background-color: rgba(255, 84, 112, 0.08); }\n"
    ".rw-status-busy { color: #35d6f5; border-color: #1f4c63; background-color: rgba(53, 214, 245, 0.08); }\n"
    ".rw-card {\n"
    "  margin: 0 16px 12px 16px; padding: 10px 12px;\n"
    "  background-color: rgba(12, 18, 27, 0.88);\n"
    "  border: 1px solid #1e3349; border-left: 2px solid #35d6f5; border-radius: 3px;\n"
    "}\n"
    ".rw-card.rw-card-ok { border-left-color: #42f58d; }\n"
    ".rw-card.rw-card-off { border-left-color: #ff5470; }\n"
    ".rw-card.rw-card-warn { border-left-color: #ffc857; }\n"
    ".rw-card-title { font-size: 11.5pt; font-weight: 700; color: #f1f8ff; }\n"
    ".rw-card-meta { font-size: 8.5pt; color: #7e98b3; }\n",
    ".rw-toolbar { padding: 0 16px 10px 16px; }\n"
    ".rw-btn {\n"
    "  background-image: none; background-color: #0d1621; color: #b9d8ef;\n"
    "  border: 1px solid #26435d; border-radius: 2px; box-shadow: none; text-shadow: none;\n"
    "  padding: 5px 10px; min-height: 0; min-width: 0; font-size: 8.5pt; font-weight: 700;\n"
    "  -gtk-outline-radius: 2px;\n"
    "}\n"
    ".rw-btn:hover { background-color: #12283a; color: #e9faff; border-color: #3d789c; }\n"
    ".rw-btn:active { background-color: #0a1a27; }\n"
    ".rw-btn:focus { border-color: #35d6f5; }\n"
    ".rw-btn:disabled { color: #4d6176; border-color: #1b2a3a; background-color: #0a1018; }\n"
    ".rw-btn-sm { padding: 3px 7px; font-size: 7.8pt; }\n"
    ".rw-btn-accent { color: #35d6f5; border-color: #1f4c63; background-color: rgba(53, 214, 245, 0.08); }\n"
    ".rw-btn-accent:hover { color: #041018; background-color: #35d6f5; border-color: #35d6f5; }\n"
    ".rw-btn-accent:disabled { color: #35505f; background-color: #0a151d; border-color: #162a38; }\n"
    ".rw-btn-primary { color: #06131b; background-color: #35d6f5; border-color: #35d6f5; }\n"
    ".rw-btn-primary:hover { color: #041018; background-color: #6be4fb; border-color: #6be4fb; }\n"
    ".rw-btn-primary:disabled { color: #35505f; background-color: #10222e; border-color: #1b3445; }\n"
    ".rw-btn-danger { color: #ff8296; border-color: #5b2333; background-color: #1b0d13; }\n"
    ".rw-btn-danger:hover { color: #ffd6dd; background-color: #2c121b; border-color: #ff5470; }\n"
    ".rw-btn-danger:disabled { color: #5b3a43; border-color: #2b1a20; background-color: #110b0e; }\n"
    ".rw-toggle { border-left-width: 3px; min-width: 82px; }\n"
    ".rw-toggle.rw-on { color: #42f58d; border-color: #1e5a3d; background-color: #0b1a14; }\n"
    ".rw-toggle.rw-off { color: #ff7d91; border-color: #552430; background-color: #190d12; }\n"
    ".rw-toggle.rw-on:hover { color: #86ffbc; border-color: #42f58d; background-color: #0e241b; }\n"
    ".rw-toggle.rw-off:hover { color: #ffb1bd; border-color: #ff5470; background-color: #26121a; }\n"
    ".rw-toggle.rw-toggle-sm { padding: 3px 6px; font-size: 7.4pt; min-width: 0; }\n"
    ".rw-search {\n"
    "  background-image: none; background-color: #080d14; color: #e3effa;\n"
    "  border: 1px solid #223a52; border-radius: 2px; box-shadow: none;\n"
    "  padding: 4px 8px; min-height: 22px; font-size: 9pt; caret-color: #35d6f5;\n"
    "}\n"
    ".rw-search:focus { border-color: #35d6f5; }\n"
    ".rw-search selection { background-color: #1e4b63; color: #ffffff; }\n"
    ".rw-search placeholder { color: #4f667e; }\n",
    ".rw-tabs { border-bottom: 1px solid #1b2e42; }\n"
    ".rw-tab {\n"
    "  background: none; background-image: none; border: none; border-bottom: 2px solid transparent;\n"
    "  border-radius: 0; box-shadow: none; text-shadow: none; color: #6f8aa5;\n"
    "  padding: 7px 12px 6px 12px; font-size: 8.5pt; font-weight: 700; min-height: 0;\n"
    "}\n"
    ".rw-tab:hover { color: #c6e8ff; }\n"
    ".rw-tab:checked { color: #35d6f5; border-bottom-color: #35d6f5; background-color: rgba(53, 214, 245, 0.06); }\n"
    ".rw-content { padding: 0 16px 0 16px; }\n"
    ".rw-scroll { background-color: transparent; border: none; }\n"
    ".rw-scroll viewport { background-color: transparent; border: none; }\n"
    ".rw-scroll scrollbar { background-color: transparent; border: none; }\n"
    ".rw-scroll scrollbar slider {\n"
    "  min-width: 5px; min-height: 24px; border-radius: 2px;\n"
    "  background-color: #26435d; border: none;\n"
    "}\n"
    ".rw-scroll scrollbar slider:hover { background-color: #35d6f5; }\n"
    ".rw-list { background-color: transparent; }\n"
    ".rw-row {\n"
    "  background-color: rgba(10, 16, 24, 0.76);\n"
    "  border: 1px solid transparent; border-bottom-color: #162638;\n"
    "  padding: 7px 8px 7px 8px;\n"
    "}\n"
    ".rw-row:hover { background-color: rgba(16, 30, 44, 0.92); border-color: #23415c; }\n"
    ".rw-row.rw-row-active {\n"
    "  background-color: rgba(11, 31, 25, 0.86); border-left: 2px solid #42f58d;\n"
    "}\n"
    ".rw-row.rw-row-active:hover { background-color: rgba(14, 40, 32, 0.94); border-color: #2f6b50; }\n"
    ".rw-row-name { font-size: 10pt; font-weight: 700; color: #eaf5ff; }\n"
    ".rw-row-meta { font-size: 8pt; color: #7890a8; }\n"
    ".rw-row.rw-row-active .rw-row-name { color: #eafff5; }\n"
    ".rw-tag {\n"
    "  font-size: 7.2pt; font-weight: 700; padding: 1px 4px; border: 1px solid;\n"
    "  border-radius: 2px;\n"
    "}\n"
    ".rw-tag-saved { color: #ffcd6b; border-color: #5a431c; background-color: rgba(255, 200, 87, 0.08); }\n"
    ".rw-tag-active { color: #42f58d; border-color: #1e5a3d; background-color: rgba(66, 245, 141, 0.08); }\n"
    ".rw-tag-busy { color: #35d6f5; border-color: #1f4c63; background-color: rgba(53, 214, 245, 0.08); }\n"
    ".rw-empty-row {\n"
    "  background-color: transparent; border: none; padding: 0; min-height: 0;\n"
    "}\n"
    ".rw-empty { padding: 26px 10px; font-size: 9pt; color: #6f8aa5; }\n",
    ".rw-footer { padding: 7px 16px 11px 16px; border-top: 1px solid #162638; }\n"
    ".rw-feedback { font-size: 8.2pt; color: #6f8aa5; }\n"
    ".rw-feedback.rw-feedback-info { color: #8fb7d6; }\n"
    ".rw-feedback.rw-feedback-success { color: #42f58d; }\n"
    ".rw-feedback.rw-feedback-error { color: #ff6b82; }\n"
    ".rw-spinner { color: #35d6f5; }\n"
    ".rw-prompt-layer { background-color: rgba(3, 6, 10, 0.84); }\n"
    ".rw-prompt {\n"
    "  background-color: #0b121c; border: 1px solid #2a4863; border-top: 2px solid #35d6f5;\n"
    "  border-radius: 3px; padding: 18px 18px 16px 18px;\n"
    "}\n"
    ".rw-prompt.rw-prompt-danger { border-top-color: #ff5470; }\n"
    ".rw-prompt-title { font-size: 10.5pt; font-weight: 700; color: #7ce8ff; }\n"
    ".rw-prompt.rw-prompt-danger .rw-prompt-title { color: #ff8a9c; }\n"
    ".rw-prompt-desc { font-size: 9pt; color: #9ab4cc; }\n"
    ".rw-field-label { font-size: 7.4pt; font-weight: 700; color: #6f8aa5; }\n"
    ".rw-entry {\n"
    "  background-image: none; background-color: #070c12; color: #eaf5ff;\n"
    "  border: 1px solid #2a4259; border-radius: 2px; box-shadow: none;\n"
    "  padding: 7px 9px; caret-color: #35d6f5; font-size: 10pt;\n"
    "}\n"
    ".rw-entry:focus { border-color: #35d6f5; }\n"
    ".rw-entry selection { background-color: #1e4b63; color: #ffffff; }\n"
    ".rw-prompt-error { font-size: 8.2pt; color: #ff6b82; min-height: 14px; }\n"
    "#rw-window { background-color: #070a0f; }\n"
    "#rw-window.rw-window-transparent { background-color: transparent; }\n",
    "tooltip {\n"
    "  background-color: #0b121c; border: 1px solid #2a4863; border-radius: 2px;\n"
    "  padding: 5px 7px;\n"
    "}\n"
    "tooltip label {\n"
    "  color: #dbe9f7;\n"
    "  font-family: \"JetBrainsMono Nerd Font\", \"JetBrains Mono\", monospace;\n"
    "  font-size: 8.5pt;\n"
    "}\n",
    NULL
};

static gboolean
ensure_theme_installed(void)
{
    static gboolean installed = FALSE;
    GString *css;
    GtkCssProvider *provider;
    GError *error = NULL;

    if (installed)
        return TRUE;
    if (gdk_screen_get_default() == NULL)
        return FALSE;

    css = g_string_new(NULL);
    for (guint i = 0; reichwifi_css_chunks[i] != NULL; i++)
        g_string_append(css, reichwifi_css_chunks[i]);

    provider = gtk_css_provider_new();
    gtk_css_provider_load_from_data(provider, css->str, (gssize) css->len, &error);
    g_string_free(css, TRUE);
    if (error != NULL) {
        g_warning("ReichWiFi: stylesheet failed to load: %s", error->message);
        g_clear_error(&error);
        g_object_unref(provider);
        return FALSE;
    }
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(), GTK_STYLE_PROVIDER(provider),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 10);
    g_object_unref(provider);
    installed = TRUE;
    return TRUE;
}

void
reichwifi_theme_install(void)
{
    (void) ensure_theme_installed();
}

void
reichwifi_widget_add_class(GtkWidget *widget, const char *css_class)
{
    if (widget == NULL || css_class == NULL)
        return;
    gtk_style_context_add_class(gtk_widget_get_style_context(widget), css_class);
}

void
reichwifi_widget_remove_class(GtkWidget *widget, const char *css_class)
{
    if (widget == NULL || css_class == NULL)
        return;
    gtk_style_context_remove_class(gtk_widget_get_style_context(widget), css_class);
}

void
reichwifi_widget_set_class(GtkWidget *widget, const char *css_class, gboolean active)
{
    if (active)
        reichwifi_widget_add_class(widget, css_class);
    else
        reichwifi_widget_remove_class(widget, css_class);
}

GtkWidget *
reichwifi_text_label_new(const char *text, const char *css_class)
{
    GtkWidget *label = gtk_label_new(text != NULL ? text : "");

    gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
    gtk_label_set_yalign(GTK_LABEL(label), 0.5f);
    if (css_class != NULL)
        reichwifi_widget_add_class(label, css_class);
    return label;
}
