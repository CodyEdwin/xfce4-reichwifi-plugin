#include <glib.h>
#include <string.h>

#include "wifi-model.h"
#include "wifi-security.h"

static guint tests_run;

#define CHECK(expr) \
    do { \
        tests_run++; \
        if (!(expr)) { \
            g_printerr("FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
            return FALSE; \
        } \
    } while (0)

#define SEC(name) NM_802_11_AP_SEC_##name

static ReichwifiNetwork *
make_network(const char *ssid, guint8 strength, guint32 frequency, gboolean active,
             gboolean saved, const char *uuid)
{
    ReichwifiNetwork *network = g_new0(ReichwifiNetwork, 1);

    network->ssid = g_bytes_new(ssid, strlen(ssid));
    network->name = reichwifi_ssid_to_text(network->ssid);
    network->bssid = g_strdup("00:11:22:33:44:55");
    network->security = REICHWIFI_SECURITY_WPA2;
    network->strength = strength;
    network->frequency = frequency;
    network->max_bitrate = 650000;
    network->active = active;
    network->saved = saved;
    network->connection_uuid = g_strdup(uuid);
    return network;
}

static gboolean
test_sanitize(void)
{
    char *out;

    out = reichwifi_text_sanitize(NULL);
    CHECK(g_strcmp0(out, "Unknown") == 0);
    g_free(out);

    out = reichwifi_text_sanitize("   \t\n ");
    CHECK(g_strcmp0(out, "Unknown") == 0);
    g_free(out);

    out = reichwifi_text_sanitize("  home    wifi  ");
    CHECK(g_strcmp0(out, "home wifi") == 0);
    g_free(out);

    out = reichwifi_text_sanitize("line\nbreak\ttab");
    CHECK(g_strcmp0(out, "line break tab") == 0);
    g_free(out);

    out = reichwifi_text_sanitize("safe\xe2\x80\xae" "evil\xe2\x80\x8bname");
    CHECK(g_strcmp0(out, "safeevilname") == 0);
    g_free(out);

    out = reichwifi_text_sanitize("bad\xff\xfeutf8");
    CHECK(g_utf8_validate(out, -1, NULL));
    CHECK(strstr(out, "bad") != NULL);
    CHECK(strstr(out, "utf8") != NULL);
    g_free(out);

    out = reichwifi_text_sanitize_len("ab\0cd", 5);
    CHECK(g_strcmp0(out, "ab cd") == 0);
    g_free(out);

    out = reichwifi_text_sanitize_len("hello", -1);
    CHECK(g_strcmp0(out, "hello") == 0);
    g_free(out);

    out = reichwifi_text_sanitize("caf\xc3\xa9 \xf0\x9f\x93\xa1");
    CHECK(g_strcmp0(out, "caf\xc3\xa9 \xf0\x9f\x93\xa1") == 0);
    g_free(out);

    return TRUE;
}

static gboolean
test_matches(void)
{
    CHECK(reichwifi_text_matches("HomeNetwork", "home"));
    CHECK(reichwifi_text_matches("HomeNetwork", "NET"));
    CHECK(reichwifi_text_matches("HomeNetwork", "  network "));
    CHECK(!reichwifi_text_matches("HomeNetwork", "office"));
    CHECK(reichwifi_text_matches("HomeNetwork", ""));
    CHECK(reichwifi_text_matches("HomeNetwork", NULL));
    CHECK(!reichwifi_text_matches(NULL, "home"));
    CHECK(reichwifi_text_matches(NULL, " "));
    CHECK(reichwifi_text_matches("CAF\xc3\x89", "caf\xc3\xa9"));
    return TRUE;
}

static gboolean
test_security_classify(void)
{
    CHECK(reichwifi_security_classify(0, 0, 0) == REICHWIFI_SECURITY_OPEN);
    CHECK(reichwifi_security_classify(NM_802_11_AP_FLAGS_WPS, 0, 0) ==
          REICHWIFI_SECURITY_OPEN);
    CHECK(reichwifi_security_classify(NM_802_11_AP_FLAGS_PRIVACY, 0, 0) ==
          REICHWIFI_SECURITY_WEP);
    CHECK(reichwifi_security_classify(0, SEC(KEY_MGMT_PSK), 0) ==
          REICHWIFI_SECURITY_WPA);
    CHECK(reichwifi_security_classify(0, 0, SEC(KEY_MGMT_PSK)) ==
          REICHWIFI_SECURITY_WPA2);
    CHECK(reichwifi_security_classify(0, 0, SEC(KEY_MGMT_PSK) | SEC(KEY_MGMT_SAE)) ==
          REICHWIFI_SECURITY_WPA2_WPA3);
    CHECK(reichwifi_security_classify(0, 0, SEC(KEY_MGMT_SAE)) ==
          REICHWIFI_SECURITY_WPA3);
    CHECK(reichwifi_security_classify(0, 0, SEC(KEY_MGMT_OWE)) ==
          REICHWIFI_SECURITY_OWE);
    CHECK(reichwifi_security_classify(0, 0, SEC(KEY_MGMT_OWE_TM)) ==
          REICHWIFI_SECURITY_OWE);
    CHECK(reichwifi_security_classify(0, 0, SEC(KEY_MGMT_802_1X)) ==
          REICHWIFI_SECURITY_ENTERPRISE);
    CHECK(reichwifi_security_classify(0, SEC(KEY_MGMT_802_1X), 0) ==
          REICHWIFI_SECURITY_ENTERPRISE);
    CHECK(reichwifi_security_classify(0, 0, SEC(KEY_MGMT_EAP_SUITE_B_192)) ==
          REICHWIFI_SECURITY_ENTERPRISE);
    CHECK(reichwifi_security_classify(NM_802_11_AP_FLAGS_PRIVACY,
                                      SEC(PAIR_WEP40) | SEC(GROUP_WEP40), 0) ==
          REICHWIFI_SECURITY_WEP);
    CHECK(reichwifi_security_classify(0, 0, SEC(PAIR_CCMP) | SEC(GROUP_CCMP)) ==
          REICHWIFI_SECURITY_WPA2);
    CHECK(reichwifi_security_classify(0, SEC(PAIR_TKIP) | SEC(GROUP_TKIP), 0) ==
          REICHWIFI_SECURITY_WPA);
    return TRUE;
}

static gboolean
test_security_labels(void)
{
    CHECK(g_strcmp0(reichwifi_security_label(REICHWIFI_SECURITY_OPEN), "OPEN") == 0);
    CHECK(g_strcmp0(reichwifi_security_label(REICHWIFI_SECURITY_WPA2), "WPA2") == 0);
    CHECK(g_strcmp0(reichwifi_security_label(REICHWIFI_SECURITY_WPA2_WPA3), "WPA2/3") == 0);
    CHECK(g_strcmp0(reichwifi_security_label(REICHWIFI_SECURITY_ENTERPRISE), "802.1X") == 0);
    CHECK(g_strcmp0(reichwifi_security_label(REICHWIFI_SECURITY_UNKNOWN), "UNKNOWN") == 0);

    CHECK(!reichwifi_security_needs_password(REICHWIFI_SECURITY_OPEN));
    CHECK(!reichwifi_security_needs_password(REICHWIFI_SECURITY_OWE));
    CHECK(reichwifi_security_needs_password(REICHWIFI_SECURITY_WPA2));
    CHECK(reichwifi_security_needs_password(REICHWIFI_SECURITY_WPA3));

    CHECK(reichwifi_security_supported_for_new(REICHWIFI_SECURITY_OPEN));
    CHECK(reichwifi_security_supported_for_new(REICHWIFI_SECURITY_OWE));
    CHECK(reichwifi_security_supported_for_new(REICHWIFI_SECURITY_WPA3));
    CHECK(reichwifi_security_supported_for_new(REICHWIFI_SECURITY_WPA2_WPA3));
    CHECK(!reichwifi_security_supported_for_new(REICHWIFI_SECURITY_WEP));
    CHECK(!reichwifi_security_supported_for_new(REICHWIFI_SECURITY_ENTERPRISE));
    CHECK(!reichwifi_security_supported_for_new(REICHWIFI_SECURITY_UNKNOWN));

    CHECK(g_strcmp0(reichwifi_security_key_mgmt(REICHWIFI_SECURITY_WPA2), "wpa-psk") == 0);
    CHECK(g_strcmp0(reichwifi_security_key_mgmt(REICHWIFI_SECURITY_WPA2_WPA3), "wpa-psk") == 0);
    CHECK(g_strcmp0(reichwifi_security_key_mgmt(REICHWIFI_SECURITY_WPA3), "sae") == 0);
    CHECK(g_strcmp0(reichwifi_security_key_mgmt(REICHWIFI_SECURITY_OWE), "owe") == 0);
    CHECK(reichwifi_security_key_mgmt(REICHWIFI_SECURITY_OPEN) == NULL);
    CHECK(reichwifi_security_key_mgmt(REICHWIFI_SECURITY_WEP) == NULL);
    return TRUE;
}

static gboolean
test_passwords(void)
{
    const char *hex64 =
        "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

    CHECK(reichwifi_security_password_valid(REICHWIFI_SECURITY_OPEN, NULL));
    CHECK(reichwifi_security_password_valid(REICHWIFI_SECURITY_OWE, ""));
    CHECK(reichwifi_security_password_valid(REICHWIFI_SECURITY_WPA2, "12345678"));
    CHECK(reichwifi_security_password_valid(REICHWIFI_SECURITY_WPA2, hex64));
    CHECK(!reichwifi_security_password_valid(REICHWIFI_SECURITY_WPA2, "1234567"));
    CHECK(!reichwifi_security_password_valid(REICHWIFI_SECURITY_WPA2, "short"));
    CHECK(!reichwifi_security_password_valid(REICHWIFI_SECURITY_WPA2, NULL));
    CHECK(!reichwifi_security_password_valid(REICHWIFI_SECURITY_WPA2,
                                             "gggggggggggggggggggggggggggggggg"
                                             "gggggggggggggggggggggggggggggggg"));
    CHECK(!reichwifi_security_password_valid(REICHWIFI_SECURITY_WPA2,
                                             "pass\nword123"));
    CHECK(reichwifi_security_password_valid(REICHWIFI_SECURITY_WPA3, "12345678"));
    CHECK(!reichwifi_security_password_valid(REICHWIFI_SECURITY_WPA3, "1234567"));
    CHECK(!reichwifi_security_password_valid(REICHWIFI_SECURITY_WPA3, hex64));
    CHECK(reichwifi_security_password_valid(REICHWIFI_SECURITY_WPA2_WPA3, hex64));
    CHECK(!reichwifi_security_password_valid(REICHWIFI_SECURITY_WEP, "password"));
    CHECK(!reichwifi_security_password_valid(REICHWIFI_SECURITY_ENTERPRISE, "x"));
    return TRUE;
}

static gboolean
test_radio_formatting(void)
{
    char *text;

    CHECK(reichwifi_strength_level(0) == 0);
    CHECK(reichwifi_strength_level(19) == 0);
    CHECK(reichwifi_strength_level(20) == 1);
    CHECK(reichwifi_strength_level(39) == 1);
    CHECK(reichwifi_strength_level(40) == 2);
    CHECK(reichwifi_strength_level(59) == 2);
    CHECK(reichwifi_strength_level(60) == 3);
    CHECK(reichwifi_strength_level(79) == 3);
    CHECK(reichwifi_strength_level(80) == 4);
    CHECK(reichwifi_strength_level(100) == 4);

    CHECK(g_strcmp0(reichwifi_band_label(2412), "2.4 GHz") == 0);
    CHECK(g_strcmp0(reichwifi_band_label(5180), "5 GHz") == 0);
    CHECK(g_strcmp0(reichwifi_band_label(5955), "6 GHz") == 0);
    CHECK(g_strcmp0(reichwifi_band_label(0), "?") == 0);

    CHECK(reichwifi_channel_for_frequency(2412) == 1);
    CHECK(reichwifi_channel_for_frequency(2437) == 6);
    CHECK(reichwifi_channel_for_frequency(2484) == 14);
    CHECK(reichwifi_channel_for_frequency(5180) == 36);
    CHECK(reichwifi_channel_for_frequency(5745) == 149);
    CHECK(reichwifi_channel_for_frequency(5955) == 1);
    CHECK(reichwifi_channel_for_frequency(6135) == 37);
    CHECK(reichwifi_channel_for_frequency(0) == 0);

    text = reichwifi_rate_label(1170000);
    CHECK(g_strcmp0(text, "1170 Mbps") == 0);
    g_free(text);
    text = reichwifi_rate_label(57700);
    CHECK(g_strcmp0(text, "57.7 Mbps") == 0);
    g_free(text);
    text = reichwifi_rate_label(0);
    CHECK(g_strcmp0(text, "?") == 0);
    g_free(text);

    CHECK(g_strcmp0(reichwifi_autoconnect_label(TRUE), "AUTO: ON") == 0);
    CHECK(g_strcmp0(reichwifi_autoconnect_label(FALSE), "AUTO: OFF") == 0);

    return TRUE;
}

static gboolean
test_normalize(void)
{
    GPtrArray *networks = g_ptr_array_new_with_free_func((GDestroyNotify) reichwifi_network_free);
    ReichwifiNetwork *network;

    g_ptr_array_add(networks, make_network("alpha", 30, 2412, FALSE, TRUE, "uuid-alpha"));
    g_ptr_array_add(networks, make_network("beta", 90, 5180, TRUE, TRUE, "uuid-beta"));
    g_ptr_array_add(networks, make_network("alpha", 70, 2437, FALSE, TRUE, "uuid-alpha"));
    g_ptr_array_add(networks, make_network("beta", 40, 2412, FALSE, FALSE, NULL));
    g_ptr_array_add(networks, make_network("gamma", 35, 2412, TRUE, FALSE, NULL));
    g_ptr_array_add(networks, make_network("gamma", 88, 5180, FALSE, TRUE, "uuid-gamma"));
    g_ptr_array_add(networks, make_network("delta", 50, 5180, FALSE, FALSE, NULL));
    g_ptr_array_add(networks, make_network("delta", 50, 5180, FALSE, FALSE, NULL));
    network = make_network("", 99, 2412, FALSE, FALSE, NULL);
    g_ptr_array_add(networks, network);

    reichwifi_networks_normalize(networks);

    CHECK(networks->len == 4);

    network = g_ptr_array_index(networks, 0); /* beta */
    CHECK(g_strcmp0(network->name, "beta") == 0);
    CHECK(network->active);
    CHECK(network->saved);
    CHECK(network->strength == 90);
    CHECK(network->frequency == 5180);
    CHECK(g_strcmp0(network->connection_uuid, "uuid-beta") == 0);

    network = g_ptr_array_index(networks, 1); /* gamma: active AP wins over stronger */
    CHECK(g_strcmp0(network->name, "gamma") == 0);
    CHECK(network->active);
    CHECK(network->saved);
    CHECK(network->strength == 35);
    CHECK(network->frequency == 2412);
    CHECK(g_strcmp0(network->connection_uuid, "uuid-gamma") == 0);

    network = g_ptr_array_index(networks, 2); /* alpha: strongest AP wins */
    CHECK(g_strcmp0(network->name, "alpha") == 0);
    CHECK(!network->active);
    CHECK(network->saved);
    CHECK(network->strength == 70);
    CHECK(network->frequency == 2437);
    CHECK(g_strcmp0(network->connection_uuid, "uuid-alpha") == 0);

    network = g_ptr_array_index(networks, 3); /* delta */
    CHECK(g_strcmp0(network->name, "delta") == 0);
    CHECK(network->strength == 50);

    /* Unknown saved flag comes from the weaker duplicate. */
    g_ptr_array_set_size(networks, 0);
    g_ptr_array_add(networks, make_network("solo", 60, 2412, FALSE, FALSE, NULL));
    g_ptr_array_add(networks, make_network("solo", 20, 2412, FALSE, TRUE, "uuid-solo"));
    reichwifi_networks_normalize(networks);
    CHECK(networks->len == 1);
    network = g_ptr_array_index(networks, 0);
    CHECK(network->strength == 60);
    CHECK(network->saved);
    CHECK(g_strcmp0(network->connection_uuid, "uuid-solo") == 0);

    reichwifi_networks_free(networks);
    return TRUE;
}

static gboolean
test_profiles(void)
{
    GPtrArray *profiles = g_ptr_array_new_with_free_func((GDestroyNotify) reichwifi_profile_free);
    ReichwifiProfile *profile;

    profile = g_new0(ReichwifiProfile, 1);
    profile->name = g_strdup("zeta");
    profile->uuid = g_strdup("u-zeta");
    profile->autoconnect = TRUE;
    g_ptr_array_add(profiles, profile);

    profile = g_new0(ReichwifiProfile, 1);
    profile->name = g_strdup("alpha");
    profile->uuid = g_strdup("u-alpha");
    profile->autoconnect = TRUE;
    g_ptr_array_add(profiles, profile);

    profile = g_new0(ReichwifiProfile, 1);
    profile->name = g_strdup("omega");
    profile->uuid = g_strdup("u-omega");
    profile->active = TRUE;
    g_ptr_array_add(profiles, profile);

    reichwifi_profiles_sort(profiles);
    CHECK(g_strcmp0(((ReichwifiProfile *) g_ptr_array_index(profiles, 0))->uuid, "u-omega") == 0);
    CHECK(g_strcmp0(((ReichwifiProfile *) g_ptr_array_index(profiles, 1))->uuid, "u-alpha") == 0);
    CHECK(g_strcmp0(((ReichwifiProfile *) g_ptr_array_index(profiles, 2))->uuid, "u-zeta") == 0);

    profile = reichwifi_profile_copy(g_ptr_array_index(profiles, 0));
    CHECK(profile != NULL);
    CHECK(profile->active);
    CHECK(g_strcmp0(profile->name, "omega") == 0);
    reichwifi_profile_free(profile);
    reichwifi_profiles_free(profiles);
    return TRUE;
}

static gboolean
test_bytes(void)
{
    GBytes *a = g_bytes_new("same", 4);
    GBytes *b = g_bytes_new("same", 4);
    GBytes *c = g_bytes_new("diff", 4);
    char *text;

    CHECK(reichwifi_ssid_equal(a, b));
    CHECK(!reichwifi_ssid_equal(a, c));
    CHECK(!reichwifi_ssid_equal(a, NULL));
    CHECK(reichwifi_ssid_equal(NULL, NULL));

    text = reichwifi_ssid_to_text(a);
    CHECK(g_strcmp0(text, "same") == 0);
    g_free(text);
    g_bytes_unref(a);
    g_bytes_unref(b);
    g_bytes_unref(c);
    return TRUE;
}

int
main(void)
{
    gboolean ok = TRUE;

    ok = test_sanitize() && ok;
    ok = test_matches() && ok;
    ok = test_security_classify() && ok;
    ok = test_security_labels() && ok;
    ok = test_passwords() && ok;
    ok = test_radio_formatting() && ok;
    ok = test_normalize() && ok;
    ok = test_profiles() && ok;
    ok = test_bytes() && ok;

    if (!ok) {
        g_printerr("model tests failed\n");
        return 1;
    }
    g_print("ok - %u checks passed\n", tests_run);
    return 0;
}
