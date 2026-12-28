# Changelog

## [0.22.2] - 2026-12-26

### Changed

- morfUpdate vendored 0.12.0: the "new version" window is now in French, with a "Download for my system" button.

## [0.22.1] - 2026-12-25

### Fixed

- morfBeacon 0.9.1: a service moved to another port returns to its preferred port once it is free.

## [0.22.0] - 2026-12-24

### Added

- Camera thumbnails in the command panel of the "Connected objects" tab, with the last motion,
  the 24 h count and the battery level.

## [0.21.1] - 2026-12-24

### Fixed

- When morfIoT stops answering, even with no other announcement to mark it silent, the command
  panels disappear and the "Connected objects" tab is greyed out. The tab stays selectable and
  says it needs a morfIoT on the network.

## [0.21.0] - 2026-12-24

### Added

- Device control inside LanAtlas, through the morfIoT API: a "Connected objects" tab listing what
  morfIoT publishes, and a command panel beside the device record in the Inventory and History tabs
  (devices with a known address, and the Hue bridge for its lights). Both appear only when a
  morfIoT is announced.

## [0.20.0] - 2026-12-24

### Removed

- **Device control moved to morfIoT.** The "Piloter" panel, the Tuya control client and the
  local key settings tab are gone. Stored keys stay in `settings.ini`, where morfIoT can import
  them. The passive Tuya discovery stays.

### Added

- When a morfIoT service is heard (`iot_control`), the devices it knows get their name and room on
  the map, and a button opens its administration page. LanAtlas works the same without it.
- morfBeacon vendored 0.9.0.

## [0.19.3] - 2026-12-07

### Changed

- Vendored morfUpdate copy resynchronised (0.11.1) so that `morf doctor` is green again.

## [0.19.2] - 2026-12-07

### Call for testers

Only the Livebox and TP-Link Deco adapters have run on real hardware. The Freebox, Bbox, SFR Box, AVM FRITZ!Box, Netgear / Orbi, Linksys Velop and ASUS / AiMesh adapters were written from vendor documentation and public client libraries and checked against local fake servers only. If you own one of these boxes and are willing to try this release, run the **Test** button and a scan, then open an issue with the bilingual form **Retour d'essai sur une box / Box test report**: box model, firmware version and the adapter lines of the Journal tab (see `docs/tests-adaptateurs.md`). A failed test is as useful as a successful one: firmware differences are what a fake server cannot show. No password ever appears in the journal. A box or repeater that LanAtlas does not know yet can be proposed with the form **Proposer une box ou un répéteur / Suggest a box or repeater**.

### Fixed

- A router reached behind an operator box (ASUS, Netgear, FRITZ!...) no longer takes the IP of that box: the Device address is the IP actually reached, and the detected gateway is only a fallback for host names.
- Netgear, Velop and ASUS no longer try to log in on client devices of the same vendor (laptops, phones with a matching OUI).
- Linux packaging: the `<build>/app` output folder is now Windows-only (as in the rest of the parc), so `package-deb.sh` finds `build/LanAtlas` again and the amd64 / arm64 package jobs no longer fail with "binaire introuvable".
- Bbox: logout is now sent when the host list is empty.
- Help dialog: a missing resource no longer reads an unopened file.

### Changed

- Shared helpers for the seven recent adapters (`AdapterCommon.h`: candidate hosts, default user, box device, summary), `HttpResult::header()` and `Device::attachTo()`; the adapter classes build their fields and `applies()` from small helpers; fingerprint probes run from a table.
- Removed `config/lanatlas.example.json`: nothing read it, settings live in the application.
- Issue forms and the issue-form contact link are bilingual (French / English).
- CI workflows regenerated: `ci.yml` and `packages.yml` run on a push to any branch and on a `v*` tag whose commit has no successful run yet; releases download the packages from that run and never build them locally.
- Code comments rewritten in the imperative (no "on") across the sources.

## [0.19.1] - 2026-12-07

### Added

- Issue form "Retour d'essai sur une box" (label `test-box`) to collect feedback from real hardware tests.
- Issue form to propose a new box or repeater (label `nouveau-materiel`).

### Changed

- The four generic issue templates are rewritten as French issue forms (bug, feature request, question, documentation) asking for the LanAtlas version, the system and the Journal lines.
- Blank issues are disabled; a contact link points to morfredus.fr.
- `docs/tests-adaptateurs.md` names the new form.

## [0.19.0] - 2026-12-07

### Added

- Built-in help (Help > LanAtlas help, F1): a window with a table of contents and screenshots covering the first run, the main window, scans, the map, the inventory, the history, the settings tabs, the supported boxes and troubleshooting.
- `LanAtlas --capture-help <folder>` regenerates the help screenshots from fictional data and isolated settings (run it with `QT_QPA_PLATFORM=offscreen`).
- `docs/tests-adaptateurs.md`: how to test an adapter on a real box and what to report.

### Verified

- Run on Windows 11 Home with success: discovery of the box and the repeaters (Livebox and Deco), clean install with the setup wizard opening on its own, settings kept after a restart.

### Call for testers

