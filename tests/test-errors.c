#include <glib.h>
#include <string.h>

#include "wifi-errors.h"

static guint tests_run;

#define CHECK(expr) \
    do { \
        tests_run++; \
        if (!(expr)) { \
            g_printerr("FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
            return FALSE; \
        } \
    } while (0)

static gboolean
test_state_mapping(void)
{
    CHECK(reichwifi_failure_from_state(NM_ACTIVE_CONNECTION_STATE_REASON_NO_SECRETS,
                                       NM_DEVICE_STATE_REASON_NONE) ==
          REICHWIFI_FAILURE_AUTH);
    CHECK(reichwifi_failure_from_state(NM_ACTIVE_CONNECTION_STATE_REASON_LOGIN_FAILED,
                                       NM_DEVICE_STATE_REASON_NONE) ==
          REICHWIFI_FAILURE_AUTH);
    CHECK(reichwifi_failure_from_state(NM_ACTIVE_CONNECTION_STATE_REASON_CONNECT_TIMEOUT,
                                       NM_DEVICE_STATE_REASON_NONE) ==
          REICHWIFI_FAILURE_TIMEOUT);
    CHECK(reichwifi_failure_from_state(NM_ACTIVE_CONNECTION_STATE_REASON_IP_CONFIG_INVALID,
                                       NM_DEVICE_STATE_REASON_NONE) ==
          REICHWIFI_FAILURE_IP_CONFIG);
    CHECK(reichwifi_failure_from_state(NM_ACTIVE_CONNECTION_STATE_REASON_UNKNOWN,
                                       NM_DEVICE_STATE_REASON_SUPPLICANT_TIMEOUT) ==
          REICHWIFI_FAILURE_AUTH);
    CHECK(reichwifi_failure_from_state(NM_ACTIVE_CONNECTION_STATE_REASON_UNKNOWN,
                                       NM_DEVICE_STATE_REASON_SUPPLICANT_DISCONNECT) ==
          REICHWIFI_FAILURE_AUTH);
    CHECK(reichwifi_failure_from_state(NM_ACTIVE_CONNECTION_STATE_REASON_UNKNOWN,
                                       NM_DEVICE_STATE_REASON_SUPPLICANT_FAILED) ==
          REICHWIFI_FAILURE_AUTH);
    CHECK(reichwifi_failure_from_state(NM_ACTIVE_CONNECTION_STATE_REASON_UNKNOWN,
                                       NM_DEVICE_STATE_REASON_SSID_NOT_FOUND) ==
          REICHWIFI_FAILURE_NOT_FOUND);
    CHECK(reichwifi_failure_from_state(NM_ACTIVE_CONNECTION_STATE_REASON_UNKNOWN,
                                       NM_DEVICE_STATE_REASON_DHCP_FAILED) ==
          REICHWIFI_FAILURE_IP_CONFIG);
    CHECK(reichwifi_failure_from_state(NM_ACTIVE_CONNECTION_STATE_REASON_UNKNOWN,
                                       NM_DEVICE_STATE_REASON_IP_CONFIG_UNAVAILABLE) ==
          REICHWIFI_FAILURE_IP_CONFIG);
    CHECK(reichwifi_failure_from_state(NM_ACTIVE_CONNECTION_STATE_REASON_UNKNOWN,
                                       NM_DEVICE_STATE_REASON_CONNECTION_REMOVED) ==
          REICHWIFI_FAILURE_REMOVED);
    CHECK(reichwifi_failure_from_state(NM_ACTIVE_CONNECTION_STATE_REASON_UNKNOWN,
                                       NM_DEVICE_STATE_REASON_USER_REQUESTED) ==
          REICHWIFI_FAILURE_CANCELLED);
    CHECK(reichwifi_failure_from_state(NM_ACTIVE_CONNECTION_STATE_REASON_UNKNOWN,
                                       NM_DEVICE_STATE_REASON_CONFIG_FAILED) ==
          REICHWIFI_FAILURE_CONFIG);
    CHECK(reichwifi_failure_from_state(NM_ACTIVE_CONNECTION_STATE_REASON_UNKNOWN,
                                       NM_DEVICE_STATE_REASON_UNKNOWN) ==
          REICHWIFI_FAILURE_UNKNOWN);
    CHECK(reichwifi_failure_from_state(NM_ACTIVE_CONNECTION_STATE_REASON_NONE,
                                       NM_DEVICE_STATE_REASON_NONE) ==
          REICHWIFI_FAILURE_UNKNOWN);
    return TRUE;
}

static gboolean
test_messages(void)
{
    CHECK(reichwifi_failure_is_auth(REICHWIFI_FAILURE_AUTH));
    CHECK(!reichwifi_failure_is_auth(REICHWIFI_FAILURE_NOT_FOUND));
    CHECK(!reichwifi_failure_is_auth(REICHWIFI_FAILURE_UNKNOWN));

    CHECK(g_strcmp0(reichwifi_failure_message(REICHWIFI_FAILURE_AUTH),
                    "Authentication failed.") == 0);
    CHECK(g_strcmp0(reichwifi_failure_message(REICHWIFI_FAILURE_NOT_FOUND),
                    "Network not found.") == 0);
    CHECK(g_strcmp0(reichwifi_failure_message(REICHWIFI_FAILURE_IP_CONFIG),
                    "Could not obtain an IP address.") == 0);
    CHECK(g_strcmp0(reichwifi_failure_message(REICHWIFI_FAILURE_TIMEOUT),
                    "Connection timed out.") == 0);
    CHECK(g_strcmp0(reichwifi_failure_message(REICHWIFI_FAILURE_REMOVED),
                    "Connection was removed.") == 0);
    CHECK(g_strcmp0(reichwifi_failure_message(REICHWIFI_FAILURE_CANCELLED),
                    "Connection cancelled.") == 0);
    CHECK(g_strcmp0(reichwifi_failure_message(REICHWIFI_FAILURE_CONFIG),
                    "Network configuration failed.") == 0);
    CHECK(g_strcmp0(reichwifi_failure_message(REICHWIFI_FAILURE_UNKNOWN),
                    "Connection failed.") == 0);
    return TRUE;
}

static gboolean
test_errors(void)
{
    GError *error;
    char *text;

    error = g_error_new_literal(NM_DEVICE_ERROR, NM_DEVICE_ERROR_FAILED,
                                "Scanning not allowed immediately following previous scan");
    CHECK(reichwifi_error_is_scan_too_soon(error));
    g_clear_error(&error);

    error = g_error_new_literal(G_IO_ERROR, G_IO_ERROR_FAILED, "other");
    CHECK(!reichwifi_error_is_scan_too_soon(error));
    CHECK(!reichwifi_error_is_scan_too_soon(NULL));
    g_clear_error(&error);

    error = g_error_new_literal(NM_CLIENT_ERROR, NM_CLIENT_ERROR_MANAGER_NOT_RUNNING,
                                "NetworkManager is not running");
    text = reichwifi_error_describe(error);
    CHECK(g_strcmp0(text, "NetworkManager is not running.") == 0);
    g_free(text);
    g_clear_error(&error);

    error = g_error_new_literal(NM_MANAGER_ERROR, NM_MANAGER_ERROR_PERMISSION_DENIED,
                                "Not authorized");
    text = reichwifi_error_describe(error);
    CHECK(g_strcmp0(text, "Permission denied.") == 0);
    g_free(text);
    g_clear_error(&error);

    error = g_error_new_literal(NM_MANAGER_ERROR, NM_MANAGER_ERROR_UNKNOWN_CONNECTION,
                                "unknown");
    text = reichwifi_error_describe(error);
    CHECK(g_strcmp0(text, "Profile no longer exists.") == 0);
    g_free(text);
    g_clear_error(&error);

    error = g_error_new_literal(NM_DEVICE_ERROR, NM_DEVICE_ERROR_NOT_ALLOWED,
                                "not allowed");
    text = reichwifi_error_describe(error);
    CHECK(g_strcmp0(text, "Operation not allowed.") == 0);
    g_free(text);
    g_clear_error(&error);

    error = g_error_new_literal(G_IO_ERROR, G_IO_ERROR_CANCELLED, "cancelled");
    text = reichwifi_error_describe(error);
    CHECK(g_strcmp0(text, "Operation cancelled.") == 0);
    g_free(text);
    g_clear_error(&error);

    error = g_error_new_literal(G_IO_ERROR, G_IO_ERROR_FAILED, "backend exploded");
    text = reichwifi_error_describe(error);
    CHECK(g_strcmp0(text, "backend exploded") == 0);
    g_free(text);
    g_clear_error(&error);

    text = reichwifi_error_describe(NULL);
    CHECK(g_strcmp0(text, "Unknown error.") == 0);
    g_free(text);
    return TRUE;
}

int
main(void)
{
    gboolean ok = TRUE;

    ok = test_state_mapping() && ok;
    ok = test_messages() && ok;
    ok = test_errors() && ok;

    if (!ok) {
        g_printerr("error mapping tests failed\n");
        return 1;
    }
    g_print("ok - %u checks passed\n", tests_run);
    return 0;
}
