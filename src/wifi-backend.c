#include "wifi-backend.h"

#include <stdarg.h>
#include <string.h>

#include "wifi-connection.h"
#include "wifi-errors.h"

typedef enum {
    RW_BUSY_NONE = 0,
    RW_BUSY_ACTIVATE,
    RW_BUSY_DISCONNECT,
    RW_BUSY_FORGET,
    RW_BUSY_AUTOCONNECT,
    RW_BUSY_RADIO
} ReichwifiBusyOp;

struct _ReichwifiBackend {
    GObject parent_instance;

    NMClient *client;
    NMDeviceWifi *device;
    GCancellable *cancellable;
    char *client_error;

    guint changed_id;
    guint scan_timer_id;
    gboolean scanning;
    gboolean scan_announce;

    ReichwifiBusyOp busy_op;
    GBytes *pending_ssid;
    char *pending_name;
    char *pending_uuid;
    ReichwifiSecurity pending_security;
    gboolean pending_was_new;
    gboolean pending_radio_enabled;
    NMActiveConnection *pending_active;
    guint activation_timeout_id;

    gboolean disposing;
};

typedef struct {
    ReichwifiBackend *self;
    NMRemoteConnection *connection;
    char *name;
    gboolean enabled;
} ProfileOp;

enum {
    SIGNAL_CHANGED,
    SIGNAL_BUSY_CHANGED,
    SIGNAL_NOTICE,
    SIGNAL_CONNECT_FAILED,
    N_SIGNALS
};

static guint signals[N_SIGNALS];

G_DEFINE_TYPE(ReichwifiBackend, reichwifi_backend, G_TYPE_OBJECT)

static void emit_notice(ReichwifiBackend *self, ReichwifiNoticeLevel level,
                        const char *format, ...) G_GNUC_PRINTF(3, 4);
static void set_busy(ReichwifiBackend *self, ReichwifiBusyOp op);
static void clear_pending_fields(ReichwifiBackend *self);
static void pick_device(ReichwifiBackend *self);
static void on_pending_state_changed(NMActiveConnection *active, guint new_state,
                                     guint old_state, gpointer user_data);
static gboolean on_activation_timeout(gpointer user_data);
static void fail_pending_activation(ReichwifiBackend *self, const char *reason,
                                    gboolean retryable, gboolean was_new);

static void
emit_notice(ReichwifiBackend *self, ReichwifiNoticeLevel level,
            const char *format, ...)
{
    va_list args;
    char *message;

    if (self->disposing)
        return;

    va_start(args, format);
    message = g_strdup_vprintf(format, args);
    va_end(args);
    g_signal_emit(self, signals[SIGNAL_NOTICE], 0, (gint) level, message);
    g_free(message);
}

static gboolean
on_changed_timeout(gpointer user_data)
{
    ReichwifiBackend *self = user_data;

    self->changed_id = 0;
    if (!self->disposing)
        g_signal_emit(self, signals[SIGNAL_CHANGED], 0);
    return G_SOURCE_REMOVE;
}

static void
schedule_changed(ReichwifiBackend *self)
{
    if (self->disposing || self->changed_id != 0)
        return;
    self->changed_id = g_timeout_add(40, on_changed_timeout, self);
}

static void
set_busy(ReichwifiBackend *self, ReichwifiBusyOp op)
{
    if (self->busy_op == op)
        return;
    self->busy_op = op;
    if (!self->disposing) {
        g_signal_emit(self, signals[SIGNAL_BUSY_CHANGED], 0);
        schedule_changed(self);
    }
}

static void
clear_pending_fields(ReichwifiBackend *self)
{
    if (self->pending_active != NULL) {
        g_signal_handlers_disconnect_by_data(self->pending_active, self);
        g_clear_object(&self->pending_active);
    }
    if (self->activation_timeout_id != 0) {
        g_source_remove(self->activation_timeout_id);
        self->activation_timeout_id = 0;
    }
    g_clear_pointer(&self->pending_ssid, g_bytes_unref);
    g_clear_pointer(&self->pending_name, g_free);
    g_clear_pointer(&self->pending_uuid, g_free);
    self->pending_security = REICHWIFI_SECURITY_UNKNOWN;
    self->pending_was_new = FALSE;
}

static gboolean
scan_is_benign(const GError *error)
{
    return reichwifi_error_is_scan_too_soon(error);
}

static void
cancel_scan_timer(ReichwifiBackend *self)
{
    if (self->scan_timer_id != 0) {
        g_source_remove(self->scan_timer_id);
        self->scan_timer_id = 0;
    }
}

static gboolean
on_scan_timeout(gpointer user_data)
{
    ReichwifiBackend *self = user_data;

    self->scan_timer_id = 0;
    if (!self->disposing && self->scanning) {
        self->scanning = FALSE;
        schedule_changed(self);
    }
    return G_SOURCE_REMOVE;
}

