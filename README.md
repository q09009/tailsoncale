# TailSONcale

**One tailnet. One headset. All your devices.**

TailSONcale streams the system audio of your computers over your own [Tailscale](https://tailscale.com/) network to the device your headphones are connected to. Example: Galaxy Buds paired with your phone, music playing on your desktop — you hear it on the Buds without re-pairing anything.

It is a free, GPL-licensed fork of [SonoBus](https://github.com/sonosaurus/sonobus) (base: 1.7.2) and reuses its audio engine (AOO transport, PCM/Opus, jitter buffer, packet-loss handling, per-peer mixing).

* No accounts, no ads, no subscriptions, no telemetry, no central server.
* Audio goes device-to-device inside your tailnet (WireGuard-encrypted by Tailscale).
* Devices must be **approved** before they can connect.

## Status: Phase 1 MVP (early)

| | Windows 10/11 | Android |
|---|---|---|
| Share system audio | ✅ WASAPI loopback (does not re-capture its own output) | 🟨 Android 10+ media/game audio of apps that allow capture (consent each time; not yet verified on a phone) |
| Receive & play (incl. Bluetooth) | ✅ | ✅ verified (Windows → Android → Galaxy Buds) |
| Tailnet device list | ✅ via `tailscale status` | manual IP / MagicDNS name |

Read [docs/KNOWN_LIMITATIONS.md](docs/KNOWN_LIMITATIONS.md) before use, and [docs/TESTING.md](docs/TESTING.md) for what has and has not been tested.

## Quick start

1. Install Tailscale on every device and log in to the same tailnet.
2. Install TailSONcale on every device. It listens on UDP **11000** (tailnet addresses only for the device-role messages).
3. On the device you listen on (e.g. the phone with the earbuds) tick **Use this device as the output**. Only one device is the output; turning it on elsewhere moves it.
4. On every computer (or Android 10+ phone) you want to hear, press **Join** (a phone asks for screen/audio capture consent). The output asks once *"X wants to join"* → **Allow**. From then on it is automatic, also after restarts.
5. Play music on the joined computers.

The home screen lists the devices on your tailnet with their role (Output / Joined / TailSONcale open / Online / Offline). On the output, joined devices get a volume slider and mute. **Settings** has manual add by IP / MagicDNS name, approvals, auto-reconnect, audio settings and **Advanced** (the full SonoBus mixer).

Defaults are tuned for music: stereo 48 kHz, PCM 16-bit, 250 ms jitter buffer that grows on dropouts. Choose Opus (128–256 kbps/ch) when the link is a DERP relay or mobile data.

## Docs

* [Build](docs/BUILD.md) · [Architecture](docs/ARCHITECTURE.md) · [Upstream analysis](docs/UPSTREAM_ANALYSIS.md) · [Roadmap](docs/ROADMAP.md) · [Testing](docs/TESTING.md) · [Known limitations](docs/KNOWN_LIMITATIONS.md)
* Original SonoBus README: [docs/SONOBUS_README.md](docs/SONOBUS_README.md)

## License

GPL-3.0-or-later with the SonoBus app-store exception (`LICENSE`, `LICENSE_EXCEPTION`). Third-party components: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
TailSONcale is not affiliated with Tailscale Inc. or Sonosaurus LLC. "Tailscale" is a trademark of Tailscale Inc.