Only the Livebox and TP-Link Deco adapters have run on real hardware. The Freebox, Bbox, SFR Box, AVM FRITZ!Box, Netgear / Orbi, Linksys Velop and ASUS / AiMesh adapters were written from vendor documentation and public client libraries and checked against local fake servers only. If you own one of these boxes and are willing to try this release, please run the **Test** button and a scan, then report the box model, the firmware version and the adapter lines of the Journal tab (see `docs/tests-adaptateurs.md`). A failed test is as useful as a successful one: firmware differences are what a fake server cannot show. No password ever appears in the journal.

### Changed

- README (English and French): "Help us test" section, supported families updated, menu names corrected (Tools > Setup wizard).

## [0.18.0] - 2026-12-07

### Added

- ASUS / AiMesh adapter (stock firmware and Asuswrt-Merlin): `login.cgi` with the base64 credentials and the `asus_token` cookie, AiMesh nodes from `get_cfg_clientlist()` with their upstream node, clients per node and link type from `get_allclientlist()`, names and vendors from `get_clientlist()`. One login attempt per scan (failures lock the router), explicit messages for the lock delay, captcha and forced password change.
- Detection without credentials through the login page (`/Main_Login.asp`).
- Unit tests for the login response, the nodes, the clients per node and the client details.

## [0.17.0] - 2026-12-07

### Added

- Linksys Velop adapter (JNAP over HTTP): public `GetDeviceInfo` probe, `GetDevices3` with the nodes (Master = box), the devices and their parent node, WAN address. A single login attempt only, since a refused password triggers a lockout delay on the router; the message reports the remaining attempts.
- Unit tests for the JNAP response, the node/device mapping and the parent link.

## [0.16.0] - 2026-12-07

### Added

- Netgear / Orbi adapter (SOAP on `/soap/server_sa/`): login v2 (SOAPLogin, session cookie) then v1 (Authenticate), port probing 5000, 80, 443, 5555, router model and firmware, Orbi satellites, clients with their real access point (`ConnAPMAC`), `GetAttachDevice` fallback. An Orbi behind an operator box is found through its OUI vendor or an IP typed in the settings.
- Detection without credentials: probe of the SOAP endpoint, added to the gateway fingerprint.
- Unit tests for the response codes, `GetAttachDevice2`, satellites and the old `GetAttachDevice` string.

## [0.15.0] - 2026-12-07

### Added

- AVM FRITZ!Box adapter (TR-064 over HTTP on port 49000): hand-written HTTP Digest authentication (MD5, `qop=auth`, nonce reuse), model and firmware from `DeviceInfo`, WAN address, host list from `X_AVM-DE_GetHostListPath` with a `GetGenericHostEntry` fallback. Detection without credentials through the public `/tr64desc.xml`. Messages for a refused login and for the TR-064 option left disabled.
- Unit tests for the Digest header (RFC 2617 vector), the SOAP flattening and the host list parsing.

## [0.14.2] - 2026-12-07

### Changed

- The `qoffscreen` Qt plugin is copied to `<build>/app/platforms` at build time so offscreen tests run without a modal "no platform plugin" dialog.

## [0.14.1] - 2026-12-07

### Changed

- Local builds put the executable, its DLLs and the unit test in `<build>/app` (same layout as Ant Renamer Qt). `package-win.ps1` and the CI workflows read from there.

## [0.14.0] - 2026-12-07

### Added

- SFR Box adapter: XML API with the `auth.getToken` / `auth.checkToken` HMAC-SHA256 handshake (default user `admin`), box model, firmware and WAN address, Wi-Fi clients from `wlan.getClientList`, full host list from `lan.getHostsList` when the box answers it. Detection without credentials through the public `system.getInfo` envelope.
- General settings tab: scan at startup, update check at startup, web lookups, morfBeacon announcement.
- Automatic rescan with a user-chosen period (1 to 1440 minutes), set in Settings > Scan and toggled from the Scan menu.
- Quit button (door and arrow icon) at the top right of the toolbar, and File > Quit (Ctrl+Q).
- `TODO.md`: user help with screenshots, to write once the features settle.

### Changed

- The setup wizard now opens on its own at the first launch, before any scan.
- Scan buttons are real buttons in the toolbar (primary green for Scan and Rescan).
- Menus follow the usual layout: File (exports, Quit), Scan, Tools (Settings, Setup wizard), Help.
- Fix: the SFR user defaulted to an empty string when none was set.

## [0.13.0] - 2026-12-07

### Added

- Bbox (Bouygues Telecom) adapter: login by form (`/api/v1/login`) with the `BBOX_ID` session cookie, hosts from `/api/v1/hosts` (MAC, IPv4, link type, Wi-Fi band and signal, activity), box model and firmware from `/api/v1/device`, best-effort WAN address, plain HTTP (the Bbox TLS fails with recent OpenSSL). The gateway IP is tried before `mabbox.bytel.fr`. Messages for a refused password and for too many attempts.
- Bbox detection without credentials: probe of the `/api/v1` error envelope, added to the gateway fingerprint (the web UI and the API require a login since firmware 23.7.8).
- Unit tests for the Bbox host parsing (array envelope, integer booleans, band read from "WiFi 5").

### Changed

- The settings dialog is now tabbed (Boxes and repeaters, Scan, Tuya control), wider, and the adapter sections sit in a scroll area. The setup wizard is wider too.
- Theme: labels are transparent inside group boxes (no more grey patches) and group box titles get room above the frame instead of being cut by the border.
- Adapter panels: Authorise, Test and the result message share one row.

