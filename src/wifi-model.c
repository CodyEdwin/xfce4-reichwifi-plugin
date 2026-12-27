#include "wifi-model.h"

#include <string.h>

static void
append_char(GString *out, gunichar c)
{
    char buf[7];
    const gint len = g_unichar_to_utf8(c, buf);
    g_string_append_len(out, buf, len);
}

char *
reichwifi_text_sanitize_len(const char *text, gssize length)
{
    gsize n;
    char *copy;
    char *valid;
    GString *out;
    gboolean have_text = FALSE;
    gboolean pending_space = FALSE;

    if (text == NULL)
        return g_strdup("Unknown");

    n = length < 0 ? strlen(text) : (gsize) length;
    if (n == 0)
        return g_strdup("Unknown");

    copy = g_malloc(n + 1);
    memcpy(copy, text, n);
    copy[n] = '\0';
    /* NUL bytes inside an SSID are control characters, not terminators. */
    for (gsize i = 0; i < n; i++) {
        if (copy[i] == '\0')
            copy[i] = ' ';
    }

    valid = g_utf8_make_valid(copy, -1);
    out = g_string_sized_new(strlen(valid));

    for (const char *p = valid; *p != '\0'; p = g_utf8_next_char(p)) {
        const gunichar c = g_utf8_get_char(p);
        const GUnicodeType type = g_unichar_type(c);

        if (g_unichar_isspace(c)) {
            if (have_text)
                pending_space = TRUE;
            continue;
        }

        if (type == G_UNICODE_FORMAT || type == G_UNICODE_CONTROL ||
            type == G_UNICODE_LINE_SEPARATOR || type == G_UNICODE_PARAGRAPH_SEPARATOR ||
            type == G_UNICODE_SURROGATE) {
            /* Drop invisible format/bidi controls; turn other controls into space. */
            if (type != G_UNICODE_FORMAT && have_text)
                pending_space = TRUE;
            continue;
        }

        if (pending_space) {
            g_string_append_c(out, ' ');
            pending_space = FALSE;
        }
        append_char(out, c);
        have_text = TRUE;
    }

    g_free(valid);
    g_free(copy);

    if (out->len == 0) {
        g_string_free(out, TRUE);
        return g_strdup("Unknown");
    }
    return g_string_free(out, FALSE);
}

char *
reichwifi_text_sanitize(const char *text)
{
    if (text == NULL)
        return g_strdup("Unknown");
    return reichwifi_text_sanitize_len(text, (gssize) strlen(text));
}

char *
reichwifi_ssid_to_text(GBytes *ssid)
{
    const char *data;
    gsize length;

    if (ssid == NULL)
        return g_strdup("Unknown");
    data = g_bytes_get_data(ssid, &length);
    if (data == NULL || length == 0)
        return g_strdup("Unknown");
    return reichwifi_text_sanitize_len(data, (gssize) length);
}

gboolean
reichwifi_text_matches(const char *haystack, const char *needle)
{
    char *folded_haystack;
    char *folded_needle;
    char *trimmed;
    gboolean result;

    if (needle == NULL)
        return TRUE;
    trimmed = g_strstrip(g_strdup(needle));
    if (*trimmed == '\0') {
        g_free(trimmed);
        return TRUE;
    }
    if (haystack == NULL) {
        g_free(trimmed);
        return FALSE;
    }

    folded_haystack = g_utf8_casefold(haystack, -1);
    folded_needle = g_utf8_casefold(trimmed, -1);
    result = strstr(folded_haystack, folded_needle) != NULL;
    g_free(folded_haystack);
    g_free(folded_needle);
    g_free(trimmed);
    return result;
}

gboolean
reichwifi_ssid_equal(GBytes *a, GBytes *b)
{
    gsize alen = 0;
    gsize blen = 0;
    const guint8 *adata;
    const guint8 *bdata;

    if (a == b)
        return TRUE;
    if (a == NULL || b == NULL)
        return FALSE;
    adata = g_bytes_get_data(a, &alen);
    bdata = g_bytes_get_data(b, &blen);
    if (alen != blen || alen == 0)
        return FALSE;
    return memcmp(adata, bdata, alen) == 0;
}

