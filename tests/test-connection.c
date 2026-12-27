#include <glib.h>
#include <string.h>

#include "wifi-connection.h"

static guint tests_run;

#define CHECK(expr) \
    do { \
        tests_run++; \
        if (!(expr)) { \
            g_printerr("FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
            return FALSE; \
        } \
    } while (0)

static NMConnection *
build(const char *ssid, ReichwifiSecurity security, const char *password,
      gboolean hidden)
{
    GBytes *bytes = g_bytes_new(ssid, strlen(ssid));
    NMConnection *connection =
        reichwifi_connection_build(bytes, security, password, hidden, TRUE);
    g_bytes_unref(bytes);
    return connection;
}

static gboolean
verify(NMConnection *connection)
{
    GError *error = NULL;
    gboolean ok = nm_connection_verify(connection, &error);

    if (!ok)
        g_printerr("verify failed: %s\n", error != NULL ? error->message : "unknown");
    g_clear_error(&error);
    return ok;
}

static gboolean
test_wpa2(void)
{
    NMConnection *conn = build("Cafe \"Net\"", REICHWIFI_SECURITY_WPA2,
                               "correct horse", FALSE);
    NMSettingWireless *wifi;
    NMSettingWirelessSecurity *sec;
    NMSettingConnection *con;

    CHECK(conn != NULL);
    CHECK(verify(conn));
    con = nm_connection_get_setting_connection(conn);
    wifi = nm_connection_get_setting_wireless(conn);
    sec = nm_connection_get_setting_wireless_security(conn);
    CHECK(con != NULL);
    CHECK(wifi != NULL);
    CHECK(sec != NULL);
    CHECK(g_strcmp0(nm_setting_connection_get_id(con), "Cafe \"Net\"") == 0);
    CHECK(g_strcmp0(nm_setting_connection_get_connection_type(con),
                    NM_SETTING_WIRELESS_SETTING_NAME) == 0);
    CHECK(nm_setting_connection_get_autoconnect(con));
    CHECK(g_strcmp0(nm_setting_wireless_security_get_key_mgmt(sec), "wpa-psk") == 0);
    CHECK(g_strcmp0(nm_setting_wireless_security_get_psk(sec), "correct horse") == 0);
    CHECK(nm_connection_get_setting_ip4_config(conn) != NULL);
    CHECK(nm_connection_get_setting_ip6_config(conn) != NULL);
    CHECK(!nm_setting_wireless_get_hidden(wifi));
    g_object_unref(conn);
    return TRUE;
}

static gboolean
test_modes(void)
{
    NMConnection *conn;
    NMSettingWirelessSecurity *sec;
    NMSettingWireless *wifi;

    conn = build("sae-net", REICHWIFI_SECURITY_WPA3, "long enough", FALSE);
    CHECK(conn != NULL);
    CHECK(verify(conn));
    sec = nm_connection_get_setting_wireless_security(conn);
    CHECK(g_strcmp0(nm_setting_wireless_security_get_key_mgmt(sec), "sae") == 0);
    g_object_unref(conn);

    conn = build("owe-net", REICHWIFI_SECURITY_OWE, NULL, FALSE);
    CHECK(conn != NULL);
    CHECK(verify(conn));
    sec = nm_connection_get_setting_wireless_security(conn);
    CHECK(g_strcmp0(nm_setting_wireless_security_get_key_mgmt(sec), "owe") == 0);
    CHECK(nm_setting_wireless_security_get_psk(sec) == NULL);
    g_object_unref(conn);

    conn = build("open-net", REICHWIFI_SECURITY_OPEN, NULL, FALSE);
    CHECK(conn != NULL);
    CHECK(verify(conn));
    CHECK(nm_connection_get_setting_wireless_security(conn) == NULL);
    g_object_unref(conn);

    conn = build("hidden-net", REICHWIFI_SECURITY_WPA2, "hidden-pass", TRUE);
    CHECK(conn != NULL);
    CHECK(verify(conn));
    wifi = nm_connection_get_setting_wireless(conn);
    CHECK(nm_setting_wireless_get_hidden(wifi));
    g_object_unref(conn);

    conn = build("mixed-net", REICHWIFI_SECURITY_WPA2_WPA3, "mixed-pass", FALSE);
    CHECK(conn != NULL);
    CHECK(verify(conn));
    sec = nm_connection_get_setting_wireless_security(conn);
    CHECK(g_strcmp0(nm_setting_wireless_security_get_key_mgmt(sec), "wpa-psk") == 0);
    g_object_unref(conn);
    return TRUE;
}

static gboolean
test_sanitized_name(void)
{
    GBytes *ssid = g_bytes_new("line\nbreak", 10);
    NMConnection *conn = reichwifi_connection_build(ssid, REICHWIFI_SECURITY_OPEN,
                                                    NULL, FALSE, FALSE);
    NMSettingConnection *con;

    CHECK(conn != NULL);
    CHECK(verify(conn));
    con = nm_connection_get_setting_connection(conn);
    CHECK(g_strcmp0(nm_setting_connection_get_id(con), "line break") == 0);
    CHECK(!nm_setting_connection_get_autoconnect(con));
    g_object_unref(conn);
    g_bytes_unref(ssid);
    return TRUE;
}

static gboolean
test_invalid(void)
{
    GBytes *empty = g_bytes_new("", 0);
    GBytes *two = g_bytes_new("ab", 2);

    CHECK(reichwifi_connection_build(NULL, REICHWIFI_SECURITY_OPEN, NULL,
                                     FALSE, TRUE) == NULL);
    CHECK(reichwifi_connection_build(empty, REICHWIFI_SECURITY_OPEN, NULL,
                                     FALSE, TRUE) == NULL);
    CHECK(reichwifi_connection_build(two, REICHWIFI_SECURITY_WEP, "password",
                                     FALSE, TRUE) == NULL);
    CHECK(reichwifi_connection_build(two, REICHWIFI_SECURITY_ENTERPRISE, "password",
                                     FALSE, TRUE) == NULL);
    CHECK(reichwifi_connection_build(two, REICHWIFI_SECURITY_WPA2, "short",
                                     FALSE, TRUE) == NULL);
    CHECK(reichwifi_connection_build(two, REICHWIFI_SECURITY_WPA2, NULL,
                                     FALSE, TRUE) == NULL);
    CHECK(reichwifi_connection_build(two, REICHWIFI_SECURITY_UNKNOWN, NULL,
                                     FALSE, TRUE) == NULL);
    g_bytes_unref(empty);
    g_bytes_unref(two);
    return TRUE;
}

int
main(void)
{
    gboolean ok = TRUE;

    ok = test_wpa2() && ok;
    ok = test_modes() && ok;
    ok = test_sanitized_name() && ok;
    ok = test_invalid() && ok;

    if (!ok) {
        g_printerr("connection tests failed\n");
        return 1;
    }
    g_print("ok - %u checks passed\n", tests_run);
    return 0;
}
