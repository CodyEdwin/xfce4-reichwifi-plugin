#include "wifi-snapshot.h"

#include <string.h>

static ReichwifiSecurity
security_from_connection(NMConnection *connection)
{
    NMSettingWirelessSecurity *sec =
        nm_connection_get_setting_wireless_security(connection);
    const char *key_mgmt;

    if (sec == NULL)
        return REICHWIFI_SECURITY_OPEN;

    key_mgmt = nm_setting_wireless_security_get_key_mgmt(sec);
    if (key_mgmt == NULL)
        return REICHWIFI_SECURITY_UNKNOWN;
    if (g_str_equal(key_mgmt, "none"))
        return REICHWIFI_SECURITY_WEP;
    if (g_str_equal(key_mgmt, "wpa-psk"))
        return REICHWIFI_SECURITY_WPA2;
    if (g_str_equal(key_mgmt, "sae"))
        return REICHWIFI_SECURITY_WPA3;
    if (g_str_equal(key_mgmt, "owe"))
        return REICHWIFI_SECURITY_OWE;
    if (g_str_equal(key_mgmt, "ieee8021x") ||
        g_str_equal(key_mgmt, "wpa-eap") ||
        g_str_equal(key_mgmt, "wpa-eap-suite-b-192") ||
        g_str_equal(key_mgmt, "sae-eap"))
        return REICHWIFI_SECURITY_ENTERPRISE;
    return REICHWIFI_SECURITY_UNKNOWN;
}

static char *
profile_display_name(NMConnection *connection)
{
    NMSettingWireless *sw = nm_connection_get_setting_wireless(connection);
    GBytes *ssid = sw != NULL ? nm_setting_wireless_get_ssid(sw) : NULL;
    char *name;

    if (ssid != NULL && g_bytes_get_size(ssid) > 0)
        return reichwifi_ssid_to_text(ssid);

    name = reichwifi_text_sanitize(nm_connection_get_id(connection));
    if (g_strcmp0(name, "Unknown") == 0) {
        g_free(name);
        return g_strdup("Unnamed profile");
    }
    return name;
}

static void
capture_profiles(ReichwifiSnapshot *snapshot, NMClient *client,
                 const char *active_uuid, gboolean connected)
{
    const GPtrArray *connections = nm_client_get_connections(client);

    for (guint i = 0; connections != NULL && i < connections->len; i++) {
        NMRemoteConnection *remote = g_ptr_array_index(connections, i);
        NMConnection *connection = NM_CONNECTION(remote);
        NMSettingConnection *s_con;
        NMSettingWireless *sw;
        ReichwifiProfile *profile;

        if (g_strcmp0(nm_connection_get_connection_type(connection),
                      NM_SETTING_WIRELESS_SETTING_NAME) != 0)
            continue;

        sw = nm_connection_get_setting_wireless(connection);
        s_con = nm_connection_get_setting_connection(connection);
        if (sw == NULL || s_con == NULL)
            continue;

        profile = g_new0(ReichwifiProfile, 1);
        profile->name = profile_display_name(connection);
        if (nm_setting_wireless_get_ssid(sw) != NULL)
            profile->ssid = g_bytes_ref(nm_setting_wireless_get_ssid(sw));
        profile->uuid = g_strdup(nm_connection_get_uuid(connection));
        profile->path = g_strdup(nm_connection_get_path(connection));
        profile->autoconnect = nm_setting_connection_get_autoconnect(s_con);
        profile->active = connected && active_uuid != NULL &&
                          g_strcmp0(profile->uuid, active_uuid) == 0;
        profile->security = security_from_connection(connection);
        g_ptr_array_add(snapshot->profiles, profile);
    }
}

static gboolean
ap_is_infrastructure(NMAccessPoint *ap)
{
    const NM80211Mode mode = nm_access_point_get_mode(ap);

    return mode == NM_802_11_MODE_INFRA || mode == NM_802_11_MODE_UNKNOWN;
}

static gboolean
ssid_is_visible(NMAccessPoint *ap)
{
    GBytes *ssid = nm_access_point_get_ssid(ap);

    return ssid != NULL && g_bytes_get_size(ssid) > 0;
}

static gboolean
ap_is_active(NMAccessPoint *ap, NMAccessPoint *active_ap)
{
    const char *ap_path;
    const char *active_path;

    if (active_ap == NULL)
        return FALSE;
    if (ap == active_ap)
        return TRUE;
    ap_path = nm_object_get_path(NM_OBJECT(ap));
    active_path = nm_object_get_path(NM_OBJECT(active_ap));
    return ap_path != NULL && active_path != NULL &&
           g_strcmp0(ap_path, active_path) == 0;
}

