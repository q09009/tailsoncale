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
| Share system audio | ✅ WASAPI loopback (does not re-capture its own output) | ⬜ planned |
| Receive & play (incl. Bluetooth) | ✅ | ✅ built, not yet verified on a phone |
| Tailnet device list | ✅ via `tailscale status` | manual IP / MagicDNS name |

Read [docs/KNOWN_LIMITATIONS.md](docs/KNOWN_LIMITATIONS.md) before use, and [docs/TESTING.md](docs/TESTING.md) for what has and has not been tested.

## Quick start

1. Install Tailscale on every device and log in to the same tailnet.
2. Install TailSONcale on the computer (sender) and the phone (receiver). It listens on UDP **11000**.
3. On the computer open the **Devices** tab → pick the phone → **Connect**.
4. On the phone **Home** shows the request → **Approve** the computer. Press **Connect** on the computer again.
5. On the computer tick **Share this device's audio** on **Home**. Play music.

The simple screen shows each connected device with its volume, mute and live stats. **Advanced** opens the full SonoBus mixer.

Defaults are tuned for music: stereo 48 kHz, PCM 16-bit, 250 ms jitter buffer that grows on dropouts. Choose Opus (128–256 kbps/ch) when the link is a DERP relay or mobile data.

## Docs

* [Build](docs/BUILD.md) · [Architecture](docs/ARCHITECTURE.md) · [Upstream analysis](docs/UPSTREAM_ANALYSIS.md) · [Roadmap](docs/ROADMAP.md) · [Testing](docs/TESTING.md) · [Known limitations](docs/KNOWN_LIMITATIONS.md)
* Original SonoBus README: [docs/SONOBUS_README.md](docs/SONOBUS_README.md)

## License

GPL-3.0-or-later with the SonoBus app-store exception (`LICENSE`, `LICENSE_EXCEPTION`). Third-party components: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
TailSONcale is not affiliated with Tailscale Inc. or Sonosaurus LLC. "Tailscale" is a trademark of Tailscale Inc.
