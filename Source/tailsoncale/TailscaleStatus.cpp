// SPDX-License-Identifier: GPLv3-or-later
#include "TailscaleStatus.h"

#if JUCE_WINDOWS
 #include <winsock2.h>
 #include <ws2tcpip.h>
#else
 #include <sys/types.h>
 #include <sys/socket.h>
 #include <netdb.h>
 #include <arpa/inet.h>
#endif

namespace tailsoncale {

static TailnetPeer parsePeer (const juce::var& v)
{
    TailnetPeer p;
    p.hostName = v.getProperty ("HostName", {}).toString();
    p.dnsName  = v.getProperty ("DNSName", {}).toString().trimCharactersAtEnd (".");
    p.os       = v.getProperty ("OS", {}).toString();
    p.online   = (bool) v.getProperty ("Online", false);
    p.active   = (bool) v.getProperty ("Active", false);
    p.curAddr  = v.getProperty ("CurAddr", {}).toString();
    p.relay    = v.getProperty ("Relay", {}).toString();

    juce::StringArray v4, v6;
    if (auto* arr = v.getProperty ("TailscaleIPs", {}).getArray())
        for (auto& ip : *arr) {
            auto s = ip.toString();
            (s.containsChar (':') ? v6 : v4).add (s);
        }
    p.ips.addArray (v4);
    p.ips.addArray (v6);
    return p;
}

TailnetStatus TailscaleStatus::parseStatusJson (const juce::String& json)
{
    TailnetStatus st;
    juce::var root;
    auto res = juce::JSON::parse (json, root);
    if (res.failed() || ! root.isObject()) {
        st.error = "could not parse tailscale status output";
        return st;
    }

    st.available = true;
    st.backendState = root.getProperty ("BackendState", {}).toString();
    st.magicDnsSuffix = root.getProperty ("MagicDNSSuffix", {}).toString();

    auto self = root.getProperty ("Self", {});
    if (self.isObject()) st.self = parsePeer (self);

    if (auto* obj = root.getProperty ("Peer", {}).getDynamicObject()) {
        for (auto& prop : obj->getProperties())
            st.peers.add (parsePeer (prop.value));
    }

    std::sort (st.peers.begin(), st.peers.end(), [] (const TailnetPeer& a, const TailnetPeer& b) {
        if (a.online != b.online) return a.online;
        return a.hostName.compareIgnoreCase (b.hostName) < 0;
    });
    return st;
}

juce::String TailscaleStatus::findCli()
{
   #if JUCE_WINDOWS
    for (auto& base : { juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory),
                        juce::File ("C:\\Program Files") })
    {
        auto f = base.getChildFile ("Tailscale").getChildFile ("tailscale.exe");
        if (f.existsAsFile()) return f.getFullPathName();
    }
    return {};
   #elif JUCE_MAC
    for (auto path : { "/Applications/Tailscale.app/Contents/MacOS/Tailscale", "/usr/local/bin/tailscale", "/opt/homebrew/bin/tailscale" })
        if (juce::File (path).existsAsFile()) return path;
    return {};
   #elif JUCE_LINUX
    for (auto path : { "/usr/bin/tailscale", "/usr/local/bin/tailscale", "/snap/bin/tailscale" })
        if (juce::File (path).existsAsFile()) return path;
    return {};
   #else
    return {}; // Android / iOS: no CLI available to apps
   #endif
}

TailnetStatus TailscaleStatus::query (int timeoutMs)
{
    TailnetStatus st;
    auto cli = findCli();
    if (cli.isEmpty()) {
        st.error = "Tailscale CLI not found - add devices by Tailscale IP or MagicDNS name";
        return st;
    }

    juce::ChildProcess proc;
    if (! proc.start (juce::StringArray { cli, "status", "--json" }, juce::ChildProcess::wantStdOut)) {
        st.error = "could not run tailscale CLI";
        return st;
    }
    auto out = proc.readAllProcessOutput();
    if (! proc.waitForProcessToFinish (timeoutMs)) {
        proc.kill();
        st.error = "tailscale CLI timed out";
        return st;
    }
    return parseStatusJson (out);
}

bool TailscaleStatus::isTailscaleAddress (const juce::String& ip)
{
    if (ip.startsWithIgnoreCase ("fd7a:115c:a1e0:")) return true;
    juce::StringArray parts;
    parts.addTokens (ip, ".", {});
    if (parts.size() != 4) return false;
    for (auto& s : parts) if (! s.containsOnly ("0123456789") || s.isEmpty()) return false;
    const int a = parts[0].getIntValue(), b = parts[1].getIntValue();
    return a == 100 && b >= 64 && b <= 127;
}

juce::String TailscaleStatus::resolveHost (const juce::String& hostIn)
{
    auto host = hostIn.trim().trimCharactersAtEnd (".");
    if (host.isEmpty()) return {};
    if (host.containsOnly ("0123456789.") || host.containsChar (':')) return host;

   #if JUCE_WINDOWS
    WSADATA wsa; WSAStartup (MAKEWORD (2, 2), &wsa);
   #endif
    addrinfo hints {};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo* res = nullptr;
    juce::String v4, v6;
    if (getaddrinfo (host.toRawUTF8(), nullptr, &hints, &res) == 0) {
        for (auto* p = res; p != nullptr; p = p->ai_next) {
            char buf[INET6_ADDRSTRLEN] = {};
            if (p->ai_family == AF_INET && v4.isEmpty()) {
                inet_ntop (AF_INET, &((sockaddr_in*) p->ai_addr)->sin_addr, buf, sizeof (buf));
                v4 = buf;
            } else if (p->ai_family == AF_INET6 && v6.isEmpty()) {
                inet_ntop (AF_INET6, &((sockaddr_in6*) p->ai_addr)->sin6_addr, buf, sizeof (buf));
                v6 = buf;
            }
        }
        freeaddrinfo (res);
    }
   #if JUCE_WINDOWS
    WSACleanup();
   #endif
    return v4.isNotEmpty() ? v4 : v6;
}

} // namespace tailsoncale
