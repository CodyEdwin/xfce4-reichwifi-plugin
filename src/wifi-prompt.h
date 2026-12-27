#pragma once

#include <gtk/gtk.h>

#include "wifi-security.h"

G_BEGIN_DECLS

typedef enum {
    REICHWIFI_PROMPT_PASSWORD = 0,
    REICHWIFI_PROMPT_HIDDEN,
    REICHWIFI_PROMPT_FORGET
} ReichwifiPromptKind;

typedef struct {
    const char *name;          /* network or profile display name */
    const char *initial_ssid;  /* prefill for the hidden-network prompt */
    const char *message;       /* optional retry/error message */
    ReichwifiSecurity security;
} ReichwifiPromptOptions;

typedef struct {
    char *ssid;
    char *password;
} ReichwifiPromptValues;

typedef void (*ReichwifiPromptDone)(ReichwifiPromptKind kind, gboolean accepted,
                                    const ReichwifiPromptValues *values,
                                    gpointer user_data);

/* Shows one modal prompt inside the overlay. Returns FALSE when a prompt is
 * already open. The callback runs exactly once; on cancel it receives
 * accepted=FALSE and values=NULL. */
gboolean reichwifi_prompt_show(GtkOverlay *overlay, ReichwifiPromptKind kind,
                               const ReichwifiPromptOptions *options,
                               ReichwifiPromptDone done, gpointer user_data);
gboolean reichwifi_prompt_is_open(GtkOverlay *overlay);
void reichwifi_prompt_cancel(GtkOverlay *overlay);
void reichwifi_prompt_set_error(GtkOverlay *overlay, const char *message);

G_END_DECLS
