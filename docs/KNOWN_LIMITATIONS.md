# Known limitations (honest list)

## Platform support
| Feature | Windows 10/11 | Android | Linux/macOS | iOS |
|---|---|---|---|---|
| Receive + play (incl. Bluetooth output) | yes | yes (reused SonoBus path) | yes (upstream) | yes (upstream) |
| Send system audio | yes (WASAPI loopback) | **not yet** (needs MediaProjection + AudioPlaybackCapture, Android 10+, only apps that allow capture) | not yet | not possible for other apps |
| Tailscale device list | yes (CLI) | **no** — the Tailscale Android app exposes no API to other apps; add devices by IP / MagicDNS name | yes (CLI, untested) | no |
| Direct vs DERP display | yes (from `tailscale status`) | no | yes | no |

## Windows capture
* Process loopback (no feedback loop) needs **Windows 10 2004 (build 19041)+**. Older systems fall back to endpoint loopback, which also captures audio TailSONcale itself plays — do not play received audio on the same PC while sending in that mode.
* Loopback **does not mute local speakers**. "Remote only" output (PC silent, audio only on phone) needs either muting the PC's output device or a virtual audio device; not implemented.
* Only the *default* render device is captured (process loopback captures all render endpoints mixed for non-excluded processes).
* DRM-protected playback that Windows excludes from capture stays silent; this is intended and not bypassed.

## Networking
* After approving a pending device, the *sender* has to press **Connect** again (approval does not auto-accept the original attempt).
* Auto-reconnect, network-change detection and sleep/resume handling: Phase 2 (not implemented).
* `tailscale status` is polled every 10 s while the Tailnet panel is open; no polling otherwise.
* Approval is keyed by Tailscale IP. Tailscale IPs are stable per device but change if a device is removed and re-added to the tailnet.
* Port 11000 must be free. If taken, SonoBus binds the next free port and peers must use `ip:port` — the Tailnet panel only connects to 11000.

## Audio
* Total latency is dominated by the jitter buffer (250 ms default) plus Bluetooth (~150–250 ms for A2DP); the Bluetooth part is outside TailSONcale.
* PCM 16-bit stereo 48 kHz ≈ 1.6 Mbit/s per stream. Over a DERP relay or mobile data choose Opus (≥128 kbps/ch).

## UI
* Phase 1 adds a *Tailnet* panel on top of the existing SonoBus UI. The planned minimal redesign (main screen, settings, statistics screens, dark/light toggle) is not done yet.
* System tray, start with Windows, close-to-background: Phase 2.

## Testing gaps
See `docs/TESTING.md` — no physical Android phone / Bluetooth earbuds were available during Phase 1 development, so the end-to-end Windows→Android→Buds path is **untested**.