static void
on_scan_ready(GObject *source, GAsyncResult *result, gpointer user_data)
{
    ReichwifiBackend *self = user_data;
    GError *error = NULL;
    const gboolean ok = nm_device_wifi_request_scan_finish(NM_DEVICE_WIFI(source),
                                                           result, &error);

    if (self->disposing) {
        g_clear_error(&error);
        g_object_unref(self);
        return;
    }

    if (!ok && error != NULL) {
        const gboolean benign = scan_is_benign(error);

        if (self->scanning) {
            self->scanning = FALSE;
            cancel_scan_timer(self);
        }
        if (benign) {
            if (self->scan_announce)
                emit_notice(self, REICHWIFI_NOTICE_INFO,
                            "Scan already in progress.");
        } else {
            char *detail = reichwifi_error_describe(error);
            emit_notice(self, REICHWIFI_NOTICE_ERROR, "Scan failed: %s", detail);
            g_free(detail);
        }
        schedule_changed(self);
    }
    self->scan_announce = FALSE;
    g_clear_error(&error);
    g_object_unref(self);
}

static void
on_last_scan_changed(NMDeviceWifi *device, GParamSpec *pspec, gpointer user_data)
{
    ReichwifiBackend *self = user_data;
    (void) device;
    (void) pspec;

    if (self->disposing)
        return;
    cancel_scan_timer(self);
    if (self->scanning) {
        self->scanning = FALSE;
        self->scan_announce = FALSE;
    }
    schedule_changed(self);
}

static void
on_client_changed(GObject *instance, GParamSpec *pspec, gpointer user_data)
{
    (void) instance;
    (void) pspec;
    schedule_changed(user_data);
}

static void
on_device_ap_changed(NMDeviceWifi *device, NMAccessPoint *ap, gpointer user_data)
{
    (void) device;
    (void) ap;
    schedule_changed(user_data);
}

static void
on_device_state_changed(NMDevice *device, guint new_state, guint old_state,
                        guint reason, gpointer user_data)
{
    ReichwifiBackend *self = user_data;
    (void) device;
    (void) old_state;

    if (self->disposing)
        return;

    if (new_state == NM_DEVICE_STATE_FAILED && self->pending_active != NULL) {
        const ReichwifiFailureKind kind = reichwifi_failure_from_state(
            nm_active_connection_get_state_reason(self->pending_active),
            (NMDeviceStateReason) reason);
        const gboolean auth = reichwifi_failure_is_auth(kind);
        const gboolean retryable = self->pending_was_new &&
                                   reichwifi_security_needs_password(self->pending_security) &&
                                   auth;

        fail_pending_activation(self, reichwifi_failure_message(kind),
                                retryable, self->pending_was_new);
    }
    schedule_changed(self);
}

static void
on_device_notify_changed(GObject *instance, GParamSpec *pspec, gpointer user_data)
{
    (void) instance;
    (void) pspec;
    schedule_changed(user_data);
}

static void
attach_device_signals(ReichwifiBackend *self)
{
    NMDeviceWifi *device = self->device;

    if (device == NULL)
        return;

    g_signal_connect(device, "access-point-added",
                     G_CALLBACK(on_device_ap_changed), self);
    g_signal_connect(device, "access-point-removed",
                     G_CALLBACK(on_device_ap_changed), self);
    g_signal_connect(device, "state-changed",
                     G_CALLBACK(on_device_state_changed), self);
    g_signal_connect(device, "notify::active-access-point",
                     G_CALLBACK(on_device_notify_changed), self);
    g_signal_connect(device, "notify::active-connection",
                     G_CALLBACK(on_device_notify_changed), self);
    g_signal_connect(device, "notify::last-scan",
                     G_CALLBACK(on_last_scan_changed), self);
    g_signal_connect(device, "notify::bitrate",
                     G_CALLBACK(on_device_notify_changed), self);
    g_signal_connect(device, "notify::ip4-config",
                     G_CALLBACK(on_device_notify_changed), self);
}

static void
set_device(ReichwifiBackend *self, NMDeviceWifi *device)
{
    if (self->device == device)
        return;
    if (self->device != NULL) {
        g_signal_handlers_disconnect_by_data(self->device, self);
        g_clear_object(&self->device);
    }
    if (device != NULL) {
        self->device = g_object_ref(device);
        attach_device_signals(self);
    }
    schedule_changed(self);
}

static void
pick_device(ReichwifiBackend *self)
{
    const GPtrArray *devices;

    if (self->client == NULL || self->device != NULL)
        return;
    devices = nm_client_get_devices(self->client);
    for (guint i = 0; devices != NULL && i < devices->len; i++) {
        NMDevice *device = g_ptr_array_index(devices, i);
        if (NM_IS_DEVICE_WIFI(device)) {
            set_device(self, NM_DEVICE_WIFI(device));
            return;
        }
    }
}

static void
on_client_device_added(NMClient *client, NMDevice *device, gpointer user_data)
{
    ReichwifiBackend *self = user_data;
    (void) client;

    if (self->disposing)
        return;
    if (NM_IS_DEVICE_WIFI(device))
        pick_device(self);
    else if (self->device == NULL)
        pick_device(self);
    schedule_changed(self);
}

static void
on_client_device_removed(NMClient *client, NMDevice *device, gpointer user_data)
{
    ReichwifiBackend *self = user_data;
    (void) client;

    if (self->disposing)
        return;
    if (self->device != NULL && NM_DEVICE(self->device) == device) {
        set_device(self, NULL);
        pick_device(self);
    }
    schedule_changed(self);
}

static void
on_client_connection_added(NMClient *client, NMRemoteConnection *connection,
                           gpointer user_data)
{
    (void) client;
    (void) connection;
    schedule_changed(user_data);
}