guint
reichwifi_strength_level(guint8 strength)
{
    if (strength >= 80)
        return 4;
    if (strength >= 60)
        return 3;
    if (strength >= 40)
        return 2;
    if (strength >= 20)
        return 1;
    return 0;
}

const char *
reichwifi_band_label(guint32 frequency)
{
    if (frequency >= 2400 && frequency < 2500)
        return "2.4 GHz";
    if (frequency >= 4900 && frequency < 5900)
        return "5 GHz";
    if (frequency >= 5925 && frequency <= 7125)
        return "6 GHz";
    return "?";
}

guint
reichwifi_channel_for_frequency(guint32 frequency)
{
    if (frequency == 2484)
        return 14;
    if (frequency >= 2412 && frequency < 2484)
        return (frequency - 2407) / 5;
    if (frequency >= 5000 && frequency < 5900)
        return (frequency - 5000) / 5;
    if (frequency >= 5955 && frequency <= 7115)
        return (frequency - 5950) / 5;
    return 0;
}

char *
reichwifi_rate_label(guint32 kbps)
{
    if (kbps == 0)
        return g_strdup("?");
    if (kbps % 1000 == 0)
        return g_strdup_printf("%u Mbps", kbps / 1000);
    return g_strdup_printf("%.1f Mbps", kbps / 1000.0);
}

const char *
reichwifi_autoconnect_label(gboolean enabled)
{
    return enabled ? "AUTO: ON" : "AUTO: OFF";
}

static ReichwifiNetwork *
network_dup(const ReichwifiNetwork *source)
{
    ReichwifiNetwork *copy = g_new0(ReichwifiNetwork, 1);

    copy->ssid = source->ssid != NULL ? g_bytes_ref(source->ssid) : NULL;
    copy->name = g_strdup(source->name);
    copy->bssid = g_strdup(source->bssid);
    copy->security = source->security;
    copy->strength = source->strength;
    copy->frequency = source->frequency;
    copy->max_bitrate = source->max_bitrate;
    copy->active = source->active;
    copy->saved = source->saved;
    copy->connection_uuid = g_strdup(source->connection_uuid);
    return copy;
}

ReichwifiNetwork *
reichwifi_network_copy(const ReichwifiNetwork *network)
{
    return network != NULL ? network_dup(network) : NULL;
}

void
reichwifi_network_free(ReichwifiNetwork *network)
{
    if (network == NULL)
        return;
    if (network->ssid != NULL)
        g_bytes_unref(network->ssid);
    g_free(network->name);
    g_free(network->bssid);
    g_free(network->connection_uuid);
    g_free(network);
}

static ReichwifiProfile *
profile_dup(const ReichwifiProfile *source)
{
    ReichwifiProfile *copy = g_new0(ReichwifiProfile, 1);

    copy->name = g_strdup(source->name);
    copy->ssid = source->ssid != NULL ? g_bytes_ref(source->ssid) : NULL;
    copy->uuid = g_strdup(source->uuid);
    copy->path = g_strdup(source->path);
    copy->autoconnect = source->autoconnect;
    copy->active = source->active;
    copy->in_range = source->in_range;
    copy->security = source->security;
    return copy;
}

ReichwifiProfile *
reichwifi_profile_copy(const ReichwifiProfile *profile)
{
    return profile != NULL ? profile_dup(profile) : NULL;
}

void
reichwifi_profile_free(ReichwifiProfile *profile)
{
    if (profile == NULL)
        return;
    g_free(profile->name);
    if (profile->ssid != NULL)
        g_bytes_unref(profile->ssid);
    g_free(profile->uuid);
    g_free(profile->path);
    g_free(profile);
}

void
reichwifi_networks_free(GPtrArray *networks)
{
    if (networks == NULL)
        return;
    g_ptr_array_free(networks, TRUE);
}

