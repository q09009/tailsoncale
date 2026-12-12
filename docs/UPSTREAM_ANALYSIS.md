# Upstream analysis — SonoBus

| Item | Value |
|---|---|
| Upstream | https://github.com/sonosaurus/sonobus |
| Base version | **1.7.2** (latest release, published 2023-12-11) |
| Base commit | `35f1062dab196b9838a4bb529c4bf6592b7f5987` (= upstream `main` HEAD as of 2026-12-08) |
| License | GPL-3.0-or-later + GPL §7 app-store exception (`LICENSE_EXCEPTION`) |

TailSONcale keeps the upstream tree layout unchanged so that `git merge` of future upstream tags stays easy. New code lives in `Source/tailsoncale/` and `tests/`; edits to upstream files are small and marked with `TailSONcale` comments (`git grep -n TailSONcale`).

## Project structure

| Path | Content |
|---|---|
| `Source/SonobusPluginProcessor.*` | The whole engine (≈9.8k lines): AOO sources/sinks per peer, mixing, effects, recording, state. One `AudioProcessor`; standalone app and plugins share it. |
| `Source/SonobusPluginEditor.*` | Main UI (≈6k lines), JUCE components |
| `Source/SonoStandaloneFilterApp.cpp`, `SonoStandaloneFilterWindow.h` | Custom standalone wrapper (device setup, tray-less window) |
| `Source/ConnectView.*` | Group/server connect UI, plus *direct connect* by host:port |
| `Source/ChannelGroup.*` | Per-input/per-peer channel groups, effects chain |
| `Source/android/` | Java activity + `SonoBusService` (foreground service) and JNI glue |
| `deps/aoo` | **AOO (Audio over OSC)** 1.0-b — network audio library: sources, sinks, codec, resend, time DLL, server/client for group discovery |
| `deps/juce` | JUCE 7.x (`deps/juce`), also a top-level `JUCE/` copy |
| `deps/ff_meters` | level meters |
| `deps/windows`, `deps/android`, `deps/mac` | prebuilt Opus static libraries + headers |
| `mobile/` | Projucer project + generated Android/iOS builds |

## Build system

* Desktop: CMake (`CMakeLists.txt`), `juce_add_plugin` → `SonoBus_Standalone`, VST3, (AU/AAX optional). Windows build previously **required** the Steinberg ASIO SDK at `../asiosdk`; TailSONcale makes it optional (WASAPI only when absent).
* Android: Projucer `mobile/SonoBusMobile.jucer` → generated Gradle + CMake in `mobile/Builds/Android` (committed).
* Dependencies: Opus (prebuilt), JUCE, AOO, oscpack, md5 (all vendored).

## Feature map: reuse / modify / new

| Area | Where (upstream) | Decision |
|---|---|---|
| Platform audio I/O | JUCE `AudioDeviceManager` (WASAPI, Oboe/OpenSL on Android, CoreAudio, ALSA/JACK) | **Reuse** |
| PCM 16/24/32f and Opus 16–256 kbps/ch | `deps/aoo/lib/src/codec_pcm.cpp`, `codec_opus.cpp`; formats list in `SonobusAudioProcessor::initFormats` | **Reuse**; default changed to PCM 16-bit |
| Transport (UDP, OSC framed) | AOO source/sink, `SonobusAudioProcessor::initializeAoo`, one UDP socket | **Reuse**; standalone binds fixed port 11000 |
| Direct P2P | `connectRemotePeer(host, port)`; invites handled in `handleAooSinkEvent` (`AOO_INVITE_EVENT`) | **Reuse + modify**: approval check added for direct invites |
| Group/server connection | AOO net client + `aoo.sonobus.net` public server | **Not used** by TailSONcale (no central server). Still present for upstream compatibility. |
| Multi-stream mixing | per-peer sinks mixed in `processBlock` with per-peer gain/pan/mute | **Reuse** (that is "Phase 2 multi-sender" for free) |
| Jitter buffer | AOO sink buffer + SonoBus auto-netbuf logic (`AutoNetBufferMode`) | **Reuse**; default 250 ms + *Auto* mode with a user floor (`tsBufferFloorMs`) |
| Packet loss / reordering | AOO sink reorder + resend (`aoo_opt_resend_*`), drop stats per peer | **Reuse** |
| Clock drift between peers | AOO time DLL + `aoo_opt_dynamic_resampling` | **Reuse** |
| Sample-rate conversion | AOO sink resampling | **Reuse** |
| System audio capture | — not present (input = audio device input only) | **New**: `Source/tailsoncale/SystemAudioCapture.*` (WASAPI loopback) |
| Feedback loop protection | — | **New**: process loopback excludes TailSONcale's process tree |
| Tailscale integration | — | **New**: `TailscaleStatus` (CLI `status --json`), MagicDNS resolve |
| Device approval | IP *block* list exists (`isAddressBlocked`) | **New**: allow-list + pending list in `GlobalState.xml` |
| Android background | `SonoBusService` foreground service, notification | **Reuse**; androidx removed (platform `Notification.Builder`) |
| Android system audio capture | Manifest has `allowAudioPlaybackCapture`, but no MediaProjection capture | **Not yet** (Phase 2+) |
| Stats (bitrate, jitter buffer, drops, latency) | per-peer stats already measured (`getRemotePeerActualBufferTime`, drop counters, ping) | **Reuse** in later UI |
| UI | music-collaboration UI | **Modify gradually**: Phase 1 adds a *Tailnet* panel; full redesign is later |
| Auto updater | `AutoUpdater.cpp` checks sonobus.net | To be **disabled** for TailSONcale builds (later; it only runs when user enables it) |

## License notes

* SonoBus: GPL-3.0-or-later with §7 app-store exception — TailSONcale stays GPL-3.0-or-later.
* JUCE 7: used under its GPL-3 option.
* AOO: GPL-3.0. Opus: BSD-3-Clause. oscpack: MIT-like. md5: public domain / zlib-like. See `THIRD_PARTY_NOTICES.md`.
* Steinberg ASIO SDK is *not* bundled; builds without it by default.
