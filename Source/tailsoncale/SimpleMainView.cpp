// SPDX-License-Identifier: GPLv3-or-later
#include "SimpleMainView.h"
#include "TailnetView.h"
#include "../SonobusPluginProcessor.h"

namespace tailsoncale {

namespace {
    const juce::Colour bgColour       (0xff121417);
    const juce::Colour cardColour     (0xff1d2025);
    const juce::Colour textColour     (0xffe8eaed);
    const juce::Colour dimTextColour  (0xff9aa0a6);
    const juce::Colour accentColour   (0xff47b0f8);
    const juce::Colour okColour       (0xff3ecf8e);
    const juce::Colour warnColour     (0xfff2b84b);
    const juce::Colour offColour      (0xff5f6368);
    const juce::Colour mutedColour    (0xffd9534f);

    void styleLabel (juce::Label& l, float size, bool bold, juce::Colour c)
    {
        l.setFont (juce::Font (size, bold ? juce::Font::bold : juce::Font::plain));
        l.setColour (juce::Label::textColourId, c);
        l.setInterceptsMouseClicks (false, false);
        l.setMinimumHorizontalScale (0.75f);
    }

    void styleSlider (juce::Slider& s)
    {
        s.setRange (0.0, 2.0, 0.0);
        s.setSkewFactor (0.5);
        s.setDoubleClickReturnValue (true, 1.0);
        s.setScrollWheelEnabled (false);
        s.setColour (juce::Slider::trackColourId, accentColour);
        s.setColour (juce::Slider::thumbColourId, textColour);
        s.setColour (juce::Slider::backgroundColourId, juce::Colour (0xff3a3f46));
        s.textFromValueFunction = [] (double v) {
            return v <= 0.0001 ? juce::String ("-inf dB") : juce::String (juce::Decibels::gainToDecibels (v), 1) + " dB";
        };
        s.setPopupDisplayEnabled (true, false, nullptr);
    }

    void drawCard (juce::Graphics& g, juce::Rectangle<int> r)
    {
        g.setColour (cardColour);
        g.fillRoundedRectangle (r.toFloat(), 8.0f);
    }

    void drawDot (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour c)
    {
        g.setColour (c);
        g.fillEllipse (area.withSizeKeepingCentre (8, 8).toFloat());
    }

    juce::String normalizeIp (juce::String ip)
    {
        return ip.startsWithIgnoreCase ("::ffff:") ? ip.substring (7) : ip;
    }

