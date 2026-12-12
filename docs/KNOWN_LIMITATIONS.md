# Known limitations (honest list)

## Platform support
| Feature | Windows 10/11 | Android | Linux/macOS | iOS |
|---|---|---|---|---|
| Receive + play (incl. Bluetooth output) | yes | yes (reused SonoBus path) | yes (upstream) | yes (upstream) |
| Send system audio | yes (WASAPI loopback) | Android 10+: other apps' media/game audio via AudioPlaybackCapture (consent each session; verified on a real phone; some apps block capture) | Linux: yes (PulseAudio / PipeWire monitor, CI-tested only); macOS: not yet | not possible for other apps |
| Tailscale device list | yes (CLI) | **no** — the Tailscale Android app exposes no API to other apps; add devices by IP / MagicDNS name | yes (CLI, untested) | no |
| Direct vs DERP display | yes (from `tailscale status`) | no | yes | no |

## Windows capture
* Process loopback (no feedback loop) needs **Windows 10 2004 (build 19041)+**. Older systems fall back to endpoint loopback, which also captures audio TailSONcale itself plays — do not play received audio on the same PC while sending in that mode.
* Loopback **does not mute local speakers**. "Remote only" output (PC silent, audio only on phone) needs either muting the PC's output device or a virtual audio device; not implemented.
* Only the *default* render device is captured (process loopback captures all render endpoints mixed for non-excluded processes).
* DRM-protected playback that Windows excludes from capture stays silent; this is intended and not bypassed.

## Android capture
* Needs **Android 10 (API 29)** or later. On older versions Join stays disabled (receive/output only).
* Uses the official AudioPlaybackCapture API: the user grants the microphone permission once and confirms the system *start recording/casting* dialog **each time sharing starts** (each Join, or app start while joined). Android offers no way to keep that consent; declining or tapping *stop sharing* in the status bar leaves Join with a message.
* The dialog is Android's screen-sharing (MediaProjection) consent because playback capture is tied to it; TailSONcale only records audio, never the screen. On Android 14+ it requests the whole display, so the "single app" choice (which would limit audio to that one app) is not offered; some vendor dialogs may still show it — choose *entire screen*.
* Only audio with usage **media, game or unknown** is captured. Apps that opt out (`allowAudioPlaybackCapture="false"`, or `ALLOW_CAPTURE_BY_NONE`), apps targeting Android 9 or lower that do not opt in, phone calls and **DRM-protected audio are never captured** — they stay silent; this is not bypassed. Many streaming apps opt out.
* Captured audio still plays on the phone's own speaker/headset; Android cannot mute it for other apps.
* TailSONcale's own playback is excluded (`excludeUid`), so audio received on the phone is not sent back.
* The capture runs as a foreground service of type `mediaProjection`; the system shows its own casting indicator while sharing.
* Tested on a real phone (2026-12-13): Instagram, a music player and Blue Archive were shared; the **YouTube app** and **Minecraft** stayed silent. Android's built-in screen recorder *does* record the YouTube app's audio, so the most likely cause is the capture policy `ALLOW_CAPTURE_BY_SYSTEM`: the app allows only system apps (which hold the privileged `CAPTURE_AUDIO_OUTPUT` permission) to capture it, and an ordinary app like TailSONcale cannot get that permission. Confirmed: a third-party screen recorder gets no internal YouTube audio either (it only picked the speaker up through the microphone). Workaround for YouTube: play it in a browser (youtube.com) instead of the app — not yet verified. While sharing is on but silent, the phone's status line mentions that some apps block sharing.
* How to tell whether an app blocks capture: the built-in screen recorder is **not** a valid check (it is a system app). Use a third-party screen recorder with internal audio (it is subject to the same rules as TailSONcale); if it is silent too, the app blocks capture by ordinary apps.

