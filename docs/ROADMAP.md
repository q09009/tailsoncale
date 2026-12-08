# Roadmap

Status legend: ✅ done · 🟡 partial · ⬜ not started

## Phase 0 — Analysis
* ✅ Upstream analysed (`docs/UPSTREAM_ANALYSIS.md`), base 1.7.2 / `35f1062d`
* ✅ Original builds on Windows (ASIO made optional)
* ✅ Android build modernised (Gradle 8.14, AGP 8.13, NDK 27, no androidx)

## Phase 1 — MVP
* ✅ Windows system audio capture (WASAPI process loopback, feedback-safe)
* 🟡 Windows → Android transfer — engine path reused; built, **not yet verified on a phone**
* ✅ Direct connect by Tailscale IP / MagicDNS name, fixed port 11000
* 🟡 Android Bluetooth output — via OS default routing (upstream path), untested
* ✅ PCM 16-bit default, Opus selectable
* ✅ 250 ms default jitter buffer, auto-increase
* ✅ Device approval (allow-list + pending)
* 🟡 Basic UI: Tailnet panel; volume/mute come from existing per-peer controls

## Phase 2 — Multi-device
* 🟡 multiple senders + mixing (engine supports it; not tested)
* ⬜ auto-reconnect to approved devices on start / after sleep / network change
* ⬜ Windows tray, start with Windows, close to tray
* ⬜ Android: system audio capture (MediaProjection + AudioPlaybackCapture)
* ⬜ rename product/binary to TailSONcale, own icons, disable upstream auto-updater

## Phase 3 — Automation
* ⬜ playback detection → send only when audio is present (capture already reports silence)
* ⬜ Bluetooth output detection (Android `AudioDeviceCallback`, Windows `IMMNotificationClient`)
* ⬜ automatic receiver selection, priorities

## Phase 4 — Optimization
* ⬜ silence suppression on the wire, battery tuning, adaptive buffer improvements, 8 h soak tests

## Phase 5 — Cross-platform
* ⬜ Linux capture (PipeWire/Pulse monitor), macOS (ScreenCaptureKit audio, 13+), iOS receive-only

## UI redesign (cross-phase)
* ⬜ minimal main screen (output device, device list with per-device volume/mute, master, quality, start/stop)
* ⬜ settings + statistics screens using real per-peer stats
