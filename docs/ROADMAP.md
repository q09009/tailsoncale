# Roadmap

Status legend: ✅ done · 🟡 partial · ⬜ not started

## Phase 0 — Analysis
* ✅ Upstream analysed (`docs/UPSTREAM_ANALYSIS.md`), base 1.7.2 / `35f1062d`
* ✅ Original builds on Windows (ASIO made optional)
* ✅ Android build modernised (Gradle 8.14, AGP 8.13, NDK 27, no androidx)

## Phase 1 — MVP
* ✅ Windows system audio capture (WASAPI process loopback, feedback-safe)
* ✅ Windows → Android transfer — verified by the user on a real phone (no artifacts; ~700 ms latency, to be tuned)
* ✅ Direct connect by Tailscale IP / MagicDNS name, fixed port 11000
* ✅ Android Bluetooth output — via OS default routing; verified with Galaxy Buds
* ✅ PCM 16-bit default, Opus selectable
* ✅ 250 ms default jitter buffer, adaptive (grows on dropouts, shrinks back), Delay presets 250/150/80 ms
* ✅ Device approval (allow-list + pending)
* ✅ Basic UI: simple main screen with per-device volume/mute, master volume, sharing toggle
* ✅ Latency: ~700 ms analysed — capture queue fixed (−85 ms), buffer no longer only grows, Delay presets added; the user confirmed on real hardware that latency is much lower (no new number measured)

## Phase 2 — Multi-device
* 🟡 multiple senders + mixing (engine supports it; not tested)
* 🟡 auto-reconnect to connected devices after sleep / app restart / network outage (implemented, unit-tested; not yet tested on real devices)
* ⬜ Windows tray, start with Windows, close to tray
* ✅ Android: system audio capture (MediaProjection + AudioPlaybackCapture, Android 10+) — verified on a real phone; apps that block capture (YouTube app, Minecraft) stay silent
* ⬜ rename product/binary to TailSONcale, own icons, ~~disable upstream auto-updater~~ (done in 0.4.0)

## Phase 3 — Automation
* ⬜ playback detection → send only when audio is present (capture already reports silence)
* ⬜ Bluetooth output detection (Android `AudioDeviceCallback`, Windows `IMMNotificationClient`)
* 🟡 single output device on the tailnet + one-button Join that follows the output (presence protocol; not tested on real devices)
* ⬜ automatic receiver selection (Bluetooth-based), priorities

## Phase 4 — Optimization
* ⬜ silence suppression on the wire, battery tuning, adaptive buffer improvements, 8 h soak tests

## Phase 5 — Cross-platform
* 🟡 Linux sender: PulseAudio/PipeWire monitor capture implemented, CI build + capture test on Ubuntu 24.04; real desktop test pending
* ⬜ macOS (ScreenCaptureKit audio, 13+), iOS receive-only, Linux packaging (AppImage/.deb)

## UI redesign (cross-phase)
* 🟡 role-based main screen — done: this-device card (output toggle / Join), tailnet device list with roles, volume/mute for joined devices, one-time approval popup, Settings page (Tailnet panel, Audio settings, Advanced). Not tested on real devices yet
* ⬜ settings + statistics screens using real per-peer stats (settings currently reuse the SonoBus audio settings panel)
* ⬜ light theme / theme toggle
