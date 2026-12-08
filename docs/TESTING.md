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

## Not tested (no hardware available)

* Windows → Android phone → Bluetooth earbuds end to end
* Android screen off playback, Doze
* 8 h continuous playback, memory leak over time
* 2+ PCs sending simultaneously
* Wi-Fi change, Tailscale down/up, earbud disconnect/reconnect
* packet loss / jitter injection (e.g. with `clumsy` on Windows)

## Manual test procedure (Phase 1 MVP)

Prereqs: Tailscale logged in on PC and phone, same tailnet; phone paired with Bluetooth earbuds.

1. PC: run TailSONcale (`SonoBus.exe`). Audio settings: output = any device, sample rate 48 kHz.
2. Phone: install `app-debug_-debug.apk`, open, allow microphone permission prompt (required by SonoBus' audio engine to open the duplex stream; mic is not sent). Set output to the Bluetooth device if not default.
3. Phone: tap **Tailnet**, note "this device" is *not* shown (no CLI on Android) — read the phone's Tailscale IP in the Tailscale app.
4. PC: **Tailnet** → the phone appears in the device list (from `tailscale status`) → **Connect**.
5. Phone: **Tailnet** → "Wants to connect: <pc>" → **Approve**.
6. PC: press **Connect** again. Expected: peer appears in the main SonoBus view on both devices.
7. PC: **Tailnet** → tick **Share this computer's system audio**. Label shows `WASAPI process loopback (excludes TailSONcale) | audio playing` once something plays.
8. Play music on the PC (YouTube, Spotify). Expected: audible on the earbuds after ~0.3–0.6 s; PC speakers keep playing too (Local + Remote — see KNOWN_LIMITATIONS).
9. Turn the phone screen off for 10 min. Expected: no dropouts (foreground notification "TailSONcale" visible).
10. In the main view check the phone peer's jitter buffer / drop counters; record values.
11. Feedback check: on the PC also receive audio from the phone (phone mic is off by default — use a second PC instead) and verify the received audio is **not** sent back (peak meter of the send stays at the music level).

Report results by copying this table into an issue with pass/fail and notes.
