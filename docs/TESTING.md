# Testing

Results below are **actual results** from 2026-12-08 on the development PC (Windows 11 Pro build 26300, Tailscale running, 9 tailnet peers). Targets that could not be tested are listed as such.

## Automated

`build\TailSONcaleTests_artefacts\Release\TailSONcaleTests.exe` — **PASS, 20 groups / 509 checks, 0 failures** (2026-12-13, incl. auto-reconnect policy and device roles)

| Test | What it proves |
|---|---|
| CaptureFifo: priming | silence until target fill, then sample-accurate pass-through |
| CaptureFifo: fast producer (+1000 ppm, 200 s simulated) | no underrun/overrun, fill bounded, ratio > 1 and ≤ 1.002 |
| CaptureFifo: slow producer (−500 ppm) | no underrun, ratio < 1 |
| CaptureFifo: underrun | outputs silence, counts, re-primes (no stutter loop) |
| CaptureFifo: overflow | writer drops excess, never corrupts |
| TailscaleStatus: JSON | Running state, self/peers, IPv4 preferred, online-first sort, direct vs DERP vs idle |
| TailscaleStatus: garbage | error reported, no crash |
| Address ranges | 100.64.0.0/10 and fd7a:115c:a1e0::/48 |
| ReconnectPolicy (7 cases) | invite backoff 2→4→8 s … capped at 60 s; nothing while up or unreachable; re-invite while reachable-but-not-accepted, backoff reset after success; after a silent gap: jittered drop (0.5–3 s), ≥ 1.5 s pause, re-invite; no drop if the other side already reconnected; jitter differs per device |

Windows build with auto-reconnect: app launches and runs 10 s without crash; Android debug APK builds. Reconnect behaviour itself is **not tested on real devices** — use the procedure below.

## Device roles manual test (output / Join)

Status: **not tested on real devices.** Unit tests: `PresenceTests` (JSON round trip, staleness, claims + clock skew, join decision). Windows: app launches, the home screen lists the tailnet devices from `tailscale status` (seen 2026-12-13).

Needs two Windows PCs (A, B) and the phone (P), all on the tailnet, TailSONcale running everywhere.
1. P: tick **Use this device as the output**. A, B: the home list shows P as *Output* within ~5 s.
2. A: press **Join**. P shows *"A wants to join"* → **Allow**. A shows *Sending to P*; music on A plays on P. P's list shows A *Joined - playing* with volume/mute.
3. B: **Join** → Allow on P. Both play mixed on P. Volume/mute per device on P work.
4. Restart the app on A: it rejoins P without a popup. Reboot P: A and B reconnect when P is back.
5. A: tick output. P steps down (checkbox clears within ~5 s); B moves to A (popup on A once). A's own Join is turned off.
6. A: untick output. B shows *Joined - waiting for an output device*; ticking output on P again brings B back to P.
7. P: **Deny** a new device C: no popup again for C until P restarts; C is listed in Settings → pending.
8. Leave on A: P's list shows A as *TailSONcale open*; no audio from A.

## Android capture manual test (phone → PC)

Status: **tested by the user on a real phone (2026-12-13), steps 1–4.** Audio from Instagram, a music player and Blue Archive played on the PC. The YouTube app and Minecraft stayed silent (likely `ALLOW_CAPTURE_BY_SYSTEM`: the built-in system screen recorder does capture the YouTube app — see `KNOWN_LIMITATIONS.md`; a third-party recorder gets no internal audio from it either). Steps 5–9 and the Android 14 whole-screen consent are not yet recorded.

Needs a PC and an Android 10+ phone on the tailnet, TailSONcale running on both.
1. PC: tick **Use this device as the output**.
2. Phone: press **Join**. Allow the microphone permission (first time), then **Start now** in the system *recording/casting* dialog.
3. PC: **Allow** the phone in the join popup. Phone shows *Sending to PC*.
4. Play music in YouTube Music / Spotify / a local player on the phone; it plays on the PC. Note which apps stay silent (they opt out — expected).
5. Phone screen off for 10 min: audio keeps playing on the PC.
6. Decline the system dialog on a new Join: the phone leaves Join and shows *Screen/audio capture consent was declined*.
7. While sharing, tap *stop sharing* in the status bar: the phone leaves Join with *Sharing was stopped from the system*.
8. Untick output on the PC and tick it on the phone: phone capture stops (system casting indicator disappears).
9. Android 9 device (if available): Join is disabled.

## Auto-reconnect manual test

On the PC press **Connect** for the phone once (the phone approves). Then, for each case, note how long until audio is back:

1. **PC sleep → wake**: expect *Offline - will reconnect* during sleep and audio back within ~5–10 s after wake.
2. **Phone app killed and reopened**: PC row shows *Offline* after ~7 s, audio returns ~1–5 s after the app is open again (approval is remembered on the phone).
3. **Phone app killed and reopened within 5 s**: known gap — may stay silent; record the result.
4. **Phone Wi-Fi → mobile data** (or another Wi-Fi): audio back after the interruption.
5. **Tailscale off for 30 s on either device, then on**: same.
6. **Pending approval**: remove the PC from the phone's approved list, press Connect on the PC, approve on the phone — audio should start without pressing Connect again.
7. **Disconnect (×) on the PC**: the device must *not* come back. **Mute**: must stay muted.
8. Turn *Reconnect automatically* off in Devices, repeat 2: no reconnect.

