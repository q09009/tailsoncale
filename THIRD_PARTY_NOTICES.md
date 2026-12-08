# Third-party notices

TailSONcale is distributed under GPL-3.0-or-later (see `LICENSE` and `LICENSE_EXCEPTION`). It contains:

| Component | Location | License |
|---|---|---|
| SonoBus — Copyright (C) Jesse Chappell / Sonosaurus LLC | whole tree (upstream base 1.7.2) | GPL-3.0-or-later + §7 app-store exception |
| JUCE — Raw Material Software | `deps/juce`, `JUCE` | used under GPL-3.0 (JUCE 7 dual license) |
| AOO (Audio over OSC) — Christof Ressi, Winfried Ritsch | `deps/aoo` | GPL-3.0 (`deps/aoo/LICENSE`) |
| oscpack — Ross Bencina | `deps/aoo/deps/oscpack` | MIT-style (`deps/aoo/deps/oscpack/LICENSE`) |
| MD5 — Alexander Peslyak | `deps/aoo/deps/md5` | public domain / permissive (see file header) |
| Opus — Xiph.Org and contributors | prebuilt in `deps/windows`, `deps/android`, `deps/mac` | BSD-3-Clause |
| ff_meters — Foleys Finest Audio | `deps/ff_meters` | BSD-3-Clause |
| MVerb — Martin Eastwood | `Source/MVerb.h` | GPL-3.0 |
| zita-rev1 (Faust port) — Fons Adriaensen | `Source/zitaRev.h` | GPL-3.0 |
| Faust-generated compressor/expander/limiter/EQ | `Source/faust*.h` | GPL / STK-4.3 per header |
| DejaVu Sans font | `Source/DejaVuSans.ttf` | Bitstream Vera / DejaVu license |
| Go Noto Kurrent font | `Source/GoNotoKurrent-Regular.ttf` | SIL OFL 1.1 |

Not bundled: Steinberg ASIO SDK (optional build input), Tailscale (separately installed; TailSONcale only invokes its CLI).

Check each component's own license file for the full text; this table is a summary.