static void
on_client_connection_removed(NMClient *client, NMRemoteConnection *connection,
                             gpointer user_data)
{
    (void) client;
    (void) connection;
    schedule_changed(user_data);
}

static void
on_client_active_connection_changed(NMClient *client, NMActiveConnection *connection,
                                    gpointer user_data)
{
    (void) client;
    (void) connection;
    schedule_changed(user_data);
}

static void
attach_client_signals(ReichwifiBackend *self)
{
    NMClient *client = self->client;

    if (client == NULL)
        return;

    g_signal_connect(client, "device-added", G_CALLBACK(on_client_device_added), self);
    g_signal_connect(client, "device-removed", G_CALLBACK(on_client_device_removed), self);
    g_signal_connect(client, "connection-added", G_CALLBACK(on_client_connection_added), self);
    g_signal_connect(client, "connection-removed", G_CALLBACK(on_client_connection_removed), self);
    g_signal_connect(client, "active-connection-added",
                     G_CALLBACK(on_client_active_connection_changed), self);
    g_signal_connect(client, "active-connection-removed",
                     G_CALLBACK(on_client_active_connection_changed), self);
    g_signal_connect(client, "notify::nm-running", G_CALLBACK(on_client_changed), self);
    g_signal_connect(client, "notify::wireless-enabled", G_CALLBACK(on_client_changed), self);
    g_signal_connect(client, "notify::wireless-hardware-enabled",
                     G_CALLBACK(on_client_changed), self);
    g_signal_connect(client, "notify::state", G_CALLBACK(on_client_changed), self);
    g_signal_connect(client, "notify::connectivity", G_CALLBACK(on_client_changed), self);
    g_signal_connect(client, "notify::active-connections",
                     G_CALLBACK(on_client_changed), self);
    g_signal_connect(client, "notify::primary-connection",
                     G_CALLBACK(on_client_changed), self);
    g_signal_connect(client, "notify::activating-connection",
                     G_CALLBACK(on_client_changed), self);
}

static void
on_client_ready(GObject *source, GAsyncResult *result, gpointer user_data)
{
    ReichwifiBackend *self = user_data;
    GError *error = NULL;
    NMClient *client = nm_client_new_finish(result, &error);
    (void) source;

    if (self->disposing) {
        if (client != NULL)
            g_object_unref(client);
        g_clear_error(&error);
        g_object_unref(self);
        return;
    }

    if (client == NULL) {
        char *detail = reichwifi_error_describe(error);
        g_free(self->client_error);
        self->client_error = g_strdup_printf("NetworkManager unavailable: %s", detail);
        g_free(detail);
        g_clear_error(&error);
        emit_notice(self, REICHWIFI_NOTICE_ERROR, "%s", self->client_error);
        schedule_changed(self);
        g_object_unref(self);
        return;
    }

    g_clear_pointer(&self->client_error, g_free);
    self->client = client;
    attach_client_signals(self);
    pick_device(self);
    schedule_changed(self);
    g_object_unref(self);
}

static GVariant *
empty_options(void)
{
    return g_variant_ref_sink(g_variant_new_array(G_VARIANT_TYPE("{sv}"), NULL, 0));
}

static gboolean
ensure_device(ReichwifiBackend *self)
{
    if (self->client == NULL) {
        emit_notice(self, REICHWIFI_NOTICE_INFO, "NetworkManager is still starting.");
        return FALSE;
    }
    if (!nm_client_get_nm_running(self->client)) {
        emit_notice(self, REICHWIFI_NOTICE_ERROR, "NetworkManager is not running.");
        return FALSE;
    }
    if (self->device == NULL) {
        emit_notice(self, REICHWIFI_NOTICE_ERROR, "No Wi-Fi adapter found.");
        return FALSE;
    }
    return TRUE;
}

static gboolean
ensure_idle(ReichwifiBackend *self)
{
    if (!ensure_device(self))
        return FALSE;
    if (self->busy_op != RW_BUSY_NONE) {
        emit_notice(self, REICHWIFI_NOTICE_ERROR, "Another operation is in progress.");
        return FALSE;
    }
    return TRUE;
}

static gboolean
ensure_radio_on(ReichwifiBackend *self)
{
    if (!nm_client_wireless_get_enabled(self->client) ||
        !nm_client_wireless_hardware_get_enabled(self->client)) {
        emit_notice(self, REICHWIFI_NOTICE_ERROR, "Wi-Fi is off.");
        return FALSE;
    }
    return TRUE;
}

static NMAccessPoint *
find_best_ap(NMDeviceWifi *device, GBytes *ssid)
{
    const GPtrArray *aps;
    NMAccessPoint *best = NULL;
    guint8 best_strength = 0;

    if (device == NULL || ssid == NULL || g_bytes_get_size(ssid) == 0)
        return NULL;

    aps = nm_device_wifi_get_access_points(device);
    for (guint i = 0; aps != NULL && i < aps->len; i++) {
        NMAccessPoint *ap = g_ptr_array_index(aps, i);
        GBytes *ap_ssid = nm_access_point_get_ssid(ap);
        const guint8 strength = nm_access_point_get_strength(ap);

        if (ap_ssid == NULL || !g_bytes_equal(ap_ssid, ssid))
            continue;
        if (best == NULL || strength > best_strength) {
            best = ap;
            best_strength = strength;
        }
    }
    return best;
}