### Fixed

- The page-title regular expression in the gateway fingerprint had an invalid C++ escape sequence (compiler warning), so the title never matched.

### Notes

- Validated against a local mock of the Bbox API only; not yet tried on a real Bbox.

## [0.12.0] - 2026-12-07

### Added

- Freebox (Free) adapter: authorisation by pressing the box arrow (no password), session through the documented HMAC-SHA1 challenge, hosts from `lan/browser/pub` (MAC, IPv4, Wi-Fi band, SSID, signal, last activity), the box model and WAN address, and Free repeaters (undocumented `repeater` endpoint, best effort) with hosts attached to the repeater that carries them. The API version is read from `/api_version`, never hard-coded. Clear messages for revoked token, pending authorisation, missing permission and external address.
- Interactive authorisation in the adapter interface (`canAuthorize` / `authorize`) and an "Authorise on the box" button in the adapter panel (settings and wizard), run in a worker thread with live instructions.
- Freebox detection through a `/api_version` probe added to the gateway fingerprint.
- Unit tests for the Freebox password (HMAC-SHA1 reference vector), the API prefix and host parsing (object and array `l2ident`, MAC from the host id).

### Changed

- The status line no longer says "Livebox / Deco": it reads "Box / Mesh".

### Notes

- Validated against a local mock of the Freebox API only; not yet tried on a real Freebox.

## [0.11.0] - 2026-12-07

### Added

- First-run setup wizard (Edit > Setup wizard to reopen it): detects the gateway, shows the hardware families recognised on the network first and the others under a checkbox, asks for their credentials and lets each be verified before saving. It opens by itself only when it has never been handled and no password is stored (migrated users are not disturbed).
- "Test" button on every adapter section (settings dialog and wizard): queries the adapter with the typed credentials on a throwaway inventory, in a worker thread, and shows the reason when it fails. No scan needed.
- `AdapterPanel` widget shared by the wizard and the settings dialog, built from the fields each adapter declares.

### Fixed

- The gateway fingerprint now reads the page `<meta>` tags (description, author, generator) as well as the title: the Livebox login page has an empty `<title>` filled by JavaScript, so it was not recognised.

## [0.10.0] - 2026-12-07

### Added

- `GatewayAdapter` interface and registry (`src/adapters/GatewayAdapter.*`): one adapter per hardware family declares its credential fields, whether it is present on the network, and its query. Livebox and Deco are migrated onto it. Adding a brand no longer touches the orchestrator, the settings structure or the settings dialog.
- Gateway fingerprint (hostname, vendor, model, HTTP page title and `Server` header) built before querying any adapter; an unknown fingerprint is written to the scan log so a new brand can be added from a real report.
- Brand detection for Bouygues (Bbox) and SFR boxes next to Free and Orange.
- `docs/adaptateurs-box.md`: research on the local APIs of Livebox, Freebox, Bbox, SFR Box, Deco, FRITZ!, Orbi and AiMesh, with the pitfalls found on forums and a confidence level for each point.

### Changed

- The default gateway now comes from the system route table (Windows `GetAdaptersAddresses`, Linux `/proc/net/route`) instead of "first address of the subnet", and the interface that carries the default route is preferred over virtual adapters.
- Settings: credentials are stored per adapter id under `adapters/<id>/<key>`; the old `livebox/*` and `deco/*` keys are migrated on first load and removed on the next save. The former default box address `192.168.1.1` is dropped during migration (the detected gateway is used).
- The settings dialog builds one section per adapter from the declared fields.
- A Sagemcom MAC alone is no longer labelled Orange (Sagemcom also builds Bouygues and SFR boxes).
- Only adapters whose family is present, or that already have a password, are queried during a scan.

## [0.9.2] - 2026-11-29

### Changed

- Vendored morfUpdate resynchronised to 0.11.0 (version file only; no behaviour change).

## [0.9.1] - 2026-11-26

### Fixed

- Vendored morfUpdate resynchronised to 0.10.1 (version file only; no behaviour change).

## [0.9.0] - 2026-11-26

### Added

- GitHub Actions CI (`.github/workflows/ci.yml`): build and `ctest` on Ubuntu 24.04 (Qt 6.4), Linux arm64 and Windows (MSYS2 UCRT64) for every pull request and push to `main`/`dev`. `packages.yml` builds the `.deb` amd64, the `.deb` arm64 and the Windows packages as workflow artifacts on every push to `main`; `package-all.py` (morfTools) takes them for the released commit and builds locally only what is missing. Each target declares its artifact in `morfproject.json` (`package.ci`). Workflows are generated by morfTools `scripts/gen-ci-workflows.py`.

### Changed

- Vendored morfUpdate resynchronised to 0.10.0 (version file only; no behaviour change).

## [0.8.2] - 2026-11-18

### Fixed

- Windows build: the DLLs deployed next to the executable now always match the compiler in use. `deploy-mingw.sh` receives the compiler's `bin` folder and replaces any DLL already present that exists there and differs; `windeployqt` runs with `--force`. Both used to keep a DLL whose timestamp was newer, so a build folder compiled with one MSYS2 environment and then another kept the runtime DLLs of the first (a `libstdc++-6.dll` from `ucrt64` next to an executable built with `mingw64`: "entry point not found" at start).