void
reichwifi_profiles_free(GPtrArray *profiles)
{
    if (profiles == NULL)
        return;
    g_ptr_array_free(profiles, TRUE);
}

static void
network_copy_metadata(ReichwifiNetwork *target, const ReichwifiNetwork *source)
{
    GBytes *old_ssid = target->ssid;

    target->ssid = source->ssid != NULL ? g_bytes_ref(source->ssid) : NULL;
    if (old_ssid != NULL)
        g_bytes_unref(old_ssid);
    g_free(target->name);
    target->name = g_strdup(source->name);
    g_free(target->bssid);
    target->bssid = g_strdup(source->bssid);
    target->security = source->security;
    target->strength = source->strength;
    target->frequency = source->frequency;
    target->max_bitrate = source->max_bitrate;
}

static int
network_compare(gconstpointer a_ptr, gconstpointer b_ptr)
{
    const ReichwifiNetwork *a = *(ReichwifiNetwork * const *) a_ptr;
    const ReichwifiNetwork *b = *(ReichwifiNetwork * const *) b_ptr;

    if (a->active != b->active)
        return a->active ? -1 : 1;
    if (a->strength != b->strength)
        return a->strength > b->strength ? -1 : 1;
    return g_utf8_collate(a->name, b->name);
}

void
reichwifi_networks_normalize(GPtrArray *networks)
{
    GHashTable *by_ssid;
    GPtrArray *merged;

    if (networks == NULL || networks->len == 0)
        return;

    by_ssid = g_hash_table_new(g_bytes_hash, g_bytes_equal);
    merged = g_ptr_array_new();

    for (guint i = 0; i < networks->len; i++) {
        ReichwifiNetwork *current = g_ptr_array_index(networks, i);
        ReichwifiNetwork *kept;

        if (current == NULL || current->ssid == NULL ||
            g_bytes_get_size(current->ssid) == 0) {
            reichwifi_network_free(current);
            continue;
        }

        kept = g_hash_table_lookup(by_ssid, current->ssid);
        if (kept == NULL) {
            g_hash_table_insert(by_ssid, current->ssid, current);
            g_ptr_array_add(merged, current);
            continue;
        }

        const gboolean was_active = kept->active;
        const gboolean was_saved = kept->saved;

        kept->active = kept->active || current->active;
        kept->saved = kept->saved || current->saved;

        if (was_active && !current->active) {
            if (kept->connection_uuid == NULL && current->connection_uuid != NULL)
                kept->connection_uuid = g_strdup(current->connection_uuid);
        } else if (current->active || current->strength > kept->strength) {
            char *uuid = g_strdup(kept->connection_uuid != NULL
                                      ? kept->connection_uuid
                                      : current->connection_uuid);

            network_copy_metadata(kept, current);
            kept->saved = was_saved || current->saved;
            g_free(kept->connection_uuid);
            kept->connection_uuid = uuid;
        } else if (kept->connection_uuid == NULL && current->connection_uuid != NULL) {
            kept->connection_uuid = g_strdup(current->connection_uuid);
        }
        reichwifi_network_free(current);
    }

    g_hash_table_destroy(by_ssid);
    /* Steal without invoking the free function: kept entries are reused. */
    while (networks->len > 0)
        g_ptr_array_steal_index_fast(networks, 0);
    for (guint i = 0; i < merged->len; i++)
        g_ptr_array_add(networks, g_ptr_array_index(merged, i));
    g_ptr_array_free(merged, TRUE);

    g_ptr_array_sort(networks, network_compare);
}

static int
profile_compare(gconstpointer a_ptr, gconstpointer b_ptr)
{
    const ReichwifiProfile *a = *(ReichwifiProfile * const *) a_ptr;
    const ReichwifiProfile *b = *(ReichwifiProfile * const *) b_ptr;

    if (a->active != b->active)
        return a->active ? -1 : 1;
    return g_utf8_collate(a->name, b->name);
}

void
reichwifi_profiles_sort(GPtrArray *profiles)
{
    if (profiles != NULL && profiles->len > 1)
        g_ptr_array_sort(profiles, profile_compare);
}
