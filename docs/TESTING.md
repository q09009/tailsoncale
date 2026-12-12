# Testing

Results below are **actual results** from 2026-12-08 on the development PC (Windows 11 Pro build 26300, Tailscale running, 9 tailnet peers). Targets that could not be tested are listed as such.

## Automated

`build\TailSONcaleTests_artefacts\Release\TailSONcaleTests.exe` — **PASS, 9 groups / 42 checks, 0 failures**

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
* Wi-Fi change, Tailscale down/up, earbud disconnect/reconnect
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