## [0.8.1] - 2026-11-17

### Changed

- Vendored morfDeploy resynchronised to 0.22.0: on Windows, the build libraries are recognised under MSYS2 (UCRT64) and verified with pacman instead of reported as "no package for this platform".
- Vendored morfUpdate resynchronised to 0.9.3 (no behaviour change).
- Windows build: `deploy-mingw.sh` copies the DLLs from `/ucrt64/bin` (MSYS2 `UCRT64` replaces the deprecated `MINGW64`; `/mingw64/bin` is still accepted).

### Fixed

- Creating the settings file no longer ignores a failure of `QFile::open` (compiler warning `-Wunused-result`): a failure is now logged.

## [0.8.0] - 2026-11-10

### Added

- **Windows installer** (`LanAtlas-<version>-win64-setup.exe`, Inno Setup 6, English and French): per-user install by default (no administrator rights), Start menu entry, optional desktop shortcut, uninstaller. User data is kept on uninstall unless the question is answered with Yes. The ZIP is still published. New `windows-x86_64-installer` target in `morfproject.json`.
- `.github/FUNDING.yml` (GitHub Sponsors button).

## [0.7.24] - 2026-11-10

### Changed

- Vendored morfUpdate resynchronised to 0.9.2: on Windows the update dialog now offers the installer (`*-setup.exe`) before the portable ZIP.

## [0.7.23] - 2026-11-10

### Changed

- Vendored morfUpdate resynchronised to 0.9.1: the update dialog and its messages now have English source texts and go through the `morfupdate` translation context. Until a catalog provides that context, they appear in English instead of French.

## [0.7.22] - 2026-11-07

### Fixed

- Closing the window during a scan or a Tuya command no longer destroys a running `QThread`: a shared cancel flag is tested by the scan phases, the probes and the Tuya client (socket waits are sliced to 100 ms), and the destructors really wait for the worker threads.
- `TuyaListener` table is capped (512 entries) with entries older than 5 minutes purged; the announce IP is the datagram source IP, not the one claimed in the JSON; frame lengths are read with `qFromBigEndian` (no signed shift).

### Security

- Tuya nonces/IVs, RSA padding and Deco random values use `QRandomGenerator::system()` instead of `global()`.
- `settings.ini` (Tuya local keys, Livebox / Deco passwords) is restricted to 0600 on Unix. No keychain dependency, documented in the README.

### Added

- ctest target `la_test_pure` for the announce purge/cap.

## [0.7.21] - 2026-11-07

### Changed

- Resync the vendored morfUpdate core to 0.9.0: loopback health URL parsed with `QUrl`, `Host` and `Origin` checks on the local API, downgrade refused unless explicitly allowed, subprocess timeouts and a minimal environment, archives with links refused. Update checks are unchanged.

## [0.7.20] - 2026-10-15

### Changed

- Resync the vendored morfBeacon (0.8.0): `/status` can now carry the generic `activity/1`
  object (no behaviour change for this project).

## [0.7.19] - 2026-10-10

### Changed

- Resync the vendored morfUpdate (0.8.6).

## [0.7.18] - 2026-10-10

### Changed

- Resync the vendored morfDeploy (0.21.2): `config push` skips identical files.
- Resync the vendored morfUpdate (0.8.5).

## [0.7.17] - 2026-10-10

### Changed

- Resync the vendored morfUpdate (0.8.4).

## [0.7.16] - 2026-10-10

### Changed

- Resync the vendored morfDeploy (0.21.1): `install`/`update` now copy `VERSION` next to the binary.

## [0.7.15] - 2026-09-29

### Changed

- **Vendored morfDeploy 0.21.0.** An update now brings the installed config fully up
  to the example: new keys also reach modules already present (matched by `id`),
  documentation comments follow the example, and keys a version declares in
  `removed_keys` (service.json) are deleted after a backup.

## [0.7.14] - 2026-09-27

### Changed

- Re-vendored morfBeacon to 0.7.2 (documentation-only release; `include/` and
  `src/` unchanged).
- Re-vendored morfUpdate to 0.8.2 (vendoring-only release; `include/` and
  `src/` unchanged).

## [0.7.13] - 2026-09-27

### Changed

- Re-vendored morfDeploy to 0.20.7 (dead-code removal and punctuation only; no
  behaviour change).

## [0.7.12] - 2026-09-27

### Removed

- **Leftovers of the former web search.** `WebLookup::searchDevice`, `lookupMac`,
  `lookupOui`, `searchPorts` (and their DuckDuckGo helper) had no caller since the
  OUI enrichment replaced them, and the `webSearchCurrent` / `macLookupCurrent`
  slots were unconnected aliases of `enrichCurrent`.

### Changed

- Re-vendored morfUpdate to 0.8.1 (documentation-only release; clears the
  `morf doctor` vendored-copy drift).
- Em dashes replaced by `-` in the project's own files.

## [0.7.11] - 2026-09-10

### Changed

- Resynced vendored morfUpdate to 0.8.0 (opt-in self-update, stage 2). No behaviour
  change in this application: the affected code is the update agent, which desktop
  apps do not run.

## [0.7.10] - 2026-09-10

### Changed

- Resynced vendored morfUpdate to 0.7.0 (self-update state contract, stage 1, plus
  a Windows journal-rewrite fix). No behaviour change in this application: the
  affected code is the update agent, which desktop apps do not run.

