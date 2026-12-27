#pragma once

#include <glib.h>

#include "wifi-security.h"

G_BEGIN_DECLS

typedef struct {
    GBytes   *ssid;              /* raw SSID bytes */
    char     *name;              /* sanitized display name */
    char     *bssid;
    ReichwifiSecurity security;
    guint8    strength;          /* 0..100 */
    guint32   frequency;         /* MHz */
    guint32   max_bitrate;       /* kbit/s */
    gboolean  active;            /* SSID of the active connection */
    gboolean  saved;             /* a saved profile matches this SSID */
    char     *connection_uuid;   /* saved profile UUID, if any */
} ReichwifiNetwork;

typedef struct {
    char     *name;              /* sanitized display name */
    GBytes   *ssid;              /* raw SSID bytes, may be NULL */
    char     *uuid;
    char     *path;
    gboolean  autoconnect;
    gboolean  active;
    gboolean  in_range;          /* a matching SSID is currently visible */
    ReichwifiSecurity security;
} ReichwifiProfile;

char *reichwifi_text_sanitize(const char *text);
char *reichwifi_text_sanitize_len(const char *text, gssize length);
char *reichwifi_ssid_to_text(GBytes *ssid);
gboolean reichwifi_text_matches(const char *haystack, const char *needle);
gboolean reichwifi_ssid_equal(GBytes *a, GBytes *b);

guint reichwifi_strength_level(guint8 strength);
const char *reichwifi_band_label(guint32 frequency);
guint reichwifi_channel_for_frequency(guint32 frequency);
char *reichwifi_rate_label(guint32 kbps);
const char *reichwifi_autoconnect_label(gboolean enabled);

ReichwifiNetwork *reichwifi_network_copy(const ReichwifiNetwork *network);
void reichwifi_network_free(ReichwifiNetwork *network);
ReichwifiProfile *reichwifi_profile_copy(const ReichwifiProfile *profile);
void reichwifi_profile_free(ReichwifiProfile *profile);
void reichwifi_networks_free(GPtrArray *networks);
void reichwifi_profiles_free(GPtrArray *profiles);

/* Merges duplicate SSIDs (keeping the active or strongest AP), then sorts:
 * active first, then signal strength descending, then display name. */
void reichwifi_networks_normalize(GPtrArray *networks);
/* Sorts active first, then display name. */
void reichwifi_profiles_sort(GPtrArray *profiles);

G_END_DECLS
