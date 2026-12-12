// SPDX-License-Identifier: GPLv3-or-later
// TailSONcale unit tests + optional hardware smoke test.
//   TailSONcaleTests                 -> unit tests (no audio hardware, no network)
//   TailSONcaleTests --capture-smoke -> starts real system audio capture for 3 s and reports
//                                       (add --expect-signal to fail when only silence was captured)

#include <JuceHeader.h>
#include "../Source/tailsoncale/CaptureFifo.h"
#include "../Source/tailsoncale/TailscaleStatus.h"
#include "../Source/tailsoncale/SystemAudioCapture.h"

using namespace tailsoncale;

class CaptureFifoTests : public juce::UnitTest
{
public:
    CaptureFifoTests() : juce::UnitTest ("CaptureFifo", "TailSONcale") {}

    void runTest() override
    {
        beginTest ("silence until primed, then passes audio through at ratio ~1");
        {
            CaptureFifo f;
            f.prepare (48000, 2400, 512);
            std::vector<float> L (512), R (512);
            expect (! f.read (L.data(), R.data(), 512));
            expectEquals (L[0], 0.0f);

            std::vector<float> in (4800 * 2);
            for (int i = 0; i < 4800; ++i) { in[(size_t) i * 2] = (float) i; in[(size_t) i * 2 + 1] = (float) -i; }
            f.write (in.data(), 4800);
            expect (f.read (L.data(), R.data(), 512));
            expectWithinAbsoluteError (L[1] - L[0], 1.0f, 0.01f);
            expectWithinAbsoluteError (R[0], -L[0], 1.0e-4f);
        }

        beginTest ("long run with drifting producer keeps fill bounded and never underruns");
        {
            // producer runs 0.1 % fast (1000 ppm, far worse than real crystals ~50 ppm)
            CaptureFifo f;
            const int block = 480, target = 2400;
            f.prepare (48000, target, block);
            std::vector<float> in (block * 2 * 2, 0.25f), L (block), R (block);
            double owed = 0.0;
            int minFill = 1 << 30, maxFill = 0;
            for (int i = 0; i < 20000; ++i) { // 200 s of audio at 48 kHz
                owed += block * 1.001;
                const int n = (int) owed; owed -= n;
                f.write (in.data(), n);
                f.read (L.data(), R.data(), block);
                if (i > 2000) { minFill = juce::jmin (minFill, f.getNumReady()); maxFill = juce::jmax (maxFill, f.getNumReady()); }
            }
            expectEquals (f.getUnderrunCount(), 0);
            expectEquals (f.getOverrunCount(), 0);
            expect (maxFill < target * 3, "fill grew unbounded: " + juce::String (maxFill));
            expect (minFill > 0, "fill hit zero");
            expect (f.getCurrentRatio() > 1.0 && f.getCurrentRatio() <= 1.0 + CaptureFifo::maxRatioDev + 1e-9);
        }

        beginTest ("slow producer is tracked too");
        {
            CaptureFifo f;
            const int block = 480, target = 2400;
            f.prepare (48000, target, block);
            std::vector<float> in (block * 2 * 2, 0.25f), L (block), R (block);
            double owed = 0.0;
            for (int i = 0; i < 20000; ++i) {
                owed += block * 0.9995;
                const int n = (int) owed; owed -= n;
                f.write (in.data(), n);
                f.read (L.data(), R.data(), block);
            }
            expectEquals (f.getUnderrunCount(), 0);
            expect (f.getCurrentRatio() < 1.0);
        }

        beginTest ("underrun yields silence and re-primes");
        {
            CaptureFifo f;
            f.prepare (4800, 960, 480);
            std::vector<float> in (960 * 2, 0.5f), L (480), R (480);
            f.write (in.data(), 960);
            expect (f.read (L.data(), R.data(), 480));
            expect (! f.read (L.data(), R.data(), 480)); // not enough left (needs lookahead)
            expectEquals (L[10], 0.0f);
            expectEquals (f.getUnderrunCount(), 1);
        }

        beginTest ("writer drops excess instead of corrupting when full");
        {
            CaptureFifo f;
            f.prepare (1000, 100, 64);
            std::vector<float> in (5000 * 2, 0.1f);
            f.write (in.data(), 5000);
            expect (f.getNumReady() <= 999);
            expectEquals (f.getOverrunCount(), 1);
        }
    }
};

class TailscaleStatusTests : public juce::UnitTest
{
public:
    TailscaleStatusTests() : juce::UnitTest ("TailscaleStatus", "TailSONcale") {}