    struct BufferPreset { int id; const char* name; int ms; };
    const BufferPreset receiveBufferPresets[] = { { 1, "Stable", 250 }, { 2, "Balanced", 150 }, { 3, "Low", 80 } };
}

//==============================================================================
SimpleMainView::SimpleMainView (SonobusAudioProcessor& p)
    : processor (p), hasTailscaleCli (TailscaleStatus::findCli().isNotEmpty())
{
    setOpaque (true);

    title.setText ("TailSONcale", juce::dontSendNotification);
    styleLabel (title, 20.0f, true, textColour);
    addAndMakeVisible (title);
    styleLabel (tsState, 13.0f, false, dimTextColour);
    addAndMakeVisible (tsState);

    settingsButton.onClick = [this] { showPage (page == Page::Home ? Page::Settings : Page::Home); };
    addAndMakeVisible (settingsButton);

    // ---- this device
    deviceTitle.setText (TRANS ("This device"), juce::dontSendNotification);
    styleLabel (deviceTitle, 15.0f, true, textColour);
    addAndMakeVisible (deviceTitle);
    styleLabel (deviceName, 13.0f, false, dimTextColour);
    deviceName.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (deviceName);

    outputToggle.setColour (juce::ToggleButton::textColourId, textColour);
    outputToggle.setColour (juce::ToggleButton::tickColourId, accentColour);
    outputToggle.setTooltip (TRANS ("Audio from devices that join is played here. Only one device on the tailnet is the output; "
                                    "turning this on makes the previous output step down."));
    outputToggle.onClick = [this] {
        processor.setOutputDevice (outputToggle.getToggleState());
        refreshAll();
    };
    addAndMakeVisible (outputToggle);

    joinButton.setColour (juce::TextButton::buttonColourId, accentColour.withAlpha (0.85f));
    joinButton.setColour (juce::TextButton::buttonOnColourId, mutedColour.withAlpha (0.85f));
    joinButton.setTooltip (TRANS ("Send this device's audio to the output device"));
    joinButton.onClick = [this] {
        processor.setJoined (! processor.isJoined());
        refreshAll();
    };
    addAndMakeVisible (joinButton);

    styleLabel (roleStatus, 13.0f, false, dimTextColour);
    addAndMakeVisible (roleStatus);
    styleLabel (qualityLabel, 12.0f, false, dimTextColour);
    addAndMakeVisible (qualityLabel);

    masterLabel.setText (TRANS ("Volume"), juce::dontSendNotification);
    styleLabel (masterLabel, 14.0f, true, textColour);
    addAndMakeVisible (masterLabel);
    styleSlider (masterSlider);
    masterSlider.setTooltip (TRANS ("Volume of everything played here"));
    addAndMakeVisible (masterSlider);
    masterMute.setClickingTogglesState (true);
    masterMute.setColour (juce::TextButton::buttonOnColourId, mutedColour);
    masterMute.setTooltip (TRANS ("Mute everything received from other devices"));
    addAndMakeVisible (masterMute);

    bufferLabel.setText (TRANS ("Delay"), juce::dontSendNotification);
    styleLabel (bufferLabel, 14.0f, true, textColour);
    addAndMakeVisible (bufferLabel);
    for (const auto& preset : receiveBufferPresets)
        bufferBox.addItem (TRANS (preset.name) + " - " + juce::String (preset.ms) + " ms", preset.id);
    bufferBox.setTooltip (TRANS ("Receive buffer. Smaller = less delay, but a weak Wi-Fi connection may cause dropouts. "
                                 "It grows by itself on dropouts and comes back once stable."));
    bufferBox.onChange = [this] {
        for (const auto& preset : receiveBufferPresets)
            if (preset.id == bufferBox.getSelectedId())
                processor.setReceiveBufferMs ((float) preset.ms);
        updateBufferBox();
    };
    addAndMakeVisible (bufferBox);

    auto& vts = processor.getValueTreeState();
    masterAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (vts, SonobusAudioProcessor::paramWet, masterSlider);
    masterMuteAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (vts, SonobusAudioProcessor::paramMainRecvMute, masterMute);

    // ---- devices
    devicesHeader.setText (TRANS ("Devices"), juce::dontSendNotification);
    styleLabel (devicesHeader, 15.0f, true, textColour);
    addAndMakeVisible (devicesHeader);
    styleLabel (emptyLabel, 13.0f, false, dimTextColour);
    emptyLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (emptyLabel);
    deviceViewport.setViewedComponent (&deviceContainer, false);
    deviceViewport.setScrollBarsShown (true, false);
    addAndMakeVisible (deviceViewport);

    // ---- settings page
    audioSettingsButton.setTooltip (TRANS ("Audio output device, sample rate and other settings"));
    audioSettingsButton.onClick = [this] { if (onShowSettings) onShowSettings(); };
    addChildComponent (audioSettingsButton);
    advancedButton.setTooltip (TRANS ("Show the full SonoBus mixer (codecs, buffers, effects, groups)"));
    advancedButton.onClick = [this] { if (onShowAdvanced) onShowAdvanced(); };
    addChildComponent (advancedButton);

    // ---- approval popup (on top of everything)
    styleLabel (approval.text, 16.0f, true, textColour);
    approval.text.setJustificationType (juce::Justification::centred);
    styleLabel (approval.hint, 13.0f, false, dimTextColour);
    approval.hint.setJustificationType (juce::Justification::centred);
    approval.allow.setColour (juce::TextButton::buttonColourId, okColour.withAlpha (0.8f));
    approval.allow.onClick = [this] {
        if (approvalAddress.isNotEmpty()) processor.approveJoinRequest (approvalAddress);
        approvalAddress.clear();
        updateApproval();
    };
    approval.deny.onClick = [this] {
        if (approvalAddress.isNotEmpty())
        {
            deniedThisSession.insert (approvalAddress);
            processor.clearPendingApproval (approvalAddress);
        }
        approvalAddress.clear();
        updateApproval();
    };
    for (auto* c : std::initializer_list<Component*> { &approval.text, &approval.hint, &approval.allow, &approval.deny })
        approval.addAndMakeVisible (c);
    addChildComponent (approval);

    showPage (Page::Home);
    refreshAll();
}

SimpleMainView::~SimpleMainView()
{
    stopTimer();
    masterAttachment.reset();
    masterMuteAttachment.reset();
}

void SimpleMainView::visibilityChanged()
{
    if (isVisible())
    {
        refreshAll();
        startTimerHz (4);
    }
    else
        stopTimer();
}

void SimpleMainView::timerCallback()
{
    refreshAll();
}

void SimpleMainView::refreshAll()
{
    status = processor.getTailnetStatus();
    updateHeader();
    updateThisDevice();
    if (page == Page::Home) updateDevices();
    updateApproval();
}

//==============================================================================
void SimpleMainView::paint (juce::Graphics& g)
{
    g.fillAll (bgColour);
    if (page == Page::Home)
        drawCard (g, deviceCardBounds);
    auto c = status.isRunning() ? okColour : (status.available ? warnColour : offColour);
    drawDot (g, tsState.getBounds().withWidth (12).translated (-14, 0), c);
}

void SimpleMainView::resized()
{
    auto r = getLocalBounds().reduced (12, 8);

    auto top = r.removeFromTop (34);
    settingsButton.setBounds (top.removeFromRight (84).reduced (0, 3));
    title.setBounds (top);

    auto st = r.removeFromTop (20);
    st.removeFromLeft (18);
    tsState.setBounds (st);
    r.removeFromTop (8);

    approval.setBounds (getLocalBounds().withSizeKeepingCentre (juce::jmin (getWidth() - 24, 420), 150));

    if (page == Page::Settings)
    {
        auto bottom = r.removeFromBottom (36);
        const int w = (bottom.getWidth() - 8) / 2;
        audioSettingsButton.setBounds (bottom.removeFromLeft (w));
        advancedButton.setBounds (bottom.removeFromRight (w));
        r.removeFromBottom (8);
        if (tailnetView) tailnetView->setBounds (r);
        return;
    }

    const bool output = processor.isOutputDevice();
    deviceCardBounds = r.removeFromTop (output ? 158 : (qualityLabel.getText().isNotEmpty() ? 154 : 136));
    {
        auto c = deviceCardBounds.reduced (12, 8);
        auto row = c.removeFromTop (24);
        deviceTitle.setBounds (row.removeFromLeft (110));
        deviceName.setBounds (row);
        outputToggle.setBounds (c.removeFromTop (30));
        c.removeFromTop (4);
        if (output)
        {
            roleStatus.setBounds (c.removeFromTop (22));
            c.removeFromTop (4);
            auto vol = c.removeFromTop (30);
            masterMute.setBounds (vol.removeFromRight (64));
            vol.removeFromRight (8);
            masterLabel.setBounds (vol.removeFromLeft (62));
            masterSlider.setBounds (vol);
            c.removeFromTop (6);
            auto buf = c.removeFromTop (28);
            bufferLabel.setBounds (buf.removeFromLeft (62));
            bufferBox.setBounds (buf.removeFromLeft (juce::jmin (220, buf.getWidth())));
        }
        else
        {
            joinButton.setBounds (c.removeFromTop (44));
            c.removeFromTop (4);
            roleStatus.setBounds (c.removeFromTop (22));
            qualityLabel.setBounds (c.removeFromTop (20));
        }
    }
    r.removeFromTop (10);

    devicesHeader.setBounds (r.removeFromTop (26));
    r.removeFromTop (4);
    deviceViewport.setBounds (r);
    emptyLabel.setBounds (r.withHeight (juce::jmin (r.getHeight(), 80)));

    const int w = deviceViewport.getMaximumVisibleWidth();
    int y = 0;
    for (auto* row : deviceRows)
    {
        const int h = row->hasControls ? 84 : 52;
        row->setBounds (0, y, w, h);
        y += h + 6;
    }
    deviceContainer.setSize (w, juce::jmax (1, y));
}

void SimpleMainView::showPage (Page p)
{
    page = p;
    const bool home = (p == Page::Home);
    settingsButton.setButtonText (home ? TRANS ("Settings") : TRANS ("Done"));

    for (auto* c : std::initializer_list<Component*> { &deviceTitle, &deviceName, &outputToggle, &joinButton, &roleStatus,
                                                         &qualityLabel, &masterLabel, &masterSlider, &masterMute, &bufferLabel,
                                                         &bufferBox, &devicesHeader, &emptyLabel, &deviceViewport })
        c->setVisible (home);

    if (! home && tailnetView == nullptr)
    {
        tailnetView = std::make_unique<TailnetView> (processor, true);
        addChildComponent (*tailnetView);
    }
    if (tailnetView) tailnetView->setVisible (! home);
    audioSettingsButton.setVisible (! home);
    advancedButton.setVisible (! home);

    if (home) { rowKeys.clear(); refreshAll(); }
    approval.toFront (false);
    resized();
    repaint();
}

//==============================================================================
void SimpleMainView::updateHeader()
{
    juce::String s;
    if (! hasTailscaleCli)
        s = TRANS ("Make sure the Tailscale app is connected on this device");
    else if (! status.available)
        s = status.error.isNotEmpty() ? TRANS ("Tailscale: not reachable ({error})").replace ("{error}", status.error) : TRANS ("Tailscale: checking...");
    else if (status.isRunning())
    {
        s = TRANS ("Tailscale connected");
        if (status.self.hostName.isNotEmpty())
            s << "  -  " << status.self.hostName << "  " << status.self.primaryIp();
    }
    else
        s = "Tailscale: " + status.backendState;
    if (tsState.getText() != s)
    {
        tsState.setText (s, juce::dontSendNotification);
        repaint();
    }
}

void SimpleMainView::updateBufferBox()
{
    const int ms = juce::roundToInt (processor.getReceiveBufferMs());
    int id = 0;
    for (const auto& preset : receiveBufferPresets)
        if (preset.ms == ms) id = preset.id;

    if (bufferBox.indexOfItemId (99) >= 0) bufferBox.changeItemText (99, TRANS ("Custom") + " - " + juce::String (ms) + " ms");
    else if (id == 0) bufferBox.addItem (TRANS ("Custom") + " - " + juce::String (ms) + " ms", 99);
    if (bufferBox.indexOfItemId (99) >= 0) bufferBox.setItemEnabled (99, false);
    bufferBox.setSelectedId (id != 0 ? id : 99, juce::dontSendNotification);
}

juce::String SimpleMainView::captureText() const
{
    const auto& cap = processor.getSystemAudioCapture();
    juce::String s;
    if (! cap.isRunning())
        s = TRANS ("starting capture...");
    else
        s = (cap.hasRecentSignal() ? TRANS ("audio playing") : TRANS ("silent"))
            + (cap.getMode() == SystemAudioCapture::Mode::EndpointLoopback ? " " + TRANS ("(fallback mode: may echo received audio)")
               : cap.getMode() == SystemAudioCapture::Mode::MonitorSource ? " " + TRANS ("(includes this device's playback)")
               : (cap.getMode() == SystemAudioCapture::Mode::AndroidPlaybackCapture && ! cap.hasRecentSignal())
                     ? " " + TRANS ("(some apps, e.g. the YouTube app, do not allow their audio to be shared)") : juce::String());
    auto err = cap.getLastError();
    if (err.isNotEmpty()) s << " - " << err;
    return s;
}

void SimpleMainView::updateThisDevice()
{
    deviceName.setText (processor.getDeviceName(), juce::dontSendNotification);

    const bool output = processor.isOutputDevice();
    const bool joined = processor.isJoined();
    const bool layoutChanged = outputToggle.getToggleState() != output || joinButton.isVisible() == output;
    outputToggle.setToggleState (output, juce::dontSendNotification);

    const bool home = page == Page::Home;
    for (auto* c : std::initializer_list<Component*> { &masterLabel, &masterSlider, &masterMute, &bufferLabel, &bufferBox })
        c->setVisible (home && output);
    joinButton.setVisible (home && ! output);
    qualityLabel.setVisible (home && ! output);

    juce::String s, q;
    if (output)
    {
        int playing = 0, joinedHere = 0;
        for (int i = 0; i < processor.getNumberRemotePeers(); ++i)
            if (processor.getRemotePeerConnected (i) && processor.getRemotePeerRecvAllow (i))
            {
                ++joinedHere;
                if (peerPlaying (i)) ++playing;
            }
        s = joinedHere == 0 ? TRANS ("Listening here - waiting for devices to join")
                            : TRANS ("Listening here - {n} device(s) connected, {p} playing")
                                  .replace ("{n}", juce::String (joinedHere)).replace ("{p}", juce::String (playing));
        updateBufferBox();
    }
    else
    {
        const bool canSend = SystemAudioCapture::isSupported();
        joinButton.setEnabled (canSend);
        joinButton.setButtonText (joined ? TRANS ("Leave") : TRANS ("Join"));
        joinButton.setToggleState (joined, juce::dontSendNotification);

        if (! canSend)
            s = TRANS ("Sending audio from this platform is not supported yet - you can use it as the output.");
        else if (! joined)
        {
            auto out = processor.getCurrentOutputAddress();
            s = out.isEmpty() ? TRANS ("No output device found yet - turn on output on the device you listen on")
                              : TRANS ("Press Join to play this device's audio on {name}").replace ("{name}", nameForAddress (out));
            const auto& cap = processor.getSystemAudioCapture();
            if (cap.hasFailed() && cap.getLastError().isNotEmpty())
                s << "\n" << cap.getLastError();
        }
        else
        {
            auto target = processor.getJoinTarget();
            if (target.isEmpty())
                s = TRANS ("Joined - waiting for an output device on the tailnet");
            else
            {
                const int idx = processor.findRemotePeerIndexByAddress (target);
                const auto name = nameForAddress (target);
                if (idx >= 0 && processor.getRemotePeerConnected (idx) && processor.getRemotePeerSendActive (idx))
                    s = TRANS ("Sending to {name}").replace ("{name}", name) + " - " + captureText();
                else
                    s = TRANS ("Connecting to {name}... (allow it on {name} if asked)").replace ("{name}", name);
            }
            q = TRANS ("Quality:") + " " + processor.getAudioCodeFormatName (processor.getDefaultAudioCodecFormat());
            if (processor.getSampleRate() > 0)
                q << "  -  " << juce::String (processor.getSampleRate() / 1000.0, 1) << " kHz " << TRANS ("stereo");
        }
    }
    roleStatus.setText (s, juce::dontSendNotification);
    const bool qualityChanged = qualityLabel.getText().isEmpty() != q.isEmpty();
    qualityLabel.setText (q, juce::dontSendNotification);

    if (layoutChanged || qualityChanged) { resized(); repaint(); }
}

//==============================================================================
juce::String SimpleMainView::nameForAddress (const juce::String& ip) const
{
    for (auto& e : processor.getPresenceEntries())
        if (e.address == ip && e.info.name.isNotEmpty()) return e.info.name;
    for (auto& peer : status.peers)
        if (peer.ips.contains (ip)) return peer.hostName;
    auto label = processor.getApprovedAddressLabel (ip);
    if (label.isNotEmpty()) return label;
    return ip;
}

juce::String SimpleMainView::peerAddress (int i) const
{
    juce::String host; int port = 0;
    if (processor.getRemotePeerAddressInfo (i, host, port)) return normalizeIp (host);
    return {};
}

bool SimpleMainView::peerPlaying (int i) const
{
    if (auto* meter = processor.getRemotePeerRecvMeterSource (i))
        for (int ch = 0; ch < meter->getNumChannels(); ++ch)
            if (meter->getRMSLevel (ch) > 0.0005f) return true;
    return false;
}

juce::Array<SimpleMainView::DeviceItem> SimpleMainView::collectDevices()
{
    std::map<juce::String, DeviceItem> items;
    juce::StringArray selfIps = status.self.ips;

    auto get = [&] (const juce::String& ip) -> DeviceItem& {
        auto& it = items[ip];
        if (it.address.isEmpty()) { it.address = ip; it.name = ip; it.order = 5; }
        return it;
    };

    std::map<juce::String, const TailnetPeer*> tailnetByIp;
    for (auto& peer : status.peers)
        if (peer.primaryIp().isNotEmpty())
        {
            auto& it = get (peer.primaryIp());
            it.name = peer.hostName;
            tailnetByIp[peer.primaryIp()] = &peer;
        }

    std::map<juce::String, SonobusAudioProcessor::PresenceEntry> presence;
    for (auto& e : processor.getPresenceEntries())
        if (! selfIps.contains (e.address))
        {
            auto& it = get (e.address);
            if (e.info.name.isNotEmpty()) it.name = e.info.name;
            presence[e.address] = e;
        }

    for (auto& ip : processor.getAllApprovedAddresses())
        if (! selfIps.contains (ip))
        {
            auto& it = get (ip);
            auto label = processor.getApprovedAddressLabel (ip);
            if (it.name == ip && label.isNotEmpty()) it.name = label;
        }

    for (int i = 0; i < processor.getNumberRemotePeers(); ++i)
    {
        auto ip = peerAddress (i);
        if (ip.isEmpty() || selfIps.contains (ip)) continue;
        auto& it = get (ip);
        it.peerIndex = i;
        auto user = processor.getRemotePeerUserName (i);
        if (it.name == ip && user.isNotEmpty()) it.name = user;
    }

    const bool iAmOutput = processor.isOutputDevice();
    const auto myTarget = processor.getJoinTarget();

    juce::Array<DeviceItem> out;
    for (auto& [ip, it] : items)
    {
        juce::StringArray parts;
        const int idx = it.peerIndex;
        const bool connected = idx >= 0 && processor.getRemotePeerConnected (idx) && ! processor.isRemotePeerReconnecting (idx);
        auto pit = presence.find (ip);
        const bool running = pit != presence.end() && pit->second.running;
        auto tit = tailnetByIp.find (ip);
        const TailnetPeer* tp = tit != tailnetByIp.end() ? tit->second : nullptr;

        if (running && pit->second.info.isOutput)
        {
            it.order = 0; it.dot = accentColour;
            parts.add (TRANS ("Output"));
            if (ip == myTarget) parts.add (connected ? TRANS ("receiving this device's audio") : TRANS ("connecting..."));
        }
        else if (running && pit->second.info.joined)
        {
            it.order = 1;
            parts.add (TRANS ("Joined"));
            if (iAmOutput && connected)
            {
                const bool muted = ! processor.getRemotePeerRecvAllow (idx);
                const bool playing = peerPlaying (idx);
                parts.add (muted ? TRANS ("muted") : (playing ? TRANS ("playing") : TRANS ("silent")));
                it.dot = muted ? mutedColour : (playing ? okColour : warnColour);
            }
            else
                it.dot = warnColour;
        }
        else if (running)
        {
            it.order = 2; it.dot = warnColour.withAlpha (0.6f);
            parts.add (TRANS ("TailSONcale open"));
        }
        else if (connected)
        {
            it.order = 2; it.dot = okColour;
            parts.add (TRANS ("Connected"));
        }
        else if (idx >= 0 && processor.isRemotePeerReconnecting (idx))
        {
            it.order = 3; it.dot = warnColour;
            parts.add (processor.getRemotePeerReachable (idx) ? TRANS ("Reconnecting...") : TRANS ("Offline - will reconnect"));
        }
        else if (tp != nullptr && tp->online)
        {
            it.order = 3; it.dot = offColour;
            parts.add (TRANS ("Online - TailSONcale not detected"));
        }
        else if (tp != nullptr)
        {
            it.order = 4; it.dot = offColour.withAlpha (0.5f);
            parts.add (TRANS ("Offline"));
        }
        else
        {
            it.order = 4; it.dot = offColour.withAlpha (0.5f);
            parts.add (TRANS ("Not seen"));
        }

        if (tp != nullptr && tp->online && tp->connectionType() != "idle")
            parts.add (tp->connectionType());
        if (connected && iAmOutput)
        {
            SonobusAudioProcessor::LatencyInfo li;
            if (processor.getRemotePeerLatencyInfo (idx, li) && li.pingMs > 0.0f)
                parts.add (TRANS ("ping") + " " + juce::String (juce::roundToInt (li.pingMs)) + " ms");
            parts.add (TRANS ("buffer") + " " + juce::String (juce::roundToInt (processor.getRemotePeerBufferTime (idx))) + " ms");
        }
        it.status = parts.joinIntoString ("  -  ");
        out.add (it);
    }

    std::stable_sort (out.begin(), out.end(), [] (const DeviceItem& a, const DeviceItem& b) {
        return a.order != b.order ? a.order < b.order : a.name.compareIgnoreCase (b.name) < 0;
    });
    return out;
}

void SimpleMainView::updateDevices()
{
    auto items = collectDevices();
    const bool iAmOutput = processor.isOutputDevice();

    juce::StringArray keys;
    for (auto& it : items)
        keys.add (it.address + "|" + juce::String (it.peerIndex) + "|" + ((iAmOutput && it.peerIndex >= 0) ? "c" : ""));

    if (keys != rowKeys)
    {
        rowKeys = keys;
        deviceRows.clear();
        Component::SafePointer<SimpleMainView> safe (this);
        for (auto& it : items)
        {
            auto* row = deviceRows.add (new DeviceRow());
            styleLabel (row->name, 14.5f, true, textColour);
            styleLabel (row->detail, 12.0f, false, dimTextColour);
            row->hasControls = iAmOutput && it.peerIndex >= 0;
            const int i = it.peerIndex;
            if (row->hasControls)
            {
                styleSlider (row->volume);
                row->volume.setTooltip (TRANS ("Volume of this device"));
                row->volume.onValueChange = [safe, i, row] {
                    if (safe != nullptr) safe->processor.setRemotePeerLevelGain (i, (float) row->volume.getValue());
                };
                row->mute.setClickingTogglesState (true);
                row->mute.setColour (juce::TextButton::buttonOnColourId, mutedColour);
                row->mute.setTooltip (TRANS ("Stop receiving audio from this device"));
                row->mute.onClick = [safe, i, row] {
                    if (safe == nullptr) return;
                    if (row->mute.getToggleState()) safe->processor.setRemotePeerRecvAllow (i, false);
                    else                            safe->processor.setRemotePeerRecvActive (i, true);
                };
                row->addAndMakeVisible (row->volume);
                row->addAndMakeVisible (row->mute);
            }
            row->addAndMakeVisible (row->name);
            row->addAndMakeVisible (row->detail);
            deviceContainer.addAndMakeVisible (row);
        }
        resized();
    }

    for (int k = 0; k < items.size() && k < deviceRows.size(); ++k)
    {
        auto& it = items.getReference (k);
        auto* row = deviceRows[k];
        row->name.setText (it.name, juce::dontSendNotification);
        row->detail.setText (it.status, juce::dontSendNotification);
        if (row->dot != it.dot) { row->dot = it.dot; row->repaint(); }
        if (row->hasControls)
        {
            if (! row->volume.isMouseButtonDown())
                row->volume.setValue (processor.getRemotePeerLevelGain (it.peerIndex), juce::dontSendNotification);
            row->mute.setToggleState (! processor.getRemotePeerRecvAllow (it.peerIndex), juce::dontSendNotification);
        }
    }

    if (items.isEmpty())
        emptyLabel.setText (hasTailscaleCli ? TRANS ("No other devices found on your tailnet.")
                                            : TRANS ("Devices appear here once they are found.\nAdd one by Tailscale IP or MagicDNS name in Settings."),
                            juce::dontSendNotification);
    emptyLabel.setVisible (page == Page::Home && items.isEmpty());
}

void SimpleMainView::updateApproval()
{
    if (approvalAddress.isEmpty())
    {
        for (auto& ip : processor.getPendingApprovalAddresses())
            if (deniedThisSession.count (ip) == 0) { approvalAddress = ip; break; }
        if (approvalAddress.isNotEmpty())
        {
            const auto name = nameForAddress (approvalAddress);
            approval.text.setText (TRANS ("{name} wants to join").replace ("{name}", name != approvalAddress ? name + " (" + approvalAddress + ")" : approvalAddress),
                                   juce::dontSendNotification);
            approval.hint.setText (TRANS ("Its audio will play on this device. You will only be asked once."), juce::dontSendNotification);
        }
    }
    else if (! processor.getPendingApprovalAddresses().contains (approvalAddress))
        approvalAddress.clear(); // approved or cleared elsewhere (Settings)

    const bool show = approvalAddress.isNotEmpty();
    if (approval.isVisible() != show)
    {
        approval.setVisible (show);
        if (show) approval.toFront (false);
    }
}

//==============================================================================
void SimpleMainView::DeviceRow::paint (juce::Graphics& g)
{
    drawCard (g, getLocalBounds());
    drawDot (g, getLocalBounds().reduced (10, 8).removeFromTop (22).removeFromLeft (10), dot);
}

void SimpleMainView::DeviceRow::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    auto top = r.removeFromTop (22);
    if (hasControls) mute.setBounds (top.removeFromRight (64));
    top.removeFromLeft (16);
    name.setBounds (top);
    detail.setBounds (r.removeFromTop (20).withTrimmedLeft (16));
    if (hasControls)
    {
        r.removeFromTop (2);
        volume.setBounds (r.withTrimmedLeft (12));
    }
}

void SimpleMainView::ApprovalPopup::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff2a2e35));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);
    g.setColour (accentColour.withAlpha (0.6f));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 10.0f, 1.0f);
}

void SimpleMainView::ApprovalPopup::resized()
{
    auto r = getLocalBounds().reduced (16, 12);
    text.setBounds (r.removeFromTop (32));
    hint.setBounds (r.removeFromTop (40));
    auto buttons = r.removeFromBottom (36).withSizeKeepingCentre (juce::jmin (r.getWidth(), 260), 36);
    deny.setBounds (buttons.removeFromLeft (120));
    allow.setBounds (buttons.removeFromRight (120));
}

} // namespace tailsoncale