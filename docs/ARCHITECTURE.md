# TailSONcale architecture

```
 Windows sender                                         Android receiver
 ┌──────────────────────────────┐                       ┌──────────────────────────────┐
 │ apps (browser, Spotify, ...) │                       │                              │
 │        │ render             │                       │                              │
 │        ▼                     │                       │                              │
 │ WASAPI process loopback      │                       │                              │
 │ (excludes TailSONcale itself)│                       │                              │
 │        │ capture thread      │                       │                              │
 │        ▼                     │                       │                              │
 │ CaptureFifo (drift control)  │                       │                              │
 │        │ audio callback      │   UDP 11000 inside    │                              │
 │        ▼                     │   the WireGuard tunnel │                              │
 │ SonobusAudioProcessor        │──── (Tailscale) ─────▶│ AOO sink: jitter buffer 250ms│
 │  input group (stereo)        │   PCM16 / Opus        │  reorder, resend, resample   │
 │  → AOO source per peer       │                       │        ▼                     │
 └──────────────────────────────┘                       │ per-peer gain/mute → mix     │
                                                        │        ▼                     │
                                                        │ Oboe/AAudio → Bluetooth A2DP │
                                                        └──────────────────────────────┘
```

Every instance can send and receive. Multiple senders are mixed by the existing SonoBus per-peer mixer.

## Components

| Component | File | Notes |
|---|---|---|
| Audio engine | `Source/SonobusPluginProcessor.*` (upstream) | unchanged core; hooks marked `TailSONcale` |
| System capture | `Source/tailsoncale/SystemAudioCapture.*` | WASAPI loopback thread, event driven, OS does format/SRC conversion (`AUTOCONVERTPCM`) to the engine sample rate |
| Capture → callback bridge | `Source/tailsoncale/CaptureFifo.h` | lock-free SPSC ring. Capture runs on the *render* device clock, the callback on the *selected* device clock; a smoothed proportional controller varies the read ratio by ≤ ±0.2 % (linear interpolation) to hold ~40 ms + one audio block of fill — no block drops, no clicks |
| Tailscale | `Source/tailsoncale/TailscaleStatus.*` | runs the installed client's `tailscale status --json`; reports backend state, peers, online, *direct* (`CurAddr` set) vs *relay (DERP)*; MagicDNS via normal `getaddrinfo` |
| Approval | `SonobusAudioProcessor::{is,add,remove}ApprovedAddress`, `getPendingApprovalAddresses` | allow-list in `GlobalState.xml`. With "only accept approved devices" on (default) a direct invite from an unknown address is ignored and listed as pending |
| Auto-reconnect | `Source/tailsoncale/AutoReconnect.*` (pure policy) + `SonobusAudioProcessor::tsAutoReconnectTick` (1 s message-thread timer) | per-address `auto` flag on the approved entry (set by Connect, cleared by Disconnect/Revoke). Each peer records when it last answered a SonoBus ping (`tsLastHeardMs`), counts returns after ≥ 7 s silence (`tsResumeCount`) and whether the aoo session is up (`tsSessionUp`). The policy turns that into invite (with backoff) / drop-then-reinvite / nothing |
| UI | `Source/tailsoncale/SimpleMainView.*` (default overlay over the SonoBus editor; **Advanced** ↔ **Simple view**) and `TailnetView.*` (its Devices tab) | Tailscale state, capture toggle, per-peer volume/mute/disconnect + live stats, approvals, master volume, device list, connect, manual add |

| Device roles / presence | `Source/tailsoncale/Presence.*` (pure: claims, presence table, join decision) + `SonobusAudioProcessor::tsRolesTick` (1 s, after auto-reconnect) and `tsHandlePresence` (network thread) | every 3 s the app sends `/sb/tsq` (OSC, JSON string) from its SonoBus UDP socket to known tailnet devices (tailscale status peers, presence table, approved addresses); TailSONcale instances answer `/sb/tsr`. The output holds a claim (wall-clock ms, random device id); any device seeing a newer claim than its own steps down. A joined device picks the fresh device answering as output with the newest claim, connects to it with the normal SonoBus invite + approval path, and marks it auto-reconnect. While output or joined, audio is sent only to the join target |

## Key decisions

* **No VPN code.** Tailscale provides addressing, NAT traversal and WireGuard encryption; TailSONcale only talks UDP to `100.x.y.z:11000`. No API keys, no control-plane calls.
* **No central server.** SonoBus' group server is not used; peers connect directly by Tailscale IP / MagicDNS name.
* **Fixed port 11000** in the standalone app so a device is addressable by name alone (configurable via SonoBus' "use specific UDP port").
* **Music first defaults**: PCM 16-bit, 250 ms jitter buffer, buffer mode *Auto* (grows one audio block on dropouts, shrinks back after 10 s without drops, never below the chosen value `tsBufferFloorMs`). The simple screen's **Delay** choice (250 / 150 / 80 ms) sets this value on the listening device via `SonobusAudioProcessor::setReceiveBufferMs`. Effects (EQ, gate, compressor) are off by default as in upstream.
* **Feedback-loop prevention**: process loopback in *exclude target process tree* mode — audio TailSONcale plays is never re-captured. Fallback endpoint loopback (pre-2004 Windows) cannot exclude it; the UI shows a warning.
* **Captured audio replaces the hardware input** and is never monitored locally (it is already audible on the PC). Microphone capture is therefore not active while sharing system audio.
* **Upstream mergeability**: new code in its own folder; upstream files edited minimally.

## Threads

| Thread | Work |
|---|---|
| capture thread (Windows) | `GetBuffer` loop, int16→float if needed, `CaptureFifo::write` |
| audio callback | `CaptureFifo::read` → input buffer → existing SonoBus pipeline |
| SonoBus send/recv threads | upstream (AOO network I/O) |
| message thread | UI; Tailscale CLI and DNS run on short-lived background threads |
