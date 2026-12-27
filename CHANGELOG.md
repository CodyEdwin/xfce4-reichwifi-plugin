# Changelog

All notable changes to ReichWiFi are documented in this file. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and [Semantic Versioning](https://semver.org/).

## [0.1.0] - 2026-12-27

Initial release: native Xfce 4.20 Wi-Fi panel plugin and hacker-style network browser.

### Added

- **Xfce panel plugin** (`libreichwifi.so`): reactive Wi-Fi icon with signal-level variants and dedicated disabled, disconnected, scanning and offline states; state-aware tooltip; left-click anchored popup; native plugin menu with `Open Wi-Fi Browser`, `Turn Wi-Fi Off/On`, `Rescan`, `About` and the standard panel actions.
- **Network browser** shared by the popup and the standalone `reichwifi-browser` GtkApplication: connection status card, `NETWORKS` and `PROFILES` tabs, instant filter, feedback line, empty/error states and keyboard shortcuts.
- **Network management**: scan, radio toggle, connect to Open/OWE/WPA/WPA2/WPA3-Personal and WPA2/WPA3 transition networks, connect saved profiles, disconnect, forget saved profiles with confirmation, toggle auto-connect, connect open or WPA2-PSK hidden networks.
- **In-browser overlay prompts** for passwords (with show/hide and validation), hidden networks and forget confirmation; retry after authentication failure with the previous SSID preserved for hidden networks.
- **Async libnm backend** (`ReichwifiBackend`): debounced change notifications, serialized mutating operations, activation timeout, friendly error and device-state mapping, automatic deletion of newly created profiles when activation fails.
- **Hacker-style UI**: scoped CSS theme, Cairo-drawn grid/glow backdrop and signal bars, custom SVG panel/app icons, dark monospace tooltips.
- **Robust input handling**: SSID sanitization for control, bidi and invalid UTF-8 characters; raw SSID bytes preserved for NetworkManager.
- **Build, packaging and docs**: C11 `-Wall -Wextra -Werror` build, PIC static core shared by plugin and app, unit tests with ASan/UBSan variants, `make install`/`uninstall`, `PKGBUILD`, `scripts/package.sh`, README and screenshots.

### Verified

- 211 unit-test checks pass normally and under AddressSanitizer + UndefinedBehaviorSanitizer.
- Live verification on Xfce 4.20.9 + NetworkManager 1.58.1: panel loading, popup anchoring, scanning, filtering, disconnect/reconnect, radio off/on, auto-connect toggle, password and hidden-network prompts, forget confirmation, wrong-password rollback and successful new-profile activation.
- Installing the plugin replaces the stock Wavelan plugin in the top panel; a backup of the original panel configuration is kept on the development machine.

### Notes

- Auto-connect is persisted with `nm_remote_connection_commit_changes_async()` instead of `nm_remote_connection_update2()`; libnm 1.58 emitted a GLib critical inside the GDBus reply handler on the update2 path while the commit path preserves the stored PSK.
- New WEP and 802.1X Enterprise profiles are not created by the UI; saved profiles of those types remain manageable from the Profiles tab.
- The plugin uses the first Wi-Fi device reported by NetworkManager. VPN, WWAN, hotspot/sharing and multiple adapters are out of scope for 0.1.0.