static const char *
ap_specific_object(NMDeviceWifi *device, GBytes *ssid)
{
    NMAccessPoint *ap = find_best_ap(device, ssid);

    return ap != NULL ? nm_object_get_path(NM_OBJECT(ap)) : NULL;
}

static char *
connection_display_name(NMConnection *connection)
{
    NMSettingWireless *sw = nm_connection_get_setting_wireless(connection);
    GBytes *ssid = sw != NULL ? nm_setting_wireless_get_ssid(sw) : NULL;

    if (ssid != NULL && g_bytes_get_size(ssid) > 0)
        return reichwifi_ssid_to_text(ssid);
    return reichwifi_text_sanitize(nm_connection_get_id(connection));
}

static void
discard_ready(GObject *source, GAsyncResult *result, gpointer user_data)
{
    GError *error = NULL;

    (void) user_data;
    if (!nm_remote_connection_delete_finish(NM_REMOTE_CONNECTION(source), result, &error)) {
        g_debug("ReichWiFi: could not discard failed profile: %s", error->message);
        g_clear_error(&error);
    }
}

static void
discard_new_connection(ReichwifiBackend *self, const char *uuid,
                       NMActiveConnection *active)
{
    NMRemoteConnection *remote = NULL;

    if (self->client == NULL)
        return;
    if (active != NULL)
        remote = nm_active_connection_get_connection(active);
    if (remote == NULL && uuid != NULL)
        remote = nm_client_get_connection_by_uuid(self->client, uuid);
    if (remote == NULL) {
        g_debug("ReichWiFi: no newly created profile found to discard");
        return;
    }
    nm_remote_connection_delete_async(remote, self->cancellable, discard_ready, NULL);
}

static void
handle_activation_success(ReichwifiBackend *self)
{
    char *name = g_strdup(self->pending_name != NULL ? self->pending_name : "network");

    clear_pending_fields(self);
    set_busy(self, RW_BUSY_NONE);
    emit_notice(self, REICHWIFI_NOTICE_SUCCESS, "Connected to \"%s\".", name);
    g_free(name);
    schedule_changed(self);
}

static void
fail_pending_activation(ReichwifiBackend *self, const char *reason,
                        gboolean retryable, gboolean was_new)
{
    char *name = g_strdup(self->pending_name != NULL ? self->pending_name : "network");
    char *uuid = g_strdup(self->pending_uuid);
    NMActiveConnection *active = self->pending_active != NULL
                                     ? g_object_ref(self->pending_active)
                                     : NULL;

    clear_pending_fields(self);
    set_busy(self, RW_BUSY_NONE);
    if (was_new)
        discard_new_connection(self, uuid, active);
    g_clear_object(&active);

    emit_notice(self, REICHWIFI_NOTICE_ERROR, "Could not connect to \"%s\": %s",
                name, reason);
    g_signal_emit(self, signals[SIGNAL_CONNECT_FAILED], 0, name, reason, retryable);
    g_free(uuid);
    g_free(name);
    schedule_changed(self);
}

static void
on_pending_state_changed(NMActiveConnection *active, guint new_state,
                         guint old_state, gpointer user_data)
{
    ReichwifiBackend *self = user_data;
    (void) old_state;

    if (self->disposing || self->pending_active == NULL || active != self->pending_active)
        return;

    if (new_state == NM_ACTIVE_CONNECTION_STATE_ACTIVATED) {
        handle_activation_success(self);
    } else if (new_state == NM_ACTIVE_CONNECTION_STATE_DEACTIVATED) {
        const NMDeviceStateReason device_reason =
            self->device != NULL ? nm_device_get_state_reason(NM_DEVICE(self->device))
                                 : NM_DEVICE_STATE_REASON_NONE;
        const ReichwifiFailureKind kind = reichwifi_failure_from_state(
            nm_active_connection_get_state_reason(active), device_reason);
        const char *reason = reichwifi_failure_message(kind);
        const gboolean auth = reichwifi_failure_is_auth(kind);
        const gboolean retryable = self->pending_was_new &&
                                   reichwifi_security_needs_password(self->pending_security) &&
                                   auth;

        fail_pending_activation(self, reason, retryable, self->pending_was_new);
    }
}

static gboolean
on_activation_timeout(gpointer user_data)
{
    ReichwifiBackend *self = user_data;
    const gboolean was_new = self->pending_was_new;

    self->activation_timeout_id = 0;
    if (self->disposing || self->pending_active == NULL)
        return G_SOURCE_REMOVE;
    fail_pending_activation(self, reichwifi_failure_message(REICHWIFI_FAILURE_TIMEOUT),
                            FALSE, was_new);
    return G_SOURCE_REMOVE;
}

static void
begin_activation(ReichwifiBackend *self, GBytes *ssid, const char *name,
                 const char *uuid, ReichwifiSecurity security, gboolean was_new)
{
    clear_pending_fields(self);
    self->pending_ssid = ssid != NULL ? g_bytes_ref(ssid) : NULL;
    self->pending_name = g_strdup(name);
    self->pending_uuid = g_strdup(uuid);
    self->pending_security = security;
    self->pending_was_new = was_new;
    set_busy(self, RW_BUSY_ACTIVATE);
}

