# Changelog

## [0.4.1] — Android capture hint (2026-12-13)

### Changed
* Android: when sharing is on but silent, the status line says that some apps (e.g. the YouTube app) do not allow their audio to be shared. Android capture verified on a real phone.

## [0.4.0] — Own version numbers (2026-12-13)

First numbered TailSONcale release. Earlier entries below were unnumbered; they correspond roughly to 0.1 (MVP), 0.2 (simple UI, lower latency), 0.3 (auto-reconnect, device roles) and 0.4 (Korean UI, phone → PC).

### Changed
* TailSONcale has its own version (0.4.0, Android versionCode 400) instead of SonoBus 1.7.2 / 86, so app stores and Android detect updates. `scripts/set_version.py` updates every place the version is stored (see `docs/BUILD.md`).
* Android 14+: the sharing consent asks for the whole screen, so audio from all apps is shared (choosing "single app" captured only that app). The screen itself is never recorded.
* The inherited SonoBus update check is disabled (no automatic check, no menu item, no settings toggle): it looked at upstream SonoBus releases and would have offered to replace TailSONcale with SonoBus.

## [Unreleased] — Korean UI + phone → PC (2026-12-13)

### Added
* Android 10+ can **Join**: the phone's audio (other apps' media/game audio) is captured with the official AudioPlaybackCapture API (MediaProjection consent + `mediaProjection` foreground service, `Source/android/java/.../PlaybackCapture.java`) and sent to the output, e.g. the PC. TailSONcale's own playback is excluded. Not yet tested on a real phone.

### Changed
* The UI defaults to Korean (Settings → language → "Default (Korean)"); the TailSONcale screens are translated. Android uses the bundled Noto font for Hangul.

## [Unreleased] — Device roles: output + Join (2026-12-13)

### Added
* Role-based home screen: **This device** card with *Use this device as the output* (only one output on the tailnet; the newest claim wins and the previous output steps down) or a single **Join** / **Leave** button; tailnet device list with role/status; volume + mute for joined devices on the output.
* One-time approval popup on the output (*X wants to join — Allow / Deny*). Allow approves the device and connects back right away; Deny hides it for this session (still listed under Settings → pending).
* Presence protocol on the existing SonoBus UDP port: `/sb/tsq` query and `/sb/tsr` reply with a small JSON (name, device id, output claim, joined, can-send). Only answered for Tailscale addresses that are not blocked. Old SonoBus versions ignore it.
* Output and join state are remembered; a joined device rejoins the current output after restarts and follows it when the output moves.
* While a device is the output or joined, it sends its audio only to its join target (no echo back to other joined devices).
* Unit tests for presence/claims/join decisions (`PresenceTests`).

### Changed
* Settings page replaces the Home/Devices tabs: Tailnet panel, Audio settings, Advanced.
* The tailnet status is polled once in the engine (15 s) instead of by each view.

## [Unreleased] — Auto-reconnect (2026-12-12)

### Added
* Devices connected with **Connect** are remembered and reconnected automatically after sleep/resume, an app restart on either side, or a network/Tailscale outage, until you press **Disconnect** or **Revoke**. Toggle: *Reconnect automatically* in the Devices tab (on by default).
* Liveness comes from the existing 2 s SonoBus ping: 7 s without an answer marks the device offline; when it answers again the stale session is dropped and re-invited (random 0.5–3 s delay so two devices do not collide, skipped if the other side already reconnected).
* A device that is reachable but has not accepted yet (e.g. waiting for approval) is re-invited with backoff (2 s doubling to 60 s), so approving on the phone completes the connection without pressing Connect again.
* Simple screen rows show *Reconnecting...* / *Offline - will reconnect when it is back*.
* Unit tests for the reconnect policy (`ReconnectPolicy`, 7 cases).

## [Unreleased] — Linux sender (2026-12-12)

### Added
* Linux system audio capture: records the default output's monitor via PulseAudio / PipeWire (`pipewire-pulse`), `libpulse-simple` loaded at runtime (no build dependency). The capture includes this device's own playback; the UI warns about echo.
* Linux CI (`.github/workflows/linux.yml`): build, unit tests, capture test with a headless PulseAudio sine source, binary artifact.
* `TailSONcaleTests --capture-smoke --expect-signal` fails when only silence was captured.

## [Unreleased] — Lower latency (2026-12-13)

### Changed
* Capture FIFO target was 40 ms + the 4096-frame allocation size (~125 ms queued); it is now 40 ms + the actual audio block, saving ~85 ms on the sending PC. The capture thread polls every 10 ms (was 50 ms).
* Receive buffer mode default is now **Auto** (grows on dropouts, shrinks back after 10 s without drops) instead of *auto-increase only*, which never shrank during a session. It never shrinks below the chosen value. Existing installs are migrated once.
* A device's grown buffer is no longer restored from the per-peer cache on reconnect.

### Added
* **Delay** choice on the simple screen: Stable 250 ms (default) / Balanced 150 ms / Low 80 ms. It sets the receive buffer on the device it is changed on (the listening device), for new and current connections.
## [Unreleased] — Simple main screen (2026-12-12)

### Added
* Simple main screen (`Source/tailsoncale/SimpleMainView.*`), shown by default on desktop and Android: Tailscale state, "Share this device's audio" toggle with status, send quality, connected devices with per-device volume / mute / disconnect and live stats (codec, measured kbps, buffer, drops, ping), connection approvals, master volume / mute-all, Devices tab (Tailnet device list).
* **Advanced** button switches to the full SonoBus UI; **Simple view** button there switches back. Choice is persisted.

### Changed
* The Tailnet panel is now the Devices tab of the simple screen (the callout from the SonoBus title bar was removed).
* New TailSONcale app icon (headphones + device dots, source `images/tailsoncale_icon.svg`) for Windows (`ICON_BIG`/`ICON_SMALL`) and Android (launcher, round, adaptive foreground/background, notification icon).

### Verified
* User test on real hardware: Windows → Android → Galaxy Buds works without audible artifacts; ~700 ms latency.

## [Unreleased] — Phase 0 + Phase 1 MVP (2026-12-08)

Base: SonoBus 1.7.2 (`35f1062d`).

### Added
* Windows system audio capture (`Source/tailsoncale/SystemAudioCapture.*`): WASAPI process loopback excluding TailSONcale's own process tree (no feedback loop), endpoint-loopback fallback with warning, OS sample-rate conversion.
* Drift-compensating capture FIFO (`CaptureFifo.h`) with ≤ ±0.2 % read-ratio control.
* Tailscale integration (`TailscaleStatus.*`): backend state, peers, online, direct vs DERP relay from `tailscale status --json`; MagicDNS name resolution.
* Device approval: allow-list + pending requests; unapproved direct invites are ignored (on by default).
* *Tailnet* panel in the main window: status, capture toggle, device list, approve/revoke, connect, manual add.
* Unit tests (`tests/TailSONcaleTests.cpp`, 42 checks) and `--capture-smoke` hardware test.
* Docs: README, ARCHITECTURE, UPSTREAM_ANALYSIS, ROADMAP, BUILD, TESTING, KNOWN_LIMITATIONS, THIRD_PARTY_NOTICES.

### Changed
* Defaults for music: PCM 16-bit send format, 250 ms jitter buffer, buffer mode "auto-increase only".
* Standalone binds fixed UDP port 11000.
* Windows: ASIO SDK optional (WASAPI-only build when absent).
* Android: Gradle 8.14.3, AGP 8.13, NDK 27, compileSdk 35; androidx removed; application id `io.github.q09009.tailsoncale`; app name TailSONcale; release signing via Gradle properties only.
