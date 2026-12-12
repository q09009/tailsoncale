# Known limitations (honest list)

## Platform support
| Feature | Windows 10/11 | Android | Linux/macOS | iOS |
|---|---|---|---|---|
| Receive + play (incl. Bluetooth output) | yes | yes (reused SonoBus path) | yes (upstream) | yes (upstream) |
| Send system audio | yes (WASAPI loopback) | **not yet** (needs MediaProjection + AudioPlaybackCapture, Android 10+, only apps that allow capture) | Linux: yes (PulseAudio / PipeWire monitor, CI-tested only); macOS: not yet | not possible for other apps |
| Tailscale device list | yes (CLI) | **no** — the Tailscale Android app exposes no API to other apps; add devices by IP / MagicDNS name | yes (CLI, untested) | no |
| Direct vs DERP display | yes (from `tailscale status`) | no | yes | no |

## Windows capture
* Process loopback (no feedback loop) needs **Windows 10 2004 (build 19041)+**. Older systems fall back to endpoint loopback, which also captures audio TailSONcale itself plays — do not play received audio on the same PC while sending in that mode.
* Loopback **does not mute local speakers**. "Remote only" output (PC silent, audio only on phone) needs either muting the PC's output device or a virtual audio device; not implemented.
* Only the *default* render device is captured (process loopback captures all render endpoints mixed for non-excluded processes).
* DRM-protected playback that Windows excludes from capture stays silent; this is intended and not bypassed.

## Linux capture
* Captures the monitor of the **default output** (`@DEFAULT_MONITOR@`) through `libpulse-simple.so.0`, loaded at runtime. Works with PulseAudio and with PipeWire via `pipewire-pulse` (default on current Ubuntu/Fedora). Without either, "Share this device's audio" shows an error; JACK-only / bare ALSA setups are not supported.
* The monitor **includes TailSONcale's own playback** (Pulse has no per-process exclusion). Do not play received audio on the same Linux machine while sharing it, or it echoes back to the sender. The status line warns about this.
* Changing the default output while sharing is not followed until sharing is toggled off/on.
* Tested only in CI (headless PulseAudio, null sink + 440 Hz tone); not yet on a real desktop session with PipeWire.
* Upstream SonoBus provides the Linux receive side; the TailSONcale simple screen on Linux has only been compiled, not looked at.

## Networking
* After approving a pending device, the *sender* has to press **Connect** again (approval does not auto-accept the original attempt).
* Auto-reconnect, network-change detection and sleep/resume handling: Phase 2 (not implemented).
* `tailscale status` is polled every 10 s while the simple screen is visible; no polling otherwise.
* Approval is keyed by Tailscale IP. Tailscale IPs are stable per device but change if a device is removed and re-added to the tailnet.
* Port 11000 must be free. If taken, SonoBus binds the next free port and peers must use `ip:port` — the Devices tab only connects to 11000.

## Audio
* Total latency is dominated by the jitter buffer (250 ms default; 150 / 80 ms presets, set on the listening device) plus Bluetooth (~150–250 ms for A2DP); the Bluetooth part is outside TailSONcale. Lower presets can drop out on weak Wi-Fi; the buffer then grows automatically and shrinks back after 10 s without drops.
* PCM 16-bit stereo 48 kHz ≈ 1.6 Mbit/s per stream. Over a DERP relay or mobile data choose Opus (≥128 kbps/ch).

## UI
* The simple main screen (default) is an overlay on top of the SonoBus editor; **Advanced** shows the full SonoBus UI, **Simple view** returns. The choice is remembered. The hidden SonoBus UI still runs its update timers underneath (small CPU cost).
* Dark theme only; no light theme / toggle yet. Separate settings and statistics screens are not done — **Audio** opens the SonoBus audio settings panel.
* The current output device name is not shown on the simple screen yet.
* System tray, start with Windows, close-to-background: Phase 2.

## Testing gaps
See `docs/TESTING.md` — the Windows→Android→Galaxy Buds path was verified by the user on real hardware (works, ~700 ms end-to-end latency). Long-run, screen-off, multi-sender and network-change tests are still open.