## Hardware smoke tests (done)

| Test | Result |
|---|---|
| `TailSONcaleTests.exe --capture-smoke` while a 440 Hz tone (amplitude 3000/32768) plays via another process | mode **WASAPI process loopback (excludes TailSONcale)**, 293/300 blocks with audio, peak **0.0916** (= 3000/32768 expected), 0 underruns |
| `tailscale status --json` on this PC | BackendState Running, 9 peers parsed |
| Original SonoBus 1.7.2 build (before changes) | builds after making ASIO optional |
| TailSONcale `SonoBus.exe` launch | runs 8 s without crash, 64 MB working set, bound UDP **11000** |
| Android debug + release APK build | success (Gradle 8.14.3 / AGP 8.13 / NDK 27) |
| Android launch on emulator (API 36) | **not run** — the AVD has a lock-screen PIN, the user profile stayed locked |

## Real-device result (user report, 2026-12-12)

| Test | Result |
|---|---|
| Windows PC → Android phone → Galaxy Buds, music playback | **works** — no crackle, dropouts or pops reported |
| End-to-end latency (YouTube latency test video, by ear) | **~700 ms** — above the 0.3–0.6 s estimate. Causes found: ~85 ms extra capture queue, buffer mode that only grew. Fixed in the "Lower latency" change; re-measure with each Delay preset (set on the phone) and note dropouts |

## Simple main screen (2026-12-12)

| Test | Result |
|---|---|
| Windows build + launch, simple screen shown by default | renders: Tailscale state, share toggle, send quality (PCM 16 bit · 48 kHz), empty device list, master volume |
| Devices tab, Advanced ↔ Simple view switching, peer rows with live peers | **not checked visually** (needs interaction with real peers; see manual steps below) |
| Android APK with simple screen | builds (arm64-v8a + x86_64); **not run on a phone yet** |

## Linux (CI, 2026-12-12, GitHub Actions ubuntu-24.04)

| Test | Result |
|---|---|
| Build `SonoBus_Standalone` + `TailSONcaleTests` (GCC) | success, first try |
| Unit tests | **PASS, 9 groups / 42 checks** |
| `--capture-smoke --expect-signal` with headless PulseAudio, null sink as default, `module-sine` 440 Hz | mode **PulseAudio/PipeWire monitor**, peak **0.50**, 0 underruns, drift ratio 1.0007, 97/300 blocks with audio (audio started late in the 3 s window on the CI VM; cause not investigated) |
| Real desktop (PipeWire), Linux → Android playback | **not tested** |

Manual Linux sender check: build per `docs/BUILD.md`, play music, run `--capture-smoke` (expect a non-zero peak), then start `sonobus`, enable *Share this device's audio* and connect to the phone as in the Windows procedure below. Do not play the phone's stream back on the Linux machine (it would be re-captured).

## Not tested (no hardware available)

* Android screen off playback, Doze
* 8 h continuous playback, memory leak over time
* 2+ PCs sending simultaneously
* Wi-Fi change, Tailscale down/up, sleep/resume, app restart (auto-reconnect), earbud disconnect/reconnect
* packet loss / jitter injection (e.g. with `clumsy` on Windows)

## Manual test procedure (Phase 1 MVP)

Prereqs: Tailscale logged in on PC and phone, same tailnet; phone paired with Bluetooth earbuds.

1. PC: run TailSONcale (`SonoBus.exe`). Audio settings: output = any device, sample rate 48 kHz.
2. Phone: install `app-debug_-debug.apk`, open, allow microphone permission prompt (required by SonoBus' audio engine to open the duplex stream; mic is not sent). Set output to the Bluetooth device if not default.
3. Phone: open the **Devices** tab, note "this device" is *not* shown (no CLI on Android) — read the phone's Tailscale IP in the Tailscale app.
4. PC: **Devices** → the phone appears in the device list (from `tailscale status`) → **Connect**.
5. Phone: **Home** shows "Wants to connect: <pc>" → **Approve**.
6. PC: press **Connect** again. Expected: the peer appears under *Connected devices* on **Home** on both devices, with volume / Mute / Disconnect.
7. PC: **Home** → tick **Share this device's audio**. Status shows `Sharing - playing` once something plays.
8. Play music on the PC (YouTube, Spotify). Expected: audible on the earbuds after ~0.3–0.6 s; PC speakers keep playing too (Local + Remote — see KNOWN_LIMITATIONS).
9. Turn the phone screen off for 10 min. Expected: no dropouts (foreground notification "TailSONcale" visible).
10. On **Home** check the peer's detail line (codec, measured kbps, buffer ms, drops); record values. **Advanced** opens the full SonoBus mixer, **Simple view** returns.
11. Feedback check: on the PC also receive audio from the phone (phone mic is off by default — use a second PC instead) and verify the received audio is **not** sent back (peak meter of the send stays at the music level).

Report results by copying this table into an issue with pass/fail and notes.
