#include "wifi-connection.h"

#include "wifi-model.h"

NMConnection *
reichwifi_connection_build(GBytes *ssid,
                           ReichwifiSecurity security,
                           const char *password,
                           gboolean hidden,
                           gboolean autoconnect)
{
    NMConnection *connection;
    NMSettingConnection *s_con;
    NMSettingWireless *s_wifi;
    NMSettingIPConfig *s_ip4;
    NMSettingIPConfig *s_ip6;
    const char *key_mgmt;
    char *name;
    char *uuid;

    if (ssid == NULL || g_bytes_get_size(ssid) == 0)
        return NULL;
    if (!reichwifi_security_supported_for_new(security))
        return NULL;
    if (!reichwifi_security_password_valid(security, password))
        return NULL;

    connection = nm_simple_connection_new();

    name = reichwifi_ssid_to_text(ssid);
    uuid = g_uuid_string_random();
    s_con = NM_SETTING_CONNECTION(nm_setting_connection_new());
    g_object_set(s_con,
                 NM_SETTING_CONNECTION_ID, name,
                 NM_SETTING_CONNECTION_UUID, uuid,
                 NM_SETTING_CONNECTION_TYPE, NM_SETTING_WIRELESS_SETTING_NAME,
                 NM_SETTING_CONNECTION_AUTOCONNECT, autoconnect,
                 NULL);
    nm_connection_add_setting(connection, NM_SETTING(s_con));
    g_free(uuid);
    g_free(name);

    s_wifi = NM_SETTING_WIRELESS(nm_setting_wireless_new());
    g_object_set(s_wifi,
                 NM_SETTING_WIRELESS_SSID, ssid,
                 NM_SETTING_WIRELESS_MODE, NM_SETTING_WIRELESS_MODE_INFRA,
                 NM_SETTING_WIRELESS_HIDDEN, hidden,
                 NULL);
    nm_connection_add_setting(connection, NM_SETTING(s_wifi));

    key_mgmt = reichwifi_security_key_mgmt(security);
    if (key_mgmt != NULL) {
        NMSettingWirelessSecurity *s_sec =
            NM_SETTING_WIRELESS_SECURITY(nm_setting_wireless_security_new());

        g_object_set(s_sec,
                     NM_SETTING_WIRELESS_SECURITY_KEY_MGMT, key_mgmt,
                     NULL);
        if (reichwifi_security_needs_password(security)) {
            g_object_set(s_sec,
                         NM_SETTING_WIRELESS_SECURITY_PSK, password,
                         NULL);
        }
        nm_connection_add_setting(connection, NM_SETTING(s_sec));
    }

    s_ip4 = NM_SETTING_IP_CONFIG(nm_setting_ip4_config_new());
    g_object_set(s_ip4,
                 NM_SETTING_IP_CONFIG_METHOD, NM_SETTING_IP4_CONFIG_METHOD_AUTO,
                 NULL);
    nm_connection_add_setting(connection, NM_SETTING(s_ip4));

    s_ip6 = NM_SETTING_IP_CONFIG(nm_setting_ip6_config_new());
    g_object_set(s_ip6,
                 NM_SETTING_IP_CONFIG_METHOD, NM_SETTING_IP6_CONFIG_METHOD_AUTO,
                 NULL);
    nm_connection_add_setting(connection, NM_SETTING(s_ip6));

    if (nm_connection_get_setting_connection(connection) == NULL ||
        nm_connection_get_setting_wireless(connection) == NULL) {
        g_object_unref(connection);
        return NULL;
    }
    return connection;
}