static void
on_activation_started(ReichwifiBackend *self, NMActiveConnection *active,
                      GError *error)
{
    if (self->disposing) {
        g_clear_object(&active);
        g_clear_error(&error);
        return;
    }

    if (error != NULL || active == NULL) {
        char *detail = reichwifi_error_describe(error);
        const gboolean was_new = self->pending_was_new;
        char *uuid = g_strdup(self->pending_uuid);
        char *name = g_strdup(self->pending_name != NULL ? self->pending_name : "network");

        g_clear_object(&active);
        clear_pending_fields(self);
        set_busy(self, RW_BUSY_NONE);
        if (was_new)
            discard_new_connection(self, uuid, NULL);
        emit_notice(self, REICHWIFI_NOTICE_ERROR, "Could not connect to \"%s\": %s",
                    name, detail);
        g_signal_emit(self, signals[SIGNAL_CONNECT_FAILED], 0, name, detail, FALSE);
        g_free(name);
        g_free(uuid);
        g_free(detail);
        g_clear_error(&error);
        schedule_changed(self);
        return;
    }

    self->pending_active = active;
    g_signal_connect(active, "state-changed",
                     G_CALLBACK(on_pending_state_changed), self);
    self->activation_timeout_id = g_timeout_add_seconds(60, on_activation_timeout, self);

    switch (nm_active_connection_get_state(active)) {
    case NM_ACTIVE_CONNECTION_STATE_ACTIVATED:
        handle_activation_success(self);
        break;
    case NM_ACTIVE_CONNECTION_STATE_DEACTIVATED:
        on_pending_state_changed(active, NM_ACTIVE_CONNECTION_STATE_DEACTIVATED,
                                 NM_ACTIVE_CONNECTION_STATE_DEACTIVATED, self);
        break;
    default:
        break;
    }
}

static void
on_add_activate_ready(GObject *source, GAsyncResult *result, gpointer user_data)
{
    ReichwifiBackend *self = user_data;
    GError *error = NULL;
    GVariant *out_result = NULL;
    NMActiveConnection *active = nm_client_add_and_activate_connection2_finish(
        NM_CLIENT(source), result, &out_result, &error);

    if (out_result != NULL)
        g_variant_unref(out_result);
    on_activation_started(self, active, error);
    g_object_unref(self);
}

static void
on_activate_ready(GObject *source, GAsyncResult *result, gpointer user_data)
{
    ReichwifiBackend *self = user_data;
    GError *error = NULL;
    NMActiveConnection *active = nm_client_activate_connection_finish(
        NM_CLIENT(source), result, &error);

    on_activation_started(self, active, error);
    g_object_unref(self);
}

gboolean
reichwifi_backend_scan(ReichwifiBackend *self)
{
    if (self->disposing)
        return FALSE;
    if (!ensure_device(self) || !ensure_radio_on(self))
        return FALSE;
    if (self->scanning || self->busy_op == RW_BUSY_ACTIVATE)
        return TRUE;

    self->scanning = TRUE;
    self->scan_announce = TRUE;
    self->scan_timer_id = g_timeout_add_seconds(8, on_scan_timeout, self);
    schedule_changed(self);
    nm_device_wifi_request_scan_async(self->device, self->cancellable,
                                      on_scan_ready, g_object_ref(self));
    return TRUE;
}

static void
on_radio_ready(GObject *source, GAsyncResult *result, gpointer user_data)
{
    ReichwifiBackend *self = user_data;
    GError *error = NULL;
    const gboolean ok = nm_client_dbus_set_property_finish(NM_CLIENT(source), result,
                                                           &error);

    if (!self->disposing) {
        set_busy(self, RW_BUSY_NONE);
        if (!ok) {
            char *detail = reichwifi_error_describe(error);
            emit_notice(self, REICHWIFI_NOTICE_ERROR, "Could not change Wi-Fi: %s", detail);
            g_free(detail);
        } else {
            emit_notice(self, REICHWIFI_NOTICE_SUCCESS,
                        self->pending_radio_enabled ? "Wi-Fi on." : "Wi-Fi off.");
        }
        schedule_changed(self);
    }
    g_clear_error(&error);
    g_object_unref(self);
}

void
reichwifi_backend_set_wifi_enabled(ReichwifiBackend *self, gboolean enabled)
{
    GVariant *value;

    if (self->disposing)
        return;
    if (self->client == NULL || !nm_client_get_nm_running(self->client)) {
        emit_notice(self, REICHWIFI_NOTICE_ERROR, "NetworkManager is not running.");
        return;
    }
    if (self->busy_op != RW_BUSY_NONE) {
        emit_notice(self, REICHWIFI_NOTICE_ERROR, "Another operation is in progress.");
        return;
    }
    if (nm_client_wireless_get_enabled(self->client) == enabled)
        return;
    if (enabled && !nm_client_wireless_hardware_get_enabled(self->client)) {
        emit_notice(self, REICHWIFI_NOTICE_ERROR, "Wi-Fi hardware is disabled.");
        return;
    }

    if (!enabled && self->scanning) {
        cancel_scan_timer(self);
        self->scanning = FALSE;
        self->scan_announce = FALSE;
    }
    self->pending_radio_enabled = enabled;
    set_busy(self, RW_BUSY_RADIO);
    value = g_variant_ref_sink(g_variant_new_boolean(enabled));
    nm_client_dbus_set_property(self->client, NM_DBUS_PATH, NM_DBUS_INTERFACE,
                                "WirelessEnabled", value, -1, self->cancellable,
                                on_radio_ready, g_object_ref(self));
    g_variant_unref(value);
}

