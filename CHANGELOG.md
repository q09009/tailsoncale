# Changelog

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
