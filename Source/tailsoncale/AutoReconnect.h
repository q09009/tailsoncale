// SPDX-License-Identifier: GPLv3-or-later
// TailSONcale - auto-reconnect policy. Pure logic (no engine, no network), driven by a timer with
// observations of the engine's peers; returns what to do for each remembered device.

#pragma once

#include <JuceHeader.h>
#include <map>

namespace tailsoncale {

class ReconnectPolicy
{
public:
    enum class Action { None, Invite, Disconnect };

    /** What the engine currently knows about the peer for one address. */
    struct Observation
    {
        bool exists = false;          // a peer object for this address exists
        bool sessionUp = false;       // the other side accepted our invite or invited us
        double sessionUpMs = 0;       // when sessionUp last became true
        bool reachable = false;       // answered a ping recently
        uint32_t resumeCount = 0;     // increments each time the peer answers again after a silent gap
    };

    static constexpr double minBackoffMs = 2000.0;
    static constexpr double maxBackoffMs = 60000.0;
    static constexpr double reinviteDelayMs = 1500.0;   // between dropping a stale session and inviting again
    static constexpr double maxJitterMs = 3000.0;
    // a session that came up this shortly before the resume was noticed is already the new one
    // (the other device may re-invite before our next ping is answered; pings go every 2 s)
    static constexpr double freshSessionWindowMs = 3000.0;
    /** no ping answer for this long = the device went away */
    static constexpr double silentGapMs = 7000.0;

    explicit ReconnectPolicy (juce::int64 randomSeed = juce::Random::getSystemRandom().nextInt64()) : rng (randomSeed)
    {
        // juce::Random's first outputs are strongly correlated for nearby seeds
        for (int i = 0; i < 4; ++i) rng.nextInt();
    }

    Action update (const juce::String& address, const Observation& obs, double nowMs);

    /** forget timing state for an address (user disconnected / revoked) */
    void forget (const juce::String& address) { states.erase (address); }
    /** retry soon, e.g. after a network change */
    void resetBackoff();

private:
    enum class Phase { Idle, WaitDisconnect, WaitInvite };
    struct State
    {
        Phase phase = Phase::Idle;
        double phaseAtMs = 0;
        double resumeDetectedMs = 0;
        double nextTryMs = 0;
        double backoffMs = minBackoffMs;
        uint32_t seenResume = 0;
        bool seenInitialised = false;
    };

    Action tryInvite (State& st, double nowMs);

    std::map<juce::String, State> states;
    juce::Random rng;
};

} // namespace tailsoncale