    void runTest() override
    {
        beginTest ("parse tailscale status --json");
        {
            // shape taken from `tailscale status --json` (trimmed)
            const char* json = R"({
              "Version": "1.76.1", "BackendState": "Running", "MagicDNSSuffix": "tail1234.ts.net",
              "Self": { "HostName": "desktop", "DNSName": "desktop.tail1234.ts.net.", "OS": "windows",
                        "TailscaleIPs": ["fd7a:115c:a1e0::1", "100.101.102.103"], "Online": true },
              "Peer": {
                "nodekey:aaa": { "HostName": "galaxy-s24", "DNSName": "galaxy-s24.tail1234.ts.net.", "OS": "android",
                                 "TailscaleIPs": ["100.64.0.5", "fd7a:115c:a1e0::5"], "Online": true, "Active": true,
                                 "CurAddr": "192.168.0.23:41641", "Relay": "tok" },
                "nodekey:bbb": { "HostName": "laptop", "DNSName": "laptop.tail1234.ts.net.", "OS": "windows",
                                 "TailscaleIPs": ["100.64.0.9"], "Online": true, "Active": true, "CurAddr": "", "Relay": "fra" },
                "nodekey:ccc": { "HostName": "old-tablet", "TailscaleIPs": ["100.64.0.7"], "Online": false }
              }
            })";
            auto st = TailscaleStatus::parseStatusJson (json);
            expect (st.available);
            expect (st.isRunning());
            expectEquals (st.magicDnsSuffix, juce::String ("tail1234.ts.net"));
            expectEquals (st.self.primaryIp(), juce::String ("100.101.102.103")); // IPv4 preferred
            expectEquals (st.self.dnsName, juce::String ("desktop.tail1234.ts.net"));
            expectEquals (st.peers.size(), 3);
            expectEquals (st.peers[0].hostName, juce::String ("galaxy-s24")); // online first, then by name
            expectEquals (st.peers[0].connectionType(), juce::String ("direct"));
            expectEquals (st.peers[1].hostName, juce::String ("laptop"));
            expectEquals (st.peers[1].connectionType(), juce::String ("relay (DERP fra)"));
            expectEquals (st.peers[2].hostName, juce::String ("old-tablet"));
            expect (! st.peers[2].online);
            expectEquals (st.peers[2].connectionType(), juce::String ("idle"));
        }

        beginTest ("garbage input is reported, not crashed on");
        {
            auto st = TailscaleStatus::parseStatusJson ("tailscale: not running");
            expect (! st.available);
            expect (st.error.isNotEmpty());
            expect (! st.isRunning());
        }

        beginTest ("tailscale address ranges");
        {
            expect (TailscaleStatus::isTailscaleAddress ("100.64.0.1"));
            expect (TailscaleStatus::isTailscaleAddress ("100.127.255.254"));
            expect (! TailscaleStatus::isTailscaleAddress ("100.128.0.1"));
            expect (! TailscaleStatus::isTailscaleAddress ("192.168.0.1"));
            expect (TailscaleStatus::isTailscaleAddress ("fd7a:115c:a1e0::abcd"));
            expect (! TailscaleStatus::isTailscaleAddress ("100.64.x.1"));
        }

        beginTest ("resolveHost passes numeric addresses through");
        {
            expectEquals (TailscaleStatus::resolveHost ("100.64.0.5"), juce::String ("100.64.0.5"));
            expect (TailscaleStatus::resolveHost ("localhost").isNotEmpty());
        }
    }
};

static CaptureFifoTests captureFifoTests;
static TailscaleStatusTests tailscaleStatusTests;

static int captureSmoke (bool expectSignal)
{
    juce::ScopedJuceInitialiser_GUI init;
    SystemAudioCapture cap;
    if (! SystemAudioCapture::isSupported()) { std::printf ("capture not supported on this platform\n"); return 2; }
    cap.start (48000.0, 512);
    std::vector<float> L (480), R (480);
    int produced = 0; float peak = 0.0f;
    for (int i = 0; i < 300; ++i) { // ~3 s, read like an audio callback would
        juce::Thread::sleep (10);
        if (cap.read (L.data(), R.data(), 480)) {
            ++produced;
            for (int s = 0; s < 480; ++s) peak = juce::jmax (peak, std::abs (L[(size_t) s]), std::abs (R[(size_t) s]));
        }
    }
    std::printf ("mode: %s\nerror: %s\nblocks with captured audio: %d/300\npeak: %.4f\nunderruns: %d\ndrift ratio: %.6f\n",
                 cap.getModeDescription().toRawUTF8(), cap.getLastError().toRawUTF8(), produced, peak,
                 cap.getUnderrunCount(), cap.getDriftRatio());
    // with --expect-signal (something is known to be playing, e.g. in CI) silence counts as failure
    const bool ok = cap.getMode() != SystemAudioCapture::Mode::None && (! expectSignal || (produced > 0 && peak > 0.01f));
    cap.stop();
    return ok ? 0 : 1;
}

int main (int argc, char** argv)
{
    if (argc > 1 && juce::String (argv[1]) == "--capture-smoke")
        return captureSmoke (argc > 2 && juce::String (argv[2]) == "--expect-signal");

    juce::ScopedJuceInitialiser_GUI init;
    struct Runner : juce::UnitTestRunner {
        void logMessage (const juce::String& m) override { std::printf ("%s\n", m.toRawUTF8()); }
    } runner;
    runner.setAssertOnFailure (false);
    runner.runTestsInCategory ("TailSONcale");
    int failures = 0;
    int passes = 0;
    for (int i = 0; i < runner.getNumResults(); ++i) {
        failures += runner.getResult (i)->failures;
        passes += runner.getResult (i)->passes;
    }
    std::printf ("\n%d test groups, %d checks passed\n", runner.getNumResults(), passes);
    if (runner.getNumResults() == 0) failures = 1;
    std::printf ("\n%s: %d failure(s)\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? 0 : 1;
}
