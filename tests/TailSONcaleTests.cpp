// SPDX-License-Identifier: GPLv3-or-later
// TailSONcale unit tests + optional hardware smoke test.
//   TailSONcaleTests                 -> unit tests (no audio hardware, no network)
//   TailSONcaleTests --capture-smoke -> starts real system audio capture for 3 s and reports
//                                       (add --expect-signal to fail when only silence was captured)

#include <JuceHeader.h>
#include "../Source/tailsoncale/CaptureFifo.h"
#include "../Source/tailsoncale/TailscaleStatus.h"
#include "../Source/tailsoncale/SystemAudioCapture.h"
#include "../Source/tailsoncale/AutoReconnect.h"
#include "../Source/tailsoncale/Presence.h"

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

class ReconnectPolicyTests : public juce::UnitTest
{
public:
    ReconnectPolicyTests() : juce::UnitTest ("ReconnectPolicy", "TailSONcale") {}

    using P = tailsoncale::ReconnectPolicy;
    using A = P::Action;

    static P::Observation up (double sinceMs, uint32_t resume = 0)
    {
        P::Observation o; o.exists = true; o.sessionUp = true; o.sessionUpMs = sinceMs; o.reachable = true; o.resumeCount = resume;
        return o;
    }

    void runTest() override
    {
        const juce::String addr ("100.64.0.5");

        beginTest ("missing peer is invited with exponential backoff capped at 60 s");
        {
            P p (1);
            P::Observation none;
            juce::Array<double> inviteTimes;
            for (double t = 0; t <= 300000; t += 1000)
                if (p.update (addr, none, t) == A::Invite) inviteTimes.add (t);
            expect (inviteTimes.size() >= 6);
            expectEquals (inviteTimes[0], 0.0);
            expectEquals (inviteTimes[1], 2000.0);
            expectEquals (inviteTimes[2], 6000.0);   // +4 s
            expectEquals (inviteTimes[3], 14000.0);  // +8 s
            for (int i = 1; i < inviteTimes.size(); ++i)
                expect (inviteTimes[i] - inviteTimes[i - 1] <= P::maxBackoffMs);
            expectEquals (inviteTimes.getLast() - inviteTimes[inviteTimes.size() - 2], P::maxBackoffMs);
        }

        beginTest ("established session needs nothing; unreachable peer is left to the pings");
        {
            P p (2);
            for (double t = 0; t < 60000; t += 1000)
                expect (p.update (addr, up (0), t) == A::None);
            P::Observation gone = up (0); gone.reachable = false;
            for (double t = 60000; t < 200000; t += 1000)
                expect (p.update (addr, gone, t) == A::None);
        }

        beginTest ("reachable but not accepted (e.g. waiting for approval) is re-invited with backoff");
        {
            P p (3);
            P::Observation o; o.exists = true; o.reachable = true;
            int invites = 0;
            for (double t = 0; t < 30000; t += 1000)
                if (p.update (addr, o, t) == A::Invite) ++invites;
            expect (invites >= 3 && invites <= 5, juce::String (invites));
            // accepted -> stops, and backoff restarts from the minimum next time
            for (double t = 30000; t < 40000; t += 1000)
                expect (p.update (addr, up (30000), t) == A::None);
            expect (p.update (addr, o, 40000) == A::Invite);
            expect (p.update (addr, o, 41000) == A::None);
            expect (p.update (addr, o, 42000) == A::Invite);
        }

        beginTest ("resume after a silent gap: jittered drop, pause, then a fresh invite");
        {
            P p (4);
            expect (p.update (addr, up (0, 0), 0) == A::None);
            double disconnectAt = -1, inviteAt = -1;
            for (double t = 100000; t < 120000; t += 100)
            {
                auto obs = up (0, 1); // stale session from before the gap
                if (disconnectAt >= 0) { obs.sessionUp = false; }
                auto a = p.update (addr, obs, t);
                if (a == A::Disconnect) { expect (disconnectAt < 0); disconnectAt = t; }
                if (a == A::Invite) { inviteAt = t; break; }
            }
            expect (disconnectAt >= 100000 + 500 && disconnectAt <= 100000 + P::maxJitterMs + 100, juce::String (disconnectAt));
            expect (inviteAt - disconnectAt >= P::reinviteDelayMs, juce::String (inviteAt - disconnectAt));
        }

        beginTest ("resume but the other side already re-established the session: no drop");
        {
            P p (5);
            expect (p.update (addr, up (0, 0), 0) == A::None);
            for (double t = 100000; t < 110000; t += 100)
                expect (p.update (addr, up (100000 + 200, 1), t) == A::None); // came up after the resume
            P q (6);
            expect (q.update (addr, up (0, 0), 0) == A::None);
            for (double t = 100000; t < 110000; t += 100)
                expect (q.update (addr, up (100000 - 1000, 1), t) == A::None); // came up just before we noticed
        }

        beginTest ("jitter differs between devices");
        {
            juce::Array<double> drops;
            for (int seed = 10; seed < 20; ++seed)
            {
                P p (seed);
                p.update (addr, up (0, 0), 0);
                for (double t = 100000; t < 110000; t += 100)
                    if (p.update (addr, up (0, 1), t) == A::Disconnect) { drops.addIfNotAlreadyThere (t); break; }
            }
            expect (drops.size() > 1);
        }

        beginTest ("forget and resetBackoff");
        {
            P p (7);
            P::Observation none;
            expect (p.update (addr, none, 0) == A::Invite);
            expect (p.update (addr, none, 1000) == A::None);
            p.resetBackoff();
            expect (p.update (addr, none, 1000) == A::Invite);
            p.forget (addr);
            expect (p.update (addr, none, 1500) == A::Invite);
        }
    }
};