## [0.7.9] - 2026-09-10

### Fixed - update dialog offered the checksums file instead of the binary

- Resynced vendored morfUpdate to 0.6.0. The "Check for updates" dialog now picks
  the release asset matching the running OS and CPU architecture (the Windows
  `.zip`, the arch-matched Linux `.deb`/`.AppImage`) instead of the first asset,
  which was often `checksums.sha256`. No API change.

## [0.7.8] - 2026-09-10

### Fixed - arm64 `.deb` now cross-built from WSL, not only on the Pi

- `package-deb.sh` now detects an aarch64 binary on a non-aarch64 host (a cross
  build, `build-arm64-cross/`) and, in that case, labels the package `arm64` and
  resolves its `Depends` from the sysroot's `.shlibs` (via the vendored morfdeploy
  `cross_depends`) instead of the host's `dpkg`/`ldd`, which are blind to an arm64
  ELF. Combined with the parc tooling fix (morfTools 0.35.12), `publish-releases
  --with-arm64-cross` on an x86_64 WSL host now produces the full Linux set - amd64,
  arm64 and AppImage - so the arm64 `.deb` no longer depends on a build on the Pi.
  It uses the `linux-arm64-cross` preset added in 0.7.7.

## [0.7.7] - 2026-09-09

### Fixed - arm64 `.deb` missing from every release

- Added the `linux-arm64-cross` CMake preset (configure + build), aligned on the
  vendored toolchain `third_party/morf/morfdeploy/cmake/linux-aarch64.cmake` and
  the QEMU sysroot (`MORF_SYSROOT`), exactly as ComponentHub already declares it.
  Without this preset, `publish-releases --with-arm64-cross` on an x86_64 WSL host
  had nothing to cross-build, so no arm64 binary was produced and every release
  shipped without its `lanatlas-<version>-linux-arm64.deb`. The `linux-arm64-deb`
  target was declared in 0.7.5, but its cross preset was never added; this closes
  that gap. The rest was already at parity (the `package-deb.sh` build search
  covers `build-arm64-cross`, vendored morfdeploy 0.20.6, same toolchain).

## [0.7.6] - 2026-09-09

### Fixed

- **Build on Qt < 6.5** (the system Qt 6.4 of Debian / WSL / Raspberry Pi OS).
  `main.cpp` detected the dark theme with `QStyleHints::colorScheme()` /
  `Qt::ColorScheme`, both added in Qt 6.5, so the native Linux and arm64 builds
  failed to compile (Windows, on Qt 6.9, was fine). The detection is now guarded
  by a Qt version check with a portable fallback (window-colour lightness of the
  palette). No behaviour change on Qt 6.5+.

## [0.7.5] - 2026-09-09

### Changed - full release-packaging parity with the parc apps

- LanAtlas now declares the same binary target set as the other desktop apps
  (ComponentHub, PhotoHub...): `linux-amd64-deb`, `linux-arm64-deb`,
  `linux-amd64-appimage`, `windows-x86_64-zip`. The parc release chain
  (`package-all.py`) builds each on its native machine, so a published release is
  complete on every platform.
- Rewrote `scripts/linux/package-deb.sh` on the parc reference: it now searches
  `build-arm64/`, installs a `.desktop` entry and hicolor icons, auto-detects the
  Qt runtime dependencies (plus `libxcb-cursor0`), and bundles `data/oui.json`
  next to the binary so vendor lookup works once installed. Added
  `scripts/linux/package-appimage.sh` (linuxdeploy + Qt plugin) and
  `scripts/linux/lanatlas.desktop`. No change to the application itself.

## [0.7.4] - 2026-09-09

### Changed - join the morfSystem work ecosystem

- LanAtlas is now a declared **application** of the morfSystem ecosystem (in
  morfTools `ecosystem.json`): port 8883 reserved in the app range (8880-8899),
  listed among the vendored consumers. It stays a standalone desktop app with no
  runtime dependency on morfSystem; it is not a parc service (no systemd unit, no
  required heartbeat or permanent port).
- Resynced the vendored copies to the canonical sources: morfBeacon 0.7.1,
  morfUpdate 0.5.3, morfdeploy 0.20.6. `scripts/sync-morf.{sh,ps1}` now also
  refreshes morfdeploy (it only handled beacon and update before). No functional
  change to the app.
- Restored the executable bit on the shipped scripts so a fresh clone on Linux
  can run them.

## [0.7.3] - 2026-09-09

### Changed - settings as a plain file in the standard app folder

- Settings (Livebox/Deco credentials, scan options, Tuya local keys) are now an
  INI file in the same per-user app folder as the session state, instead of the
  Windows registry:
  - Windows: `%APPDATA%\morfredus\LanAtlas\settings.ini`
  - Linux: `~/.local/share/morfredus/LanAtlas/settings.ini`
- One-time **migration** copies existing settings from the old native store
  (registry / legacy `.conf`) into the new file, then clears the old store so no
  secret is left behind. Nothing is lost on upgrade.

## [0.7.2] - 2026-09-09

### Fixed

- "Piloter" panel no longer loops ("Communication..." then the state, over and
  over). A map refresh (Tuya broadcasts, web enrichment) re-selected the row and
  re-triggered a network read each time. `setDevice` is now idempotent: it reads
  the device only when the selected device actually changes.