gboolean
reichwifi_backend_connect_network(ReichwifiBackend *self,
                                  const ReichwifiNetwork *network,
                                  const char *password)
{
    NMConnection *connection;
    GVariant *options;
    const char *specific;
    char *uuid;

    if (self->disposing || network == NULL || network->ssid == NULL)
        return FALSE;
    if (!ensure_idle(self) || !ensure_radio_on(self))
        return FALSE;

    if (network->active) {
        emit_notice(self, REICHWIFI_NOTICE_INFO, "Already connected to \"%s\".",
                    network->name);
        return FALSE;
    }
    if (!reichwifi_security_supported_for_new(network->security)) {
        const char *label = reichwifi_security_label(network->security);
        if (network->security == REICHWIFI_SECURITY_ENTERPRISE)
            emit_notice(self, REICHWIFI_NOTICE_ERROR,
                        "\"%s\": 802.1X setup is not supported here.", network->name);
        else if (network->security == REICHWIFI_SECURITY_WEP)
            emit_notice(self, REICHWIFI_NOTICE_ERROR,
                        "\"%s\": WEP setup is not supported here.", network->name);
        else
            emit_notice(self, REICHWIFI_NOTICE_ERROR,
                        "\"%s\": %s setup is not supported here.", network->name, label);
        return FALSE;
    }
    if (!reichwifi_security_password_valid(network->security, password)) {
        emit_notice(self, REICHWIFI_NOTICE_ERROR,
                    "Password must be 8-63 characters or 64 hex digits.");
        return FALSE;
    }

    connection = reichwifi_connection_build(network->ssid, network->security,
                                            password, FALSE, TRUE);
    if (connection == NULL) {
        emit_notice(self, REICHWIFI_NOTICE_ERROR, "Could not prepare \"%s\".",
                    network->name);
        return FALSE;
    }

    specific = ap_specific_object(self->device, network->ssid);
    uuid = g_strdup(nm_connection_get_uuid(connection));
    begin_activation(self, network->ssid, network->name, uuid,
                     network->security, TRUE);
    g_free(uuid);

    options = empty_options();
    nm_client_add_and_activate_connection2(self->client, connection,
                                            NM_DEVICE(self->device), specific,
                                            options, self->cancellable,
                                            on_add_activate_ready,
                                            g_object_ref(self));
    g_variant_unref(options);
    g_object_unref(connection);
    return TRUE;
}

gboolean
reichwifi_backend_connect_hidden(ReichwifiBackend *self, const char *ssid,
                                 const char *password)
{
    GBytes *ssid_bytes;
    NMConnection *connection;
    GVariant *options;
    ReichwifiSecurity security;
    char *name;
    char *uuid;

    if (self->disposing)
        return FALSE;
    if (!ensure_idle(self) || !ensure_radio_on(self))
        return FALSE;

    if (ssid == NULL || *ssid == '\0') {
        emit_notice(self, REICHWIFI_NOTICE_ERROR, "SSID is required.");
        return FALSE;
    }
    if (!g_utf8_validate(ssid, -1, NULL) || strlen(ssid) > 32) {
        emit_notice(self, REICHWIFI_NOTICE_ERROR, "SSID must be 1-32 UTF-8 bytes.");
        return FALSE;
    }

    if (password != NULL && *password != '\0') {
        security = REICHWIFI_SECURITY_WPA2;
        if (!reichwifi_security_password_valid(security, password)) {
            emit_notice(self, REICHWIFI_NOTICE_ERROR,
                        "Password must be 8-63 characters or 64 hex digits.");
            return FALSE;
        }
    } else {
        security = REICHWIFI_SECURITY_OPEN;
        password = NULL;
    }

    ssid_bytes = g_bytes_new(ssid, strlen(ssid));
    connection = reichwifi_connection_build(ssid_bytes, security, password, TRUE, TRUE);
    if (connection == NULL) {
        emit_notice(self, REICHWIFI_NOTICE_ERROR, "Could not prepare hidden network.");
        g_bytes_unref(ssid_bytes);
        return FALSE;
    }

    name = reichwifi_ssid_to_text(ssid_bytes);
    uuid = g_strdup(nm_connection_get_uuid(connection));
    begin_activation(self, ssid_bytes, name, uuid, security, TRUE);
    g_free(name);
    g_free(uuid);

    options = empty_options();
    nm_client_add_and_activate_connection2(self->client, connection,
                                            NM_DEVICE(self->device), NULL,
                                            options, self->cancellable,
                                            on_add_activate_ready,
                                            g_object_ref(self));
    g_variant_unref(options);
    g_object_unref(connection);
    g_bytes_unref(ssid_bytes);
    return TRUE;
}