static const ReichwifiProfile *
find_profile_for_ssid(const GPtrArray *profiles, GBytes *ssid)
{
    for (guint i = 0; profiles != NULL && i < profiles->len; i++) {
        const ReichwifiProfile *profile = g_ptr_array_index(profiles, i);

        if (profile->ssid != NULL && reichwifi_ssid_equal(profile->ssid, ssid))
            return profile;
    }
    return NULL;
}

static const ReichwifiNetwork *
find_network_for_ssid(const GPtrArray *networks, GBytes *ssid)
{
    for (guint i = 0; networks != NULL && i < networks->len; i++) {
        const ReichwifiNetwork *network = g_ptr_array_index(networks, i);

        if (network->ssid != NULL && reichwifi_ssid_equal(network->ssid, ssid))
            return network;
    }
    return NULL;
}

static const char *
find_profile_name_by_uuid(const GPtrArray *profiles, const char *uuid)
{
    for (guint i = 0; uuid != NULL && profiles != NULL && i < profiles->len; i++) {
        const ReichwifiProfile *profile = g_ptr_array_index(profiles, i);

        if (g_strcmp0(profile->uuid, uuid) == 0)
            return profile->name;
    }
    return NULL;
}

static void
capture_networks(ReichwifiSnapshot *snapshot, NMDeviceWifi *device,
                 NMAccessPoint *active_ap, gboolean connected, gboolean wifi_enabled,
                 const char *active_uuid, GHashTable *visible_ssids)
{
    GPtrArray *raw;

    if (!wifi_enabled)
        return;

    raw = g_ptr_array_new_with_free_func((GDestroyNotify) reichwifi_network_free);
    const GPtrArray *aps = nm_device_wifi_get_access_points(device);

    for (guint i = 0; aps != NULL && i < aps->len; i++) {
        NMAccessPoint *ap = g_ptr_array_index(aps, i);
        GBytes *ssid;
        ReichwifiNetwork *network;
        const ReichwifiProfile *profile;
        const gboolean active = connected && ap_is_active(ap, active_ap);

        if (!ap_is_infrastructure(ap) || !ssid_is_visible(ap))
            continue;

        ssid = nm_access_point_get_ssid(ap);
        g_hash_table_add(visible_ssids, g_bytes_ref(ssid));

        network = g_new0(ReichwifiNetwork, 1);
        network->ssid = g_bytes_ref(ssid);
        network->name = reichwifi_ssid_to_text(ssid);
        network->bssid = g_strdup(nm_access_point_get_bssid(ap));
        network->security = reichwifi_security_classify(nm_access_point_get_flags(ap),
                                                         nm_access_point_get_wpa_flags(ap),
                                                         nm_access_point_get_rsn_flags(ap));
        network->strength = nm_access_point_get_strength(ap);
        network->frequency = nm_access_point_get_frequency(ap);
        network->max_bitrate = nm_access_point_get_max_bitrate(ap);
        network->active = active;

        profile = find_profile_for_ssid(snapshot->profiles, ssid);
        if (profile != NULL) {
            network->saved = TRUE;
            network->connection_uuid = g_strdup(profile->uuid);
        } else if (active && active_uuid != NULL) {
            network->saved = TRUE;
            network->connection_uuid = g_strdup(active_uuid);
        }
        g_ptr_array_add(raw, network);
    }

    reichwifi_networks_normalize(raw);
    /* Transfer ownership of the normalized array. */
    snapshot->networks = raw;
}

void
reichwifi_snapshot_free(ReichwifiSnapshot *snapshot)
{
    if (snapshot == NULL)
        return;
    g_free(snapshot->device_name);
    g_free(snapshot->active_name);
    g_free(snapshot->active_uuid);
    g_free(snapshot->ip4_address);
    g_free(snapshot->gateway);
    g_free(snapshot->pending_name);
    g_free(snapshot->pending_uuid);
    g_free(snapshot->error);
    reichwifi_networks_free(snapshot->networks);
    reichwifi_profiles_free(snapshot->profiles);
    g_free(snapshot);
}