## [0.7.1] - 2026-09-09

### Changed - editable local keys, no more dead end

- Tuya local keys are now managed in **Settings > "Pilotage - local keys Tuya"**:
  one editable row per device (id + key), changeable or removable at any time.
- The "Piloter" panel keeps an **inline key entry** for the first setup, and now
  re-shows it (plus a shortcut to Settings) after a failure. A wrong key made the
  device silently drop the encrypted handshake, so the read timed out with no way
  to fix it; the key can now always be corrected.

## [0.7.0] - 2026-09-09

### Added - control Tuya smart devices ("Piloter")

- LanAtlas moves from map-only to **map + remote control**: a "Piloter" panel
  appears for a controllable device (Tuya today) next to its dossier.
  Power, brightness, white temperature, and colour (HSV) for the LED strip.
- **Full Tuya 3.5 LAN control protocol** in C++, no Python dependency, validated
  against the real device on the LAN:
  - `AesGcm::encrypt` added next to decrypt (CTR + GHASH).
  - `TuyaClient` (`src/control`): TCP 6668 session-key negotiation (16-byte
    nonces, HMAC-SHA256, GCM-derived session key), 6699 frame pack/unpack,
    `queryStatus()` and `setDps()`. Control commands carry the required 3.5
    version header and preserve JSON key order (the firmware silently ignores
    a re-ordered payload); a short connection per action avoids the
    incremental-status stream a persistent connection emits.
- **Generic `IDeviceDriver` interface** + `TuyaDriver` (datapoint mapping:
  20 power, 21 mode, 22 brightness, 23 temperature, 24 colour hex) so other
  brands can be added later without touching the UI. `TuyaController` runs the
  blocking calls in a worker thread.
- Per-device **local keys** stored in the settings (`QSettings`), never in git.
  The key is not on the LAN; it is obtained once from the Tuya cloud.

## [0.6.0] - 2026-09-09

### Added - Tuya smart devices on the map

- **Passive Tuya discovery**: a permanent listener binds UDP 6666 and 6667 and
  reads the periodic broadcast every Tuya device (bulbs, LED strips, plugs...)
  emits by itself. No extra scan step: like the morfBeacon tab, they announce
  themselves. Both frame formats are handled: the older `55aa` (protocols 3.1
  plaintext / 3.2-3.4 AES-ECB) and the newer `6699` (protocol 3.5, AES-GCM).
- Heard devices are overlaid on the inventory by IP (same idea as morfSystem
  services): vendor `Tuya`, category `iot`, `gwId`, product key and protocol
  version, capability `tuya-lan`, source `tuya`. A device seen only through the
  broadcast is added to the map on its own.
- **AES-128-ECB and AES-128-GCM** added next to the existing CBC core (no
  OpenSSL), reusing the same AES block cipher. They decrypt the announce with
  Tuya's fixed public discovery key, and will serve the control protocol
  (3.3 ECB, 3.5 GCM) in the next release.

### Notes

- This release only **identifies** Tuya devices. Controlling them (on/off,
  brightness, colour on TCP 6668) needs each device's per-device local key,
  which is not on the LAN - it comes from the Tuya cloud. That "Piloter"
  feature lands in a following version.

## [0.5.0] - 2026-08-26

### Added - detection plus precise

- **Description UPnP/SSDP** : on suit le `LOCATION` et on lit le XML
  (`friendlyName`, `modelName`, `manufacturer`) - vrais noms des TV, box,
  imprimantes, NAS, lecteurs.
- **mDNS/Bonjour approfondi** : parseur DNS complet (compression) -> types de
  service (AirPlay, Chromecast, imprimante, HomeKit...), hostname et TXT
  `model=`/`md=`. Deduction du role et du modele, y compris codes Apple.
- **Empreinte HTTP** : `<title>` de `/` et en-tete `Server:` pour les hotes web
  sans modele (admin routeur, imprimante, camera, NAS).
- **MAC aleatoire** signalee (bit localement administre) au lieu d'un fabricant
  vide - typique des mobiles.
- **Cache disque OUI -> fabricant** : plus de requete web repetee a chaque scan
  (`oui-cache.json`).

### Added - experience utilisateur

- **Renommer** un appareil (nom personnalise persistant, `labels.json`) via le
  bouton, le menu contextuel ou double-clic.
- **Badges nouveau / disparu** depuis le dernier scan (fond vert / rouge).
- **Pictogramme de type** par ligne (telephone, PC, TV, imprimante, camera...).
- **Carte interactive** : double-clic sur une carte -> fiche dans l'Inventaire ;
  **export PNG** de la carte.
- **Rescan automatique** (option, toutes les 5 min) dans le menu Scan.

## [0.4.3] - 2026-08-26

### Added

- Boutons de l'Inventaire (Copier IP/MAC, Ping, HTTP, Completer) : petit retour
  visuel a l'endroit du clic (IP copiee, pas d'IP, maj en cours, deja
  complete...), pour confirmer ou non l'action.

## [0.4.2] - 2026-08-26

### Fixed

