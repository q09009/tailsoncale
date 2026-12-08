// SPDX-License-Identifier: GPLv3-or-later
// TailSONcale - read-only view of the local Tailscale client state.
//
// Uses the official `tailscale status --json` CLI of the already-installed Tailscale client.
// No API keys, no control-plane access, nothing is sent anywhere. If the CLI is unavailable
// (Android, iOS, sandboxed installs), the user can still add devices by Tailscale IP or MagicDNS name.

#pragma once

#include <JuceHeader.h>

namespace tailsoncale {

struct TailnetPeer
{
    ::juce::String hostName;      // e.g. "galaxy-s24"
    ::juce::String dnsName;       // MagicDNS FQDN without trailing dot, e.g. "galaxy-s24.tail1234.ts.net"
    ::juce::String os;
    ::juce::StringArray ips;      // Tailscale IPs, IPv4 first when available
    bool online = false;
    bool active = false;        // has recent traffic through tailscaled
    ::juce::String curAddr;       // non-empty => direct connection (ip:port)
    ::juce::String relay;         // home DERP region code

    ::juce::String primaryIp() const { return ips.isEmpty() ? ::juce::String() : ips[0]; }

    /** "direct", "relay (DERP xxx)" or "idle" - only what tailscaled reports, nothing inferred */
    ::juce::String connectionType() const
    {
        if (curAddr.isNotEmpty()) return "direct";
        if (active && relay.isNotEmpty()) return "relay (DERP " + relay + ")";
        return "idle";
    }
};

struct TailnetStatus
{
    bool available = false;     // CLI found and returned parseable JSON
    ::juce::String error;
    ::juce::String backendState;  // "Running", "Stopped", "NeedsLogin", ...
    ::juce::String magicDnsSuffix;
    TailnetPeer self;
    ::juce::Array<TailnetPeer> peers;

    bool isRunning() const { return available && backendState == "Running"; }
};

class TailscaleStatus
{
public:
    /** Parse the JSON printed by `tailscale status --json`. Pure function - unit tested. */
    static TailnetStatus parseStatusJson (const ::juce::String& json);

    /** Locate the tailscale CLI. Empty if not found. */
    static ::juce::String findCli();

    /** Run the CLI (blocking, max timeoutMs). Call from a background thread. */
    static TailnetStatus query (int timeoutMs = 3000);

    /** true if the address is inside Tailscale's CGNAT range 100.64.0.0/10 or the fd7a:115c:a1e0::/48 ULA */
    static bool isTailscaleAddress (const ::juce::String& ip);

    /** Resolve a MagicDNS / host name to a numeric address (IPv4 preferred). Returns input if already numeric. Blocking. */
    static ::juce::String resolveHost (const ::juce::String& host);
};

} // namespace tailsoncale
