// SPDX-License-Identifier: GPLv3-or-later
#include "AutoReconnect.h"

namespace tailsoncale {

ReconnectPolicy::Action ReconnectPolicy::tryInvite (State& st, double nowMs)
{
    if (nowMs < st.nextTryMs) return Action::None;
    st.nextTryMs = nowMs + st.backoffMs;
    st.backoffMs = juce::jmin (st.backoffMs * 2.0, maxBackoffMs);
    return Action::Invite;
}

void ReconnectPolicy::resetBackoff()
{
    for (auto& s : states) { s.second.backoffMs = minBackoffMs; s.second.nextTryMs = 0; }
}

ReconnectPolicy::Action ReconnectPolicy::update (const juce::String& address, const Observation& obs, double nowMs)
{
    auto& st = states[address];

    if (! obs.exists)
    {
        st.phase = Phase::Idle;
        st.seenInitialised = false;
        return tryInvite (st, nowMs);
    }

    if (! st.seenInitialised) { st.seenResume = obs.resumeCount; st.seenInitialised = true; }

    if (obs.resumeCount != st.seenResume)
    {
        // the device went silent and answers again (sleep, app restart, network change): its old
        // session may be gone. Random delay so two devices that both reconnect do not collide.
        st.seenResume = obs.resumeCount;
        st.phase = Phase::WaitDisconnect;
        st.resumeDetectedMs = nowMs;
        st.phaseAtMs = nowMs + 500.0 + rng.nextDouble() * (maxJitterMs - 500.0);
    }

    switch (st.phase)
    {
        case Phase::WaitDisconnect:
            if (nowMs < st.phaseAtMs) return Action::None;
            if (obs.sessionUp && obs.sessionUpMs > st.resumeDetectedMs - freshSessionWindowMs)
            {
                // the other side re-established it in the meantime
                st.phase = Phase::Idle;
                st.backoffMs = minBackoffMs;
                return Action::None;
            }
            st.phase = Phase::WaitInvite;
            st.phaseAtMs = nowMs + reinviteDelayMs;
            return Action::Disconnect;

        case Phase::WaitInvite:
            if (nowMs < st.phaseAtMs) return Action::None;
            st.phase = Phase::Idle;
            st.nextTryMs = 0;
            st.backoffMs = minBackoffMs;
            return tryInvite (st, nowMs);

        case Phase::Idle:
            break;
    }

    if (obs.sessionUp) { st.backoffMs = minBackoffMs; return Action::None; }
    // unreachable: pings keep probing; a resume will trigger the reconnect
    if (! obs.reachable) return Action::None;
    // reachable but not accepted yet (e.g. waiting for approval on the other device)
    return tryInvite (st, nowMs);
}

} // namespace tailsoncale