- Panneau de detail (bas de l'Inventaire) : la position de lecture est
  conservee lors d'une actualisation. Le texte n'est reecrit que s'il a change
  et le defilement reste ou il etait (plus de retour en haut ni de clignotement).

## [0.4.1] - 2026-08-26

### Fixed

- Inventaire : la ligne selectionnee est conservee lors d'une actualisation.
  L'onglet Historique partageait la meme variable de selection et l'ecrasait ;
  les deux onglets ont desormais leur propre selection.

## [0.4.0] - 2026-08-26

### Added

- **Persistance de session** : la carte/l'inventaire sont sauvegardes a la fin
  d'un scan et a la fermeture, puis recharges au demarrage. On retrouve la carte
  de la session precedente immediatement, sans re-scanner.
- **Deux modes de scan** : « Scan complet » (repart de zero) et
  « Rescan (mise a jour) » qui garde l'existant, met a jour ce qui est revu et
  bascule les absents en historique - sans recadrer la carte.

### Fixed

- Inventaire : lors d'une actualisation, la vue ne bouge plus du tout - la
  position de l'ascenseur reste exactement la ou elle est, sans saut vers la
  ligne selectionnee.

## [0.3.1] - 2026-08-26

### Fixed

- Inventaire : la ligne selectionnee ne saute plus hors de l'ecran a chaque
  actualisation (scan, enrichissement web). Position de defilement et focus du
  tableau conserves.

### Added

- Modele des clients Deco deduit du `client_type` (Telephone, Tablette, TV,
  Camera, Enceinte...) : utile surtout pour les mobiles a MAC aleatoire dont le
  fabricant est inconnu.
- Carte : legende des couleurs (Deco principal / repeteur / Livebox / client /
  historique).

### Changed

- Tableaux : lignes alternees plus lisibles (fond creme).

## [0.3.0] - 2026-08-26

### Added

- Numero de version affiche dans le titre de la fenetre et menu **Aide**
  (« A propos », « Rechercher les mises a jour » via morfUpdate/GitHub).
- Logo et icone LanAtlas (tuile teal + maillage mesh), decline en icone
  Windows multi-taille (16..256). Source : `resources/lanatlas.svg`.
- Carte : barre d'outils **Ajuster / 100 % / +/-** et filtre de **liaison**
  (Toutes / Wi-Fi / Filaire).

### Fixed

- **Rattachement Deco** : les clients sont enfin mappes sous leur nœud X50. La
  liste globale (`device_mac="default"`) renvoie un `owner_id` vide ; on
  interroge desormais `client_list` **par nœud** (`device_mac` = mac du nœud),
  l'attribution venant de la requete. Le nœud principal, qui n'expose pas de
  `device_id`, est rattache par son mac.
- Noms des clients Deco decodes depuis le **base64** (« cGk0ZGV2 » -> « pi4dev »).
- Bandes lisibles : `band5` -> « Wi-Fi 5 GHz », `band2_4` -> « Wi-Fi 2.4 GHz ».

### Changed

- Carte : rendu par defaut a l'echelle **1:1 lisible** (fini le « fit » qui
  ecrasait tout a une taille illisible ; l'ajustement est un bouton).
- Carte : **couloir teinte** derriere chaque Deco pour voir d'un coup d'œil
  quels clients lui sont rattaches.

## [0.2.11] - 2026-08-26

### Fixed

- Deco mapping post-login : la signature n'inclut la cle AES (`k=`/`i=`) qu'au
  login. Les requetes `device_list`/`client_list` ne signent que `h=&s=`, comme
  la web UI (getSignature). Renvoyer `k=&i=` partout laissait le mapping vide
  apres un login pourtant reussi.

### Notes

- Rappel : le mot de passe Deco a coller dans Parametres est celui du compte
  TP-Link ID (celui qui ouvre tplinkdeco.net). Un `error_code=-5002` avec
  tentatives qui decrementent = mot de passe refuse, pas un defaut de chiffrement.

## [0.2.10] - 2026-08-25

### Fixed

- Deco `error_code=-5002`: AES session key must be 16 decimal digits (web UI /
  ha-tplink-deco), not hex. Follow HTTP 307 to HTTPS instead of staying on
  http (that produced empty luci keys). HTTPS is tried first.

## [0.2.9] - 2026-08-25

### Fixed

- Deco X50 login 403: the web UI uses AES-128-CBC + RSA signed `sign`/`data`,
  not a plain JSON password. HTTP 307 is kept on http (the "Not secure"
  https://tplinkdeco.net in Chrome is the local cert, not CWMP).

## [0.2.8] - 2026-08-25

### Fixed

- History tab empty while Livebox reported archived hosts: an offline lease
  often has no IP, and empty IP was classified as "technical". Those rows
  now go to Historique. Deco login retries as form POST after HTTP 403.

## [0.2.7] - 2026-08-25

### Fixed

- Deco luci keys: `result.password` is a `[modulus, exponent]` array (HTTP 200
  looked like "no RSA keys"). Also POST `operation=read` as form data, like
  the web UI.
- History: do not merge two different MACs that share a DHCP IP. Livebox
  `Active: false` wins over a leftover ping.

## [0.2.6] - 2026-08-25

### Fixed

- Deco luci: follow HTTP 307 to HTTPS on the **node IP**, ignore the internal
  TLS certificate (invalid signature). Login is tried on http then https.
- History empty: ARP is no longer a presence proof; Livebox `Hosts.getDevices`
  is merged with `Devices.get` so archived leases can appear.

## [0.2.5] - 2026-08-25

### Fixed

- Deco login URL no longer doubles the luci `stok` (empty device/client lists
  after a successful login). Clients keep `owner_id` as parent, not as their
  own id. Settings: the Deco field is the **TP-Link / Deco app password**.

### Changed

- Journal logs each Deco IP tried and the luci error. More parent keys for
  attaching clients to a repeater.

## [0.2.4] - 2026-08-25

### Fixed

- History stayed empty: a stale ARP entry counted as "online" even when the
  Livebox said `Active: false`. ARP no longer overrides an API "absent".
  Livebox/Deco flags accept 0/1 and "true"/"false" strings, not only JSON
  booleans. Deco clients no longer default to online when the field is missing.

## [0.2.3] - 2026-08-25

### Changed

- Scan percent sits beside the bar in dark ink (the green chunk no longer hides
  the digits). Chunk fill is honey on cream.
- Map is full-width: compact cards (name, IP, link), larger type. History is
  on by default under the live topology (dashed, grey). Uncheck to hide.
- New tabs: **Inventaire** (listing + dossier, ports and morf proof columns)
  and **Historique** (absents only, last seen first).

## [0.2.2] - 2026-08-25

### Changed

- A known TCP port is a candidate, not an identity. morfSystem is tagged only
  after a `morfbeacon/1` heartbeat on that IP, or a `GET /status` JSON that
  matches the morfSystem contract (`app`, `version`, `state`, plus host/role and
  uptime/metrics/api). `GET /healthz` `{"status":"ok"}` confirms, it never
  qualifies alone. Not by 8883/8888/8080, not by a bare HTTP 200. Overlay
  matches the datagram source IP, not the hostname.
- TCP probe runs after Livebox/Deco so new hosts can be qualified. HTTP
  qualify hits ports 8787-8899 and 8888 only.
- Inventory splits **connected** vs **historical** (Livebox `Active`, ARP, ICMP,
  discovery, TCP, beacon). The map shows connected hosts. Technical addresses
  (broadcast, multicast, `.0`/`.255`) are out of the default list.
- Explicit filters: presence, parent (including unattached), search. Column
  sort. Default: connected, then parent, then name; history by last seen.
- Map cards clip and elide; morf line is `morf: N service(s)`.

## [0.2.1] - 2026-08-25

### Fixed

- Map zoom/pan and inventory selection survive beacon refreshes.
- morfSystem rows in error/warn are red/amber again (readable on the honey
  selection).

### Changed

- After a scan, LanAtlas queries public databases: maclookup.app then
  macvendors.com for OUI/company, ip-api.com for the WAN (ISP/country). Results
  land in the device dossier (`web_maclookup`, `web_wan`). Not a web search
  engine.

## [0.2.0] - 2026-08-25

### Changed

- Selection highlight is honey on dark ink (readable). UI keeps dark text even
  on a dark OS theme.

### Added

- Search/filter on the inventory, filter by parent node, stats strip.
- Named TCP ports, morfSystem ports in the deep scan, capabilities on devices
  (LAN services + morfBeacon overlay by IP/hostname).
- Context menu and buttons: copy IP/MAC, ping, open HTTP, DuckDuckGo, MAC/OUI
  lookup (maclookup.app). CSV export. Ctrl+F.
- morfSystem tab: filter, `/healthz`, no coloured-on-coloured selection.

## [0.1.5] - 2026-08-25

### Added

- Tab "Parc morfSystem": listens to morfBeacon UDP 45454 and lists services
  grouped by host. Selecting a service shows the heartbeat and fetches `/status`.

## [0.1.4] - 2026-08-25

### Fixed

- Scan stuck at 94%: reverse DNS (`QHostInfo::fromName`) has no timeout and
  Windows waits seconds per host with no PTR. That step is skipped; names come
  from Livebox, Deco, mDNS and NetBIOS.

## [0.1.3] - 2026-08-25

### Changed

- Map layout for a Livebox plus three Deco X50: gateway on top, three equal
  repeater columns underneath, clients stacked under the node that owns them.
  Empty "unattached" column is omitted. Map fits in the pane (Ctrl+wheel zoom).

## [0.1.2] - 2026-08-25

### Changed

- Topology is a column per Livebox/Deco node: devices sit under the node that
  carries them. Cards use dark ink on paper (readable on a dark OS theme).
- First screen is a split map + full inventory table + device dossier (every
  API field kept in `extra`).
- Display names never stay empty (hostname, vendor/model, then MAC tail / IP).
- Parent merge: a Deco attachment wins over a generic Livebox parent. Relink
  after the mesh query.

## [0.1.1] - 2026-08-25

### Fixed

- Scan appeared frozen at 70%: TCP probes were sequential and a failed
  `QTcpSocket` destructor could block for seconds. Probes now run in parallel,
  always `abort()`, report `70-77%`, and reverse DNS is capped at 8 hosts.

## [0.1.0] - 2026-08-24

### Added

- First desktop release (Qt 6, Windows and Linux): ARP/ICMP map, SSDP, mDNS,
  NetBIOS, TCP ports, Orange Livebox sysbus adapter, TP-Link Deco mesh adapter,
  topology view, JSON export, morfBeacon `/status` + `/healthz` on port 8883.