class PresenceTests : public juce::UnitTest
{
public:
    PresenceTests() : juce::UnitTest ("Presence", "TailSONcale") {}

    static PresenceInfo output (const char* name, juce::int64 dev, juce::int64 t)
    {
        PresenceInfo p;
        p.name = name; p.deviceId = dev; p.isOutput = true;
        p.claim = { t, dev };
        p.newestClaim = p.claim;
        return p;
    }

    void runTest() override
    {
        beginTest ("JSON round trip keeps every field, rejects garbage");
        {
            auto p = output ("galaxy-s24", 0x7123456789abcdefLL, 1765500000123LL);
            p.joined = false; p.canSend = true;
            PresenceInfo q;
            expect (PresenceInfo::fromJson (p.toJson(), q));
            expectEquals (q.name, p.name);
            expect (q.deviceId == p.deviceId);
            expect (q.isOutput && q.claim == p.claim && q.newestClaim == p.newestClaim && q.canSend && ! q.joined);

            expect (! PresenceInfo::fromJson ("not json", q));
            expect (! PresenceInfo::fromJson ("{\"name\":\"x\"}", q));   // no version
            PresenceInfo notOut;
            notOut.name = "pc"; notOut.claim = { 5, 1 };                  // stale claim while not output is dropped
            expect (PresenceInfo::fromJson (notOut.toJson(), q) && ! q.claim.isValid() && ! q.isOutput);
        }

        beginTest ("current output = fresh device with the newest claim");
        {
            PresenceTable t;
            expect (t.currentOutput (0).isEmpty());
            t.update ("100.1.1.1", output ("phone", 1, 1000), 0);
            t.update ("100.1.1.2", output ("laptop", 2, 2000), 0);
            PresenceInfo pc; pc.name = "pc";
            t.update ("100.1.1.3", pc, 0);
            expectEquals (t.currentOutput (5000), juce::String ("100.1.1.2"));
            t.update ("100.1.1.1", output ("phone", 1, 1000), 9000);
            expectEquals (t.currentOutput (12000), juce::String ("100.1.1.1"));   // laptop went stale
            expect (t.currentOutput (25000).isEmpty());
            expect (t.isRunning ("100.1.1.1", 12000) && ! t.isRunning ("100.1.1.2", 12000));
        }

        beginTest ("claims: newer claim wins, own claim never makes us step down, clock skew handled");
        {
            OutputClaim mine { 1000, 1 };
            expect (! shouldStepDown (mine, mine));
            expect (shouldStepDown (mine, { 1001, 2 }));
            expect (! shouldStepDown (mine, { 999, 2 }));
            expect (shouldStepDown (mine, { 1000, 2 }));      // same time: higher id wins
            expect (! shouldStepDown ({}, { 5000, 2 }));       // not output

            // our clock is behind a claim we already saw: new claim still wins
            auto c = makeOutputClaim (500, 7, { 1000, 1 });
            expect (c.newerThan ({ 1000, 1 }) && c.id == 7);
            expectEquals (makeOutputClaim (3000, 7, { 1000, 1 }).timeMs, (juce::int64) 3000);

            PresenceTable t;
            PresenceInfo gossip; gossip.name = "pc"; gossip.newestClaim = { 4000, 3 };
            t.update ("a", output ("phone", 1, 1000), 0);
            t.update ("b", gossip, 0);
            expect (t.newestClaim() == OutputClaim { 4000, 3 });
        }

        beginTest ("join decisions");
        {
            PresenceTable t;
            using K = JoinDecision::Kind;
            expect (decideJoin (true, false, {}, t, 0).kind == K::Stay);           // no output yet: wait
            expect (decideJoin (false, false, "x", t, 0).kind == K::Leave);
            expect (decideJoin (true, true, "x", t, 0).kind == K::Leave);          // became output

            t.update ("phone", output ("phone", 1, 1000), 0);
            auto d = decideJoin (true, false, {}, t, 1000);
            expect (d.kind == K::Switch && d.target == "phone");
            expect (decideJoin (true, false, "phone", t, 1000).kind == K::Stay);

            // output moves to the laptop
            t.update ("laptop", output ("laptop", 2, 2000), 2000);
            d = decideJoin (true, false, "phone", t, 2000);
            expect (d.kind == K::Switch && d.target == "laptop");

            // target offline (stale): keep it, auto-reconnect will bring it back
            PresenceTable t2;
            t2.update ("phone", output ("phone", 1, 1000), 0);
            expect (decideJoin (true, false, "phone", t2, 60000).kind == K::Stay);

            // target still running but no longer output
            PresenceInfo off; off.name = "phone";
            t2.update ("phone", off, 61000);
            expect (decideJoin (true, false, "phone", t2, 61000).kind == K::Leave);
        }
    }
};

static CaptureFifoTests captureFifoTests;
static TailscaleStatusTests tailscaleStatusTests;
static ReconnectPolicyTests reconnectPolicyTests;
static PresenceTests presenceTests;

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