gboolean
reichwifi_backend_connect_profile(ReichwifiBackend *self, const char *uuid)
{
    NMRemoteConnection *remote;
    NMSettingWireless *sw;
    GBytes *ssid = NULL;
    char *name;
    const char *specific;

    if (self->disposing || uuid == NULL)
        return FALSE;
    if (!ensure_idle(self) || !ensure_radio_on(self))
        return FALSE;

    remote = nm_client_get_connection_by_uuid(self->client, uuid);
    if (remote == NULL) {
        emit_notice(self, REICHWIFI_NOTICE_ERROR, "Profile no longer exists.");
        return FALSE;
    }
    if (g_strcmp0(nm_connection_get_connection_type(NM_CONNECTION(remote)),
                  NM_SETTING_WIRELESS_SETTING_NAME) != 0) {
        emit_notice(self, REICHWIFI_NOTICE_ERROR, "Not a Wi-Fi profile.");
        return FALSE;
    }

    sw = nm_connection_get_setting_wireless(NM_CONNECTION(remote));
    if (sw != NULL)
        ssid = nm_setting_wireless_get_ssid(sw);
    name = connection_display_name(NM_CONNECTION(remote));
    specific = ap_specific_object(self->device, ssid);

    begin_activation(self, ssid, name, uuid, REICHWIFI_SECURITY_UNKNOWN, FALSE);
    g_free(name);

    nm_client_activate_connection_async(self->client, NM_CONNECTION(remote),
                                        NM_DEVICE(self->device), specific,
                                        self->cancellable, on_activate_ready,
                                        g_object_ref(self));
    return TRUE;
}

static void
on_disconnect_ready(GObject *source, GAsyncResult *result, gpointer user_data)
{
    ReichwifiBackend *self = user_data;
    GError *error = NULL;
    const gboolean ok = nm_device_disconnect_finish(NM_DEVICE(source), result, &error);

    if (!self->disposing) {
        set_busy(self, RW_BUSY_NONE);
        if (!ok) {
            char *detail = reichwifi_error_describe(error);
            emit_notice(self, REICHWIFI_NOTICE_ERROR, "Could not disconnect: %s", detail);
            g_free(detail);
        } else {
            emit_notice(self, REICHWIFI_NOTICE_SUCCESS, "Disconnected.");
        }
        schedule_changed(self);
    }
    g_clear_error(&error);
    g_object_unref(self);
}

gboolean
reichwifi_backend_disconnect(ReichwifiBackend *self)
{
    if (self->disposing)
        return FALSE;
    if (!ensure_idle(self))
        return FALSE;

    if (nm_device_get_state(NM_DEVICE(self->device)) != NM_DEVICE_STATE_ACTIVATED ||
        nm_device_get_active_connection(NM_DEVICE(self->device)) == NULL) {
        emit_notice(self, REICHWIFI_NOTICE_INFO, "Not connected.");
        return FALSE;
    }

    set_busy(self, RW_BUSY_DISCONNECT);
    nm_device_disconnect_async(NM_DEVICE(self->device), self->cancellable,
                               on_disconnect_ready, g_object_ref(self));
    return TRUE;
}

static void
profile_op_free(ProfileOp *op)
{
    if (op == NULL)
        return;
    g_clear_object(&op->self);
    g_clear_object(&op->connection);
    g_free(op->name);
    g_free(op);
}

static void
on_forget_ready(GObject *source, GAsyncResult *result, gpointer user_data)
{
    ProfileOp *op = user_data;
    ReichwifiBackend *self = op->self;
    GError *error = NULL;
    const gboolean ok = nm_remote_connection_delete_finish(NM_REMOTE_CONNECTION(source),
                                                           result, &error);

    if (!self->disposing) {
        set_busy(self, RW_BUSY_NONE);
        if (!ok) {
            char *detail = reichwifi_error_describe(error);
            emit_notice(self, REICHWIFI_NOTICE_ERROR, "Could not forget \"%s\": %s",
                        op->name, detail);
            g_free(detail);
        } else {
            emit_notice(self, REICHWIFI_NOTICE_SUCCESS, "Forgot \"%s\".", op->name);
        }
        schedule_changed(self);
    }
    g_clear_error(&error);
    profile_op_free(op);
}

gboolean
reichwifi_backend_forget_profile(ReichwifiBackend *self, const char *uuid)
{
    NMRemoteConnection *remote;
    ProfileOp *op;

    if (self->disposing || uuid == NULL)
        return FALSE;
    if (!ensure_idle(self))
        return FALSE;

    remote = nm_client_get_connection_by_uuid(self->client, uuid);
    if (remote == NULL) {
        emit_notice(self, REICHWIFI_NOTICE_ERROR, "Profile no longer exists.");
        return FALSE;
    }

    op = g_new0(ProfileOp, 1);
    op->self = g_object_ref(self);
    op->connection = g_object_ref(remote);
    op->name = connection_display_name(NM_CONNECTION(remote));

    set_busy(self, RW_BUSY_FORGET);
    nm_remote_connection_delete_async(remote, self->cancellable, on_forget_ready, op);
    return TRUE;
}

static void
on_autoconnect_ready(GObject *source, GAsyncResult *result, gpointer user_data)
{
    ProfileOp *op = user_data;
    ReichwifiBackend *self = op->self;
    GError *error = NULL;
    const gboolean ok = nm_remote_connection_commit_changes_finish(
        NM_REMOTE_CONNECTION(source), result, &error);

    if (!self->disposing) {
        set_busy(self, RW_BUSY_NONE);
        if (!ok) {
            char *detail = reichwifi_error_describe(error);
            emit_notice(self, REICHWIFI_NOTICE_ERROR, "Could not update \"%s\": %s",
                        op->name, detail);
            g_free(detail);
        } else {
            emit_notice(self, REICHWIFI_NOTICE_SUCCESS, "Auto-connect %s for \"%s\".",
                        op->enabled ? "enabled" : "disabled", op->name);
        }
        schedule_changed(self);
    }
    g_clear_error(&error);
    profile_op_free(op);
}