## Linux capture
* Captures the monitor of the **default output** (`@DEFAULT_MONITOR@`) through `libpulse-simple.so.0`, loaded at runtime. Works with PulseAudio and with PipeWire via `pipewire-pulse` (default on current Ubuntu/Fedora). Without either, "Share this device's audio" shows an error; JACK-only / bare ALSA setups are not supported.
* The monitor **includes TailSONcale's own playback** (Pulse has no per-process exclusion). Do not play received audio on the same Linux machine while sharing it, or it echoes back to the sender. The status line warns about this.
* Changing the default output while sharing is not followed until sharing is toggled off/on.
* Tested only in CI (headless PulseAudio, null sink + 440 Hz tone); not yet on a real desktop session with PipeWire.
* Upstream SonoBus provides the Linux receive side; the TailSONcale simple screen on Linux has only been compiled, not looked at.

## Networking
* Approval is keyed by Tailscale IP. Tailscale IPs are stable per device but change if a device is removed and re-added to the tailnet.
* `tailscale status` is polled every 10 s while the simple screen is visible; no polling otherwise.
* Port 11000 must be free. If taken, SonoBus binds the next free port and peers must use `ip:port` — the Devices tab only connects to 11000.

## Auto-reconnect
* Only the device that pressed **Connect** reconnects (normally the sender). It keeps a device until **Disconnect** (×) or **Revoke**. Devices approved before this version are not remembered until Connect is pressed once more.
* After approval on the other side the sender completes the connection by itself (re-invites with backoff 2 s → 60 s), no second Connect needed.
* Outage detection: no answer to the 2 s SonoBus ping for 7 s. A restart of the *other* app that finishes in under 7 s is not noticed; that stream stays silent until that side reconnects (it does if it is the side that pressed Connect).
* "Network change" is detected only through that silence (no OS network-change notifications). A change that keeps pings flowing needs nothing; one that interrupts them for 7 s triggers a full reconnect.
* If the other device muted or blocked you, the sender keeps retrying once per 60 s (one small UDP packet).
* Devices you muted are not reconnected (re-inviting would undo the mute).
* Off while connected to a SonoBus group server (only direct connections are managed).
* **Not tested on real devices yet** (sleep/resume, phone app restart, Wi-Fi change, Tailscale down/up); the policy is covered by unit tests only.

## Device roles (output / Join)
* **Not tested on real devices yet.** Covered by unit tests (presence/claims/join decision) and a Windows launch test only.
* Presence answers expose this device's name, role and whether it can send to every device on the tailnet that runs TailSONcale (only Tailscale addresses are answered; blocked addresses are ignored). No audio and no credentials are in it.
* Device discovery needs a target list: on Windows/Linux the `tailscale` CLI lists tailnet peers. On Android the tailnet cannot be listed by apps, so the phone only learns about devices that query it, that it has approved, or that were added by IP. The phone as *output* works because joined computers query it; set it as output first.
* Android can **Join** on Android 10+ (see *Android capture*); older Android versions are output-only.
* Two devices turning output on within the same second: the claim with the later timestamp (then the higher random id) wins; device clocks that are minutes apart can make the "newest" choice surprising, but never leave two outputs.
* Moving the output takes up to ~3–10 s for joined devices to follow (query interval + staleness).
* While output or joined, a device sends only to its target. A device that is neither keeps the classic SonoBus behavior (Settings → Advanced).

## Audio
* Total latency is dominated by the jitter buffer (250 ms default; 150 / 80 ms presets, set on the listening device) plus Bluetooth (~150–250 ms for A2DP); the Bluetooth part is outside TailSONcale. Lower presets can drop out on weak Wi-Fi; the buffer then grows automatically and shrinks back after 10 s without drops.
* PCM 16-bit stereo 48 kHz ≈ 1.6 Mbit/s per stream. Over a DERP relay or mobile data choose Opus (≥128 kbps/ch).

## UI
* The simple main screen (default) is an overlay on top of the SonoBus editor; **Settings → Advanced** shows the full SonoBus UI, **Simple view** returns. The choice is remembered. The hidden SonoBus UI still runs its update timers underneath (small CPU cost).
* Dark theme only; no light theme / toggle yet. A statistics screen is not done — **Settings → Audio settings** opens the SonoBus audio settings panel.
* System tray, start with Windows, close-to-background: Phase 2.

## Testing gaps
See `docs/TESTING.md` — the Windows→Android→Galaxy Buds path was verified by the user on real hardware (works, ~700 ms end-to-end latency). Long-run, screen-off, multi-sender and network-change tests are still open.