ReichwifiSnapshot *
reichwifi_snapshot_capture(NMClient *client, NMDeviceWifi *device,
                           const ReichwifiLiveState *live)
{
    ReichwifiSnapshot *snapshot = g_new0(ReichwifiSnapshot, 1);
    GHashTable *visible_ssids;
    const char *active_uuid = NULL;
    NMActiveConnection *active_connection = NULL;
    NMAccessPoint *active_ap = NULL;
    NMDeviceState state = NM_DEVICE_STATE_UNKNOWN;
    gboolean connected = FALSE;

    snapshot->last_scan = -1;
    snapshot->networks = g_ptr_array_new_with_free_func((GDestroyNotify) reichwifi_network_free);
    snapshot->profiles = g_ptr_array_new_with_free_func((GDestroyNotify) reichwifi_profile_free);

    if (live != NULL) {
        snapshot->scanning = live->scanning;
        snapshot->busy = live->busy;
        if (live->pending_name != NULL)
            snapshot->pending_name = g_strdup(live->pending_name);
        if (live->pending_uuid != NULL)
            snapshot->pending_uuid = g_strdup(live->pending_uuid);
        if (live->client_error != NULL)
            snapshot->error = g_strdup(live->client_error);
    }

    if (client == NULL) {
        if (snapshot->error == NULL)
            snapshot->error = g_strdup("Connecting to NetworkManager...");
        return snapshot;
    }

    snapshot->nm_running = nm_client_get_nm_running(client);
    if (!snapshot->nm_running) {
        g_free(snapshot->error);
        snapshot->error = g_strdup("NetworkManager is not running.");
        return snapshot;
    }

    snapshot->hardware_enabled = nm_client_wireless_hardware_get_enabled(client);
    snapshot->wifi_enabled = nm_client_wireless_get_enabled(client) &&
                             snapshot->hardware_enabled;

    if (device == NULL)
        return snapshot;

    snapshot->has_device = TRUE;
    snapshot->device_name = g_strdup(nm_device_get_iface(NM_DEVICE(device)));
    snapshot->last_scan = nm_device_wifi_get_last_scan(device);
    snapshot->bitrate = nm_device_wifi_get_bitrate(device);

    state = nm_device_get_state(NM_DEVICE(device));
    active_connection = nm_device_get_active_connection(NM_DEVICE(device));
    active_ap = nm_device_wifi_get_active_access_point(device);
    connected = state == NM_DEVICE_STATE_ACTIVATED && active_connection != NULL;
    if (connected && active_connection != NULL)
        active_uuid = nm_active_connection_get_uuid(active_connection);

    snapshot->connected = connected;
    snapshot->connecting = snapshot->pending_name != NULL ||
                           (state >= NM_DEVICE_STATE_PREPARE &&
                            state <= NM_DEVICE_STATE_SECONDARIES);
    if (connected)
        snapshot->active_uuid = g_strdup(active_uuid);

    capture_profiles(snapshot, client, active_uuid, connected);

    visible_ssids = g_hash_table_new_full(g_bytes_hash, g_bytes_equal,
                                          (GDestroyNotify) g_bytes_unref, NULL);
    capture_networks(snapshot, device, active_ap, connected, snapshot->wifi_enabled,
                     active_uuid, visible_ssids);

    for (guint i = 0; i < snapshot->profiles->len; i++) {
        ReichwifiProfile *profile = g_ptr_array_index(snapshot->profiles, i);
        const ReichwifiNetwork *match = NULL;

        if (profile->ssid != NULL)
            match = find_network_for_ssid(snapshot->networks, profile->ssid);
        profile->in_range = profile->ssid != NULL &&
                            g_hash_table_contains(visible_ssids, profile->ssid);
        if (match != NULL)
            profile->security = match->security;
    }
    g_hash_table_destroy(visible_ssids);
    reichwifi_profiles_sort(snapshot->profiles);

    if (connected) {
        if (active_ap != NULL && ssid_is_visible(active_ap)) {
            snapshot->active_name = reichwifi_ssid_to_text(nm_access_point_get_ssid(active_ap));
            snapshot->active_security = reichwifi_security_classify(
                nm_access_point_get_flags(active_ap),
                nm_access_point_get_wpa_flags(active_ap),
                nm_access_point_get_rsn_flags(active_ap));
            snapshot->strength = nm_access_point_get_strength(active_ap);
            snapshot->frequency = nm_access_point_get_frequency(active_ap);
        } else {
            const char *profile_name = find_profile_name_by_uuid(snapshot->profiles, active_uuid);
            snapshot->active_name = g_strdup(profile_name != NULL ? profile_name
                                                                  : "Connected network");
            for (guint i = 0; i < snapshot->profiles->len; i++) {
                const ReichwifiProfile *profile = g_ptr_array_index(snapshot->profiles, i);
                if (g_strcmp0(profile->uuid, active_uuid) == 0) {
                    snapshot->active_security = profile->security;
                    break;
                }
            }
        }

        NMIPConfig *ip4 = nm_device_get_ip4_config(NM_DEVICE(device));
        if (ip4 != NULL) {
            GPtrArray *addresses = nm_ip_config_get_addresses(ip4);
            if (addresses != NULL && addresses->len > 0) {
                NMIPAddress *address = g_ptr_array_index(addresses, 0);
                snapshot->ip4_address = g_strdup(nm_ip_address_get_address(address));
            }
            const char *gateway = nm_ip_config_get_gateway(ip4);
            if (gateway != NULL)
                snapshot->gateway = g_strdup(gateway);
        }
    }

    return snapshot;
}
