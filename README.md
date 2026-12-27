# ReichWiFi

A native Xfce 4.20 Wi-Fi panel plugin and hacker-style network browser for NetworkManager, written in C with GTK3, libxfce4panel and libnm.

ReichWiFi replaces the stock Wavelan signal display with a complete wireless control surface: browse and filter nearby networks, connect with an in-popup password prompt, manage saved profiles, toggle the radio, rescan and join hidden networks without leaving the panel. The same browser is also available as a standalone GTK application (`reichwifi-browser`) from the applications menu.

![ReichWiFi panel popup](docs/screenshots/panel-popup.png)

## Highlights

- **Panel tray icon**: custom SVG states for connected signal levels (0-4 arcs), disconnected, scanning/connecting, radio off, hardware off and unavailable. Hovering shows the active SSID, IPv4 address and signal percentage.
- **Anchored network browser**: left click opens a keyboard-focusable popup beneath the panel; right click opens the native Xfce plugin menu with `Open Wi-Fi Browser`, `Turn Wi-Fi Off/On`, `Rescan`, `About` and the standard `Move` / `Remove` / `Panel` entries.
- **Networks tab**: connection card (SSID, IPv4, signal, security, disconnect), live network list with signal bars, channel, rate, `SAVED` / `CONNECTED` tags, `CONNECT` / `DISCONNECT` actions and an instant filter.
- **Profiles tab**: saved Wi-Fi connections with `AUTO: ON/OFF` toggle, connect/disconnect and guarded `FORGET`.
- **Connection flows**: open, OWE, WPA/WPA2-PSK, WPA3-SAE and WPA2/WPA3 transition networks; saved profiles of any security type can be activated, disconnected, forgotten and auto-connect toggled. Hidden networks (open or WPA2-PSK) can be joined from the `HIDDEN` prompt.
- **Safe failure handling**: every NetworkManager call is asynchronous and serialized. A newly created profile that fails authentication is deleted automatically, with the password prompt reopened and a concise error shown. Invalid passphrases are rejected before touching NetworkManager.
- **Hacker UI, no filler**: dark grid backdrop, monospace typography, neon cyan/green/amber accents, bracketed status tags and only functional copy. All transient forms are overlays inside the browser, so they behave identically in the X11 panel popup and in the standalone window.
- **C only**: no Python, no shelling out to `nmcli`, no daemon of its own. NetworkManager remains the source of truth for profiles and secrets.

## Screenshots

| Password prompt | Saved profiles |
| --- | --- |
| ![Password prompt](docs/screenshots/password-prompt.png) | ![Profiles tab](docs/screenshots/profiles.png) |
| **Hidden network** | **Forget confirmation** |
| ![Hidden network prompt](docs/screenshots/hidden-network.png) | ![Forget confirmation](docs/screenshots/forget-confirm.png) |

Standalone browser window (`reichwifi-browser`):

![Standalone ReichWiFi browser](docs/screenshots/standalone.png)

## Requirements

Runtime (Arch package names):

- `gtk3`, `glib2`, `libnm`
- `xfce4-panel` (provides libxfce4panel 2.0 and libxfce4util for Xfce 4.20)
- `NetworkManager`
- `hicolor-icon-theme`

Build: `base-devel`, `pkgconf`.

## Build and test

```sh
make            # builds libreichwifi.so and reichwifi-browser (C11, -Wall -Wextra -Werror)
make test       # model, connection-builder and error-mapping unit tests
make test-asan  # same tests under AddressSanitizer + UndefinedBehaviorSanitizer
```

Install system-wide and restart the panel:

```sh
sudo make install
xfce4-panel -r
```

`make install` supports `PREFIX` (default `/usr`) and `DESTDIR`:

- `$(PREFIX)/lib/xfce4/panel/plugins/libreichwifi.so`
- `$(PREFIX)/share/xfce4/panel/plugins/reichwifi.desktop`
- `$(PREFIX)/bin/reichwifi-browser`
- `$(PREFIX)/share/applications/reichwifi.desktop`
- `$(PREFIX)/share/icons/hicolor/scalable/apps/reichwifi*.svg`
- `$(PREFIX)/share/doc/reichwifi/{README.md,CHANGELOG.md,LICENSE}`

Add the plugin to a panel from **Panel → Panel Preferences → Items → Add → ReichWiFi**, or while the panel is running:

```sh
xfce4-panel --add=reichwifi
```

To build an Arch package, create the release tag first (see [Release](#release)) and run:

```sh
./scripts/package.sh
cd dist && makepkg -si
```

## Usage

- **Left click** the panel icon: open or close the Wi-Fi browser.
- **Right click** the panel icon: native plugin menu (`Open Wi-Fi Browser`, `Turn Wi-Fi Off/On`, `Rescan`, `About`, `Move`, `Remove`, `Panel`).
- **Type immediately** after opening the browser: focus starts in the filter field and narrows both `NETWORKS` and `PROFILES`.
- **Click `CONNECT`** on a new secured network: enter the passphrase in the overlay prompt. `SHOW` reveals it; `Enter` submits; `Esc` cancels.
- **Click `CONNECT`** on a `SAVED` network: ReichWiFi activates the saved profile without asking for the passphrase again.
- **Profiles tab**: toggle `AUTO: ON/OFF`, connect/disconnect, or `FORGET` (confirmation overlay). Forgetting the active profile disconnects it.
- **`HIDDEN`**: enter the SSID and optional passphrase. Empty password joins an open hidden network; a non-empty password creates a WPA2-PSK connection.
- **`WIFI: ON/OFF`** or the panel menu item toggles the radio. Turning it off clears the network list; turning it back on lets NetworkManager auto-connect saved profiles.

### Keyboard

| Key | Action |
| --- | --- |
| `Ctrl+F` | Focus the filter field |
| `Esc` | Cancel the open prompt; otherwise clear the filter; otherwise close the popup/window |
| `Ctrl+R` / `F5` | Rescan |
| `Enter` | Submit the active prompt |
| `Tab` / `Shift+Tab` | Move between controls |

### Panel icon states

| Icon | Meaning |
| --- | --- |
| Cyan arcs + green dot, 0-4 arcs | Connected; number of active arcs follows signal strength |
| Cyan arcs + amber dot | Scanning or connecting |
| Dim arcs + amber dot | Disconnected |
| Dim arcs + red slash | Wi-Fi radio or hardware disabled |
| Dim arcs + red cross | No adapter or NetworkManager unavailable |

All icons live in `assets/icons/` and are installed into the hicolor theme.

## Supported operations and limits

Supported for new connections from the UI:

- Open networks
- OWE (Enhanced Open)
- WPA-PSK, WPA2-PSK, WPA2/WPA3 transition (`wpa-psk`)
- WPA3-SAE
- Hidden open networks and hidden WPA2-PSK networks

Saved profiles of any type (including WEP and 802.1X Enterprise) can be activated, disconnected, forgotten and have auto-connect toggled from the `PROFILES` tab.

Not supported in 0.1.0:

- Creating new WEP or 802.1X Enterprise profiles (use `nm-connection-editor` once, then manage the saved profile here)
- WPS push-button/PIN enrollment
- VPN, WWAN/mobile broadband, hotspot/sharing, MAC randomization controls
- Multiple Wi-Fi adapters (the first Wi-Fi device reported by NetworkManager is used)

If a saved profile's stored secret is missing or no longer valid, delete the profile with `FORGET` and connect again from `NETWORKS` to enter a new passphrase.

## Architecture

ReichWiFi is split by responsibility. Pure logic and the libnm backend live in a PIC static core library (`build/libreichwifi-core.a`) linked into both the Xfce plugin module and the standalone browser.

| Module | Responsibility |
| --- | --- |
| `src/wifi-security.[ch]` | Access-point security classification, labels, key-management choice, passphrase validation |
| `src/wifi-model.[ch]` | Network/profile data types, UTF-8/control/bidi-safe text sanitization, SSID matching, dedupe and sorting, filter matching, band/channel/rate formatting |
| `src/wifi-connection.[ch]` | Builds and verifies `NMConnection` profiles for new Wi-Fi connections |
| `src/wifi-errors.[ch]` | Maps device/active-connection state and `GError` values to concise user messages |
| `src/wifi-snapshot.[ch]` | Captures an immutable read-model snapshot (status, networks, profiles, IP, pending state) from libnm |
| `src/wifi-backend.[ch]` | `ReichwifiBackend` GObject: client/device discovery, debounced change signals, scan, radio, connect new/saved/hidden, disconnect, forget, auto-connect, serialized async operations and failed-profile rollback |
| `src/wifi-theme.[ch]` | Scoped CSS (`rw-*` classes), palette constants and widget helpers |
| `src/wifi-widgets.[ch]` | Cairo-drawn grid/glow backdrop and signal bars |
| `src/wifi-prompt.[ch]` | In-browser overlay forms: password, hidden network, forget confirmation, validation and focus handling |
| `src/wifi-networks-view.[ch]` | Scrollable network rows; emits `connect-requested` / `disconnect-requested` |
| `src/wifi-profiles-view.[ch]` | Scrollable profile rows; emits connect, disconnect, forget and auto-connect intents |
| `src/wifi-browser.[ch]` | Browser shell and orchestrator: header, status card, toolbar, tabs, filter, feedback line, prompts, retries, key handling |
| `src/wifi-plugin.c` | Xfce panel module: reactive icon/tooltip, popup lifecycle, native plugin menu |
| `src/reichwifi-app.c` | Standalone `GtkApplication` window and CLI (`--help`, `--version`) |
| `tests/` | Unit tests for model/security, connection building and error mapping |

Data flow:

```text
libnm (NMClient / NMDeviceWifi / NMSettingsConnection)
        │  signals + async results
        ▼
ReichwifiBackend ──snapshot──▶ ReichwifiSnapshot
        │  changed / busy-changed / notice / connect-failed
        ▼
ReichwifiBrowser ──render──▶ Networks view / Profiles view
        ▲                         │
        └──── intent signals ◀────┘
        │
        └── prompts (password / hidden / forget) ──▶ backend operations
```

The backdrop is painted by the browser's own draw handler and the UI root is the overlay's main child, so the popup's natural height is measured from real content. This keeps the popup compact in X11 (no default size needed).

### Notes

- Secrets are passed straight to NetworkManager inside `NMConnection` objects; they are never written to logs, caches or config files by ReichWiFi.
- SSIDs are untrusted input: control, format/bidi and invalid UTF-8 bytes are sanitized before display, while the raw bytes are preserved for NetworkManager matching.
- Auto-connect changes use `nm_remote_connection_commit_changes_async()` after updating the connection's `autoconnect` property. libnm 1.58's `update2` path produced a GLib critical in the GDBus reply handler during live testing; the commit path persists the change while preserving stored secrets.

## Testing

Automated tests cover security classification across WPA/WPA2/WPA3/OWE/WEP/802.1X combinations, passphrase validation, SSID sanitization, AP dedupe and sort order, profile sorting, filter matching, `NMConnection` verification for every supported mode, and error/state mapping.

Live verification performed on Arch Linux with Xfce 4.20.9 and NetworkManager 1.58.1:

- Plugin loaded by the panel wrapper; custom icons, anchors and popup sizing verified on X11
- Scan updates the list; filter and keyboard shortcuts verified
- Disconnect and reconnect through the popup with icon/tooltip state changes
- Wrong-password activation fails with `Authentication failed.` and leaves no profile behind
- Correct-password `AddAndActivateConnection2` creates and activates a new profile
- Radio off/on from the right-click menu disables and restores connectivity
- Auto-connect toggle off/on from the Profiles tab persists while preserving the stored PSK
- Password, hidden-network and forget prompts validated visually and via keyboard

## Troubleshooting

- **Plugin missing from panel**: confirm `libreichwifi.so` is in `/usr/lib/xfce4/panel/plugins/` and `reichwifi.desktop` is in `/usr/share/xfce4/panel/plugins/`, then restart the panel with `xfce4-panel -r`.
- **Plugin reports a loading failure**: the panel loaded a configuration entry for `reichwifi` before the files were installed. Install first, then use **Remove** or restore your panel config and add the item again with `xfce4-panel --add=reichwifi`.
- **No networks listed**: check `nmcli radio wifi` and `nmcli device status`; the card in the popup reports radio, adapter and NetworkManager errors directly.
- **Permission denied**: ReichWiFi relies on NetworkManager's polkit policy. The default desktop session permissions allow Wi-Fi scan, connection control and settings changes for the active local user.

## Release

The repository follows semantic versioning: PATCH for fixes, MINOR for new user-visible capabilities, MAJOR for breaking changes. Releases are tagged `vX.Y.Z`; `./scripts/package.sh` stages an Arch source tarball and `PKGBUILD` under `dist/` from that tag.

## License

MIT. See [LICENSE](LICENSE).