gboolean
reichwifi_backend_set_autoconnect(ReichwifiBackend *self, const char *uuid,
                                  gboolean enabled)
{
    NMRemoteConnection *remote;
    NMSettingConnection *s_con;
    ProfileOp *op;

    if (self->disposing || uuid == NULL)
        return FALSE;
    if (!ensure_idle(self))
        return FALSE;

    remote = nm_client_get_connection_by_uuid(self->client, uuid);
    if (remote == NULL) {
        emit_notice(self, REICHWIFI_NOTICE_ERROR, "Profile no longer exists.");
        return FALSE;
    }
    if (g_strcmp0(nm_connection_get_connection_type(NM_CONNECTION(remote)),
                  NM_SETTING_WIRELESS_SETTING_NAME) != 0) {
        emit_notice(self, REICHWIFI_NOTICE_ERROR, "Not a Wi-Fi profile.");
        return FALSE;
    }

    s_con = nm_connection_get_setting_connection(NM_CONNECTION(remote));
    if (s_con == NULL) {
        emit_notice(self, REICHWIFI_NOTICE_ERROR, "Profile is missing its connection settings.");
        return FALSE;
    }

    op = g_new0(ProfileOp, 1);
    op->self = g_object_ref(self);
    op->connection = g_object_ref(remote);
    op->name = connection_display_name(NM_CONNECTION(remote));
    op->enabled = enabled;

    /* libnm's update2-based helper triggers a GLib critical in 1.58; the
     * commit path persists the same change without touching stored secrets. */
    g_object_set(s_con, NM_SETTING_CONNECTION_AUTOCONNECT, enabled, NULL);
    set_busy(self, RW_BUSY_AUTOCONNECT);
    nm_remote_connection_commit_changes_async(remote, TRUE, self->cancellable,
                                              on_autoconnect_ready, op);
    return TRUE;
}

ReichwifiSnapshot *
reichwifi_backend_snapshot(ReichwifiBackend *self)
{
    const ReichwifiLiveState live = {
        .scanning = self->scanning,
        .busy = self->busy_op != RW_BUSY_NONE,
        .pending_name = self->pending_name,
        .pending_uuid = self->pending_uuid,
        .client_error = self->client_error,
    };

    return reichwifi_snapshot_capture(self->client, self->device, &live);
}

static void
reichwifi_backend_dispose(GObject *object)
{
    ReichwifiBackend *self = REICHWIFI_BACKEND(object);

    self->disposing = TRUE;
    if (self->cancellable != NULL)
        g_cancellable_cancel(self->cancellable);
    if (self->changed_id != 0) {
        g_source_remove(self->changed_id);
        self->changed_id = 0;
    }
    cancel_scan_timer(self);
    clear_pending_fields(self);
    if (self->device != NULL) {
        g_signal_handlers_disconnect_by_data(self->device, self);
        g_clear_object(&self->device);
    }
    if (self->client != NULL) {
        g_signal_handlers_disconnect_by_data(self->client, self);
        g_clear_object(&self->client);
    }
    g_clear_object(&self->cancellable);
    G_OBJECT_CLASS(reichwifi_backend_parent_class)->dispose(object);
}

static void
reichwifi_backend_finalize(GObject *object)
{
    ReichwifiBackend *self = REICHWIFI_BACKEND(object);

    g_clear_pointer(&self->client_error, g_free);
    G_OBJECT_CLASS(reichwifi_backend_parent_class)->finalize(object);
}

static void
reichwifi_backend_class_init(ReichwifiBackendClass *klass)
{
    GObjectClass *object_class = G_OBJECT_CLASS(klass);

    object_class->dispose = reichwifi_backend_dispose;
    object_class->finalize = reichwifi_backend_finalize;

    signals[SIGNAL_CHANGED] = g_signal_new(
        "changed", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
        NULL, NULL, NULL, G_TYPE_NONE, 0);
    signals[SIGNAL_BUSY_CHANGED] = g_signal_new(
        "busy-changed", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
        NULL, NULL, NULL, G_TYPE_NONE, 0);
    signals[SIGNAL_NOTICE] = g_signal_new(
        "notice", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
        NULL, NULL, NULL, G_TYPE_NONE, 2, G_TYPE_INT, G_TYPE_STRING);
    signals[SIGNAL_CONNECT_FAILED] = g_signal_new(
        "connect-failed", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
        NULL, NULL, NULL, G_TYPE_NONE, 3, G_TYPE_STRING, G_TYPE_STRING,
        G_TYPE_BOOLEAN);
}

static void
reichwifi_backend_init(ReichwifiBackend *self)
{
    self->cancellable = g_cancellable_new();
    nm_client_new_async(self->cancellable, on_client_ready, g_object_ref(self));
}

ReichwifiBackend *
reichwifi_backend_new(void)
{
    return g_object_new(REICHWIFI_TYPE_BACKEND, NULL);
}
