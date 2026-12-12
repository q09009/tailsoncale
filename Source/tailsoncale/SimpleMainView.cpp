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

    struct BufferPreset { int id; const char* name; int ms; };
    const BufferPreset receiveBufferPresets[] = { { 1, "Stable", 250 }, { 2, "Balanced", 150 }, { 3, "Low", 80 } };
}

//==============================================================================
SimpleMainView::SimpleMainView (SonobusAudioProcessor& p) : processor (p)
{
    setOpaque (true);

    title.setText ("TailSONcale", juce::dontSendNotification);
    styleLabel (title, 20.0f, true, textColour);
    addAndMakeVisible (title);

    tsState.setText ("Tailscale: checking...", juce::dontSendNotification);
    styleLabel (tsState, 13.0f, false, dimTextColour);
    addAndMakeVisible (tsState);

    for (auto* b : { &homeTab, &devicesTab })
    {
        b->setClickingTogglesState (false);
        b->setColour (juce::TextButton::buttonOnColourId, accentColour.withAlpha (0.35f));
        addAndMakeVisible (b);
    }
    homeTab.onClick = [this] { showPage (Page::Home); };
    devicesTab.onClick = [this] { showPage (Page::Devices); };

    settingsButton.setTooltip ("Audio device, sample rate and other settings");
    settingsButton.onClick = [this] { if (onShowSettings) onShowSettings(); };
    addAndMakeVisible (settingsButton);

    advancedButton.setTooltip ("Show the full SonoBus mixer (codecs, buffers, effects, groups)");
    advancedButton.onClick = [this] { if (onShowAdvanced) onShowAdvanced(); };
    addAndMakeVisible (advancedButton);

    // ---- this device
    shareToggle.setEnabled (SystemAudioCapture::isSupported());
    shareToggle.setColour (juce::ToggleButton::textColourId, textColour);
    shareToggle.setColour (juce::ToggleButton::tickColourId, accentColour);
    shareToggle.onClick = [this] {
        processor.setSystemAudioCaptureEnabled (shareToggle.getToggleState());
        updateCapture();
    };
    addAndMakeVisible (shareToggle);
    styleLabel (shareStatus, 12.5f, false, dimTextColour);
    shareStatus.setMinimumHorizontalScale (0.8f);
    addAndMakeVisible (shareStatus);
    styleLabel (qualityLabel, 12.5f, false, dimTextColour);
    qualityLabel.setMinimumHorizontalScale (0.8f);
    addAndMakeVisible (qualityLabel);

    // ---- devices
    devicesHeader.setText ("Connected devices", juce::dontSendNotification);
    styleLabel (devicesHeader, 15.0f, true, textColour);
    addAndMakeVisible (devicesHeader);
    addDeviceButton.onClick = [this] { showPage (Page::Devices); };
    addAndMakeVisible (addDeviceButton);

    emptyLabel.setText ("No devices connected.\nOpen Devices to connect to another computer or phone on your tailnet.",
                        juce::dontSendNotification);
    styleLabel (emptyLabel, 13.0f, false, dimTextColour);
    emptyLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (emptyLabel);

    peerViewport.setViewedComponent (&peerContainer, false);
    peerViewport.setScrollBarsShown (true, false);
    addAndMakeVisible (peerViewport);

    // ---- master
    masterLabel.setText ("Volume", juce::dontSendNotification);
    styleLabel (masterLabel, 14.0f, true, textColour);
    addAndMakeVisible (masterLabel);
    styleSlider (masterSlider);
    masterSlider.setTooltip ("Volume of everything received from other devices");
    addAndMakeVisible (masterSlider);
    masterMute.setClickingTogglesState (true);
    masterMute.setColour (juce::TextButton::buttonOnColourId, mutedColour);
    masterMute.setTooltip ("Mute everything received from other devices");
    addAndMakeVisible (masterMute);

    bufferLabel.setText ("Delay", juce::dontSendNotification);
    styleLabel (bufferLabel, 14.0f, true, textColour);
    addAndMakeVisible (bufferLabel);
    for (const auto& preset : receiveBufferPresets)
        bufferBox.addItem (juce::String (preset.name) + " - " + juce::String (preset.ms) + " ms", preset.id);
    bufferBox.setTooltip ("Receive buffer for audio from other devices. Smaller = less delay, but a weak Wi-Fi "
                          "connection may cause dropouts. It grows by itself on dropouts and comes back once stable.");
    bufferBox.onChange = [this] {
        for (const auto& preset : receiveBufferPresets)
            if (preset.id == bufferBox.getSelectedId())
                processor.setReceiveBufferMs ((float) preset.ms);
        updateBufferBox();
    };
    addAndMakeVisible (bufferBox);
    styleLabel (bufferHint, 12.0f, false, dimTextColour);
    bufferHint.setMinimumHorizontalScale (0.7f);
    addAndMakeVisible (bufferHint);
    updateBufferBox();

    auto& vts = processor.getValueTreeState();
    masterAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (vts, SonobusAudioProcessor::paramWet, masterSlider);
    masterMuteAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (vts, SonobusAudioProcessor::paramMainRecvMute, masterMute);

    showPage (Page::Home);
    updateHeader();
    updateCapture();
    rebuildPeerRows();
    startStatusQuery();
}

SimpleMainView::~SimpleMainView()
{
    alive->store (false);
    stopTimer();
    masterAttachment.reset();
    masterMuteAttachment.reset();
}

void SimpleMainView::visibilityChanged()
{
    if (isVisible())
    {
        rebuildPeerRows();
        updateCapture();
        startStatusQuery();
        startTimerHz (4);
    }
    else
        stopTimer();
}

//==============================================================================
void SimpleMainView::paint (juce::Graphics& g)
{
    g.fillAll (bgColour);
    if (page == Page::Home)
    {
        drawCard (g, homeCardBounds);
        drawCard (g, masterCardBounds);
    }
    // Tailscale indicator
    auto c = status.isRunning() ? okColour : (status.available ? warnColour : offColour);
    drawDot (g, tsState.getBounds().withWidth (12).translated (-14, 0), c);
}

void SimpleMainView::resized()
{
    auto r = getLocalBounds().reduced (12, 8);

    auto top = r.removeFromTop (34);
    advancedButton.setBounds (top.removeFromRight (86).reduced (0, 3));
    top.removeFromRight (6);
    settingsButton.setBounds (top.removeFromRight (64).reduced (0, 3));
    title.setBounds (top);

    auto st = r.removeFromTop (20);
    st.removeFromLeft (18);
    tsState.setBounds (st);
    r.removeFromTop (6);

    auto tabs = r.removeFromTop (32);
    homeTab.setBounds (tabs.removeFromLeft (tabs.getWidth() / 2).reduced (0, 1));
    devicesTab.setBounds (tabs.reduced (0, 1));
    r.removeFromTop (8);

    if (page == Page::Devices)
    {
        if (tailnetView) tailnetView->setBounds (r);
        return;
    }
    layoutHome (r);
}

void SimpleMainView::layoutHome (juce::Rectangle<int> r)
{
    homeCardBounds = r.removeFromTop (92);
    {
        auto c = homeCardBounds.reduced (12, 8);
        shareToggle.setBounds (c.removeFromTop (28));
        shareStatus.setBounds (c.removeFromTop (24));
        qualityLabel.setBounds (c);
    }
    r.removeFromTop (10);

    masterCardBounds = r.removeFromBottom (92);
    {
        auto c = masterCardBounds.reduced (12, 10);
        auto row = c.removeFromTop (32);
        masterMute.setBounds (row.removeFromRight (84));
        row.removeFromRight (8);
        masterLabel.setBounds (row.removeFromLeft (62));
        masterSlider.setBounds (row);
        c.removeFromTop (8);
        bufferLabel.setBounds (c.removeFromLeft (62));
        bufferBox.setBounds (c.removeFromLeft (juce::jmin (200, c.getWidth())));
        c.removeFromLeft (8);
        bufferHint.setBounds (c);
    }
    r.removeFromBottom (10);

    auto hdr = r.removeFromTop (30);
    addDeviceButton.setBounds (hdr.removeFromRight (100).reduced (0, 2));
    devicesHeader.setBounds (hdr);
    r.removeFromTop (4);

    peerViewport.setBounds (r);
    emptyLabel.setBounds (r.withHeight (juce::jmin (r.getHeight(), 80)));

    const int pendingH = 44, peerH = 86, gap = 6;
    const int w = peerViewport.getMaximumVisibleWidth();
    int y = 0;
    for (auto* pr : pendingRows) { pr->setBounds (0, y, w, pendingH); y += pendingH + gap; }
    for (auto* row : peerRows)   { row->setBounds (0, y, w, peerH); y += peerH + gap; }
    peerContainer.setSize (w, juce::jmax (1, y));
}

void SimpleMainView::showPage (Page p)
{
    page = p;
    const bool home = (p == Page::Home);
    homeTab.setToggleState (home, juce::dontSendNotification);
    devicesTab.setToggleState (! home, juce::dontSendNotification);

    for (auto* c : std::initializer_list<Component*> { &shareToggle, &shareStatus, &qualityLabel, &devicesHeader,
                                                             &addDeviceButton, &peerViewport, &masterLabel, &masterSlider, &masterMute,
                                                             &bufferLabel, &bufferBox, &bufferHint })
        c->setVisible (home);
    emptyLabel.setVisible (home && peerRows.isEmpty() && pendingRows.isEmpty());

    if (! home && tailnetView == nullptr)
    {
        tailnetView = std::make_unique<TailnetView> (processor, true);
        addChildComponent (*tailnetView);
    }
    if (tailnetView) tailnetView->setVisible (! home);

    resized();
    repaint();
}

//==============================================================================
void SimpleMainView::timerCallback()
{
    ++tick;
    if (processor.getNumberRemotePeers() != peerRows.size()
        || processor.getPendingApprovalAddresses() != lastPending)
        rebuildPeerRows();
    else
        updatePeerRows();

    if (tick % 4 == 0) { updateCapture(); updateBufferBox(); }
    if (tick % 40 == 0) startStatusQuery(); // tailscale state every 10 s
}

void SimpleMainView::startStatusQuery()
{
    if (queryRunning.exchange (true)) return;
    Component::SafePointer<SimpleMainView> safe (this);
    juce::Thread::launch ([safe, alive = alive] {
        auto st = TailscaleStatus::query();
        juce::MessageManager::callAsync ([safe, st, alive] {
            if (! alive->load() || safe == nullptr) return;
            safe->queryRunning = false;
            safe->status = st;
            safe->updateHeader();
        });
    });
}

void SimpleMainView::updateHeader()
{
    juce::String s;
    if (! status.available)
        s = status.error.isNotEmpty() ? "Tailscale: not detected on this device - add devices by Tailscale IP"
                                      : "Tailscale: checking...";
    else if (status.isRunning())
    {
        s = "Tailscale connected";
        if (status.self.hostName.isNotEmpty())
            s << "  -  " << status.self.hostName << "  " << status.self.primaryIp();
    }
    else
        s = "Tailscale: " + status.backendState;
    tsState.setText (s, juce::dontSendNotification);
    repaint();
}

void SimpleMainView::updateBufferBox()
{
    const int ms = juce::roundToInt (processor.getReceiveBufferMs());
    int id = 0;
    for (const auto& preset : receiveBufferPresets)
        if (preset.ms == ms) id = preset.id;

    if (bufferBox.indexOfItemId (99) >= 0) bufferBox.changeItemText (99, "Custom - " + juce::String (ms) + " ms");
    else if (id == 0) bufferBox.addItem ("Custom - " + juce::String (ms) + " ms", 99);
    bufferBox.setItemEnabled (99, false);
    bufferBox.setSelectedId (id != 0 ? id : 99, juce::dontSendNotification);
    bufferHint.setText ("set on the device you listen on", juce::dontSendNotification);
}

void SimpleMainView::updateCapture()
{
    shareToggle.setToggleState (processor.isSystemAudioCaptureEnabled(), juce::dontSendNotification);

    juce::String s;
    if (! SystemAudioCapture::isSupported())
        s = "Sharing this device's audio is not available on this platform yet (receive only).";
    else if (! processor.isSystemAudioCaptureEnabled())
        s = "Off - other devices will not hear this device.";
    else
    {
        const auto& cap = processor.getSystemAudioCapture();
        if (! cap.isRunning())
            s = "Starting...";
        else
            s = juce::String (cap.hasRecentSignal() ? "Sharing - audio playing" : "Sharing - silent")
                + (cap.getMode() == SystemAudioCapture::Mode::EndpointLoopback ? "  (fallback mode: may echo received audio)"
                   : cap.getMode() == SystemAudioCapture::Mode::MonitorSource ? "  (includes this device's playback: may echo received audio)" : "");
        auto err = cap.getLastError();
        if (err.isNotEmpty()) s << "  -  " << err;
    }
    shareStatus.setText (s, juce::dontSendNotification);

    juce::String q = "Send quality: " + processor.getAudioCodeFormatName (processor.getDefaultAudioCodecFormat());
    if (processor.getSampleRate() > 0)
        q << "  -  " << juce::String (processor.getSampleRate() / 1000.0, 1) << " kHz stereo";
    qualityLabel.setText (q, juce::dontSendNotification);
}

//==============================================================================
juce::String SimpleMainView::nameForAddress (const juce::String& ip) const
{
    auto label = processor.getApprovedAddressLabel (ip);
    if (label.isNotEmpty() && label != ip) return label;
    for (auto& peer : status.peers)
        if (peer.ips.contains (ip)) return peer.hostName;
    return ip;
}

juce::String SimpleMainView::displayNameFor (int i) const
{
    auto user = processor.getRemotePeerUserName (i);
    if (user.isNotEmpty()) return user;
    juce::String host; int port = 0;
    if (processor.getRemotePeerAddressInfo (i, host, port))
        return nameForAddress (host.startsWithIgnoreCase ("::ffff:") ? host.substring (7) : host);
    return "Device " + juce::String (i + 1);
}

void SimpleMainView::rebuildPeerRows()
{
    peerRows.clear();
    pendingRows.clear();
    rates.clearQuick();

    lastPending = processor.getPendingApprovalAddresses();
    Component::SafePointer<SimpleMainView> safe (this);

    for (auto& ip : lastPending)
    {
        auto* pr = pendingRows.add (new PendingRow());
        const auto name = nameForAddress (ip);
        pr->text.setText ((name != ip ? name + " (" + ip + ")" : ip) + " wants to connect", juce::dontSendNotification);
        styleLabel (pr->text, 13.0f, false, textColour);
        pr->approve.onClick = [safe, ip, name] {
            if (safe == nullptr) return;
            safe->processor.addApprovedAddress (ip, name);
            juce::MessageManager::callAsync ([safe] { if (safe) safe->rebuildPeerRows(); });
        };
        pr->ignore.onClick = [safe, ip] {
            if (safe == nullptr) return;
            safe->processor.clearPendingApproval (ip);
            juce::MessageManager::callAsync ([safe] { if (safe) safe->rebuildPeerRows(); });
        };
        for (auto* c : std::initializer_list<Component*> { &pr->text, &pr->approve, &pr->ignore })
            pr->addAndMakeVisible (c);
        peerContainer.addAndMakeVisible (pr);
    }

    const int n = processor.getNumberRemotePeers();
    for (int i = 0; i < n; ++i)
    {
        auto* row = peerRows.add (new PeerRow());
        rates.add ({});
        styleLabel (row->name, 14.5f, true, textColour);
        styleLabel (row->detail, 12.0f, false, dimTextColour);
        row->detail.setMinimumHorizontalScale (0.75f);
        styleSlider (row->volume);
        row->volume.setTooltip ("Volume of this device");
        row->mute.setClickingTogglesState (true);
        row->mute.setColour (juce::TextButton::buttonOnColourId, mutedColour);
        row->mute.setTooltip ("Stop receiving audio from this device (also stops the network stream)");
        row->disconnect.setTooltip ("Disconnect from this device");

        row->volume.onValueChange = [safe, i, row] {
            if (safe != nullptr) safe->processor.setRemotePeerLevelGain (i, (float) row->volume.getValue());
        };
        row->mute.onClick = [safe, i, row] {
            if (safe == nullptr) return;
            if (row->mute.getToggleState())
                safe->processor.setRemotePeerRecvAllow (i, false);   // same as SonoBus "MUTE": uninvite
            else
                safe->processor.setRemotePeerRecvActive (i, true);   // allow + invite again
        };
        row->disconnect.onClick = [safe, i] {
            if (safe == nullptr) return;
            safe->processor.removeRemotePeer (i);
            juce::MessageManager::callAsync ([safe] { if (safe) safe->rebuildPeerRows(); });
        };

        for (auto* c : std::initializer_list<Component*> { &row->name, &row->detail, &row->volume, &row->mute, &row->disconnect })
            row->addAndMakeVisible (c);
        peerContainer.addAndMakeVisible (row);
    }

    emptyLabel.setVisible (page == Page::Home && peerRows.isEmpty() && pendingRows.isEmpty());
    updatePeerRows();
    resized();
}

void SimpleMainView::updatePeerRows()
{
    const double secs = getTimerInterval() > 0 ? getTimerInterval() / 1000.0 : 0.25;

    for (int i = 0; i < peerRows.size(); ++i)
    {
        auto* row = peerRows[i];
        row->name.setText (displayNameFor (i), juce::dontSendNotification);

        if (! row->volume.isMouseButtonDown())
            row->volume.setValue (processor.getRemotePeerLevelGain (i), juce::dontSendNotification);

        const bool recvAllowed = processor.getRemotePeerRecvAllow (i);
        row->mute.setToggleState (! recvAllowed, juce::dontSendNotification);

        const bool reconnecting = processor.isRemotePeerReconnecting (i);
        const bool connected = processor.getRemotePeerConnected (i) && ! reconnecting;
        row->connected = connected;

        // measured receive rate from byte counter deltas
        auto& rt = rates.getReference (i);
        const auto bytes = processor.getRemotePeerBytesReceived (i);
        if (rt.bytes >= 0 && bytes >= rt.bytes)
        {
            const double inst = (double) (bytes - rt.bytes) * 8.0 / 1000.0 / secs;
            rt.kbps = rt.kbps < 0 ? inst : rt.kbps * 0.8 + inst * 0.2;
        }
        rt.bytes = bytes;

        bool playing = false;
        if (auto* meter = processor.getRemotePeerRecvMeterSource (i))
            for (int ch = 0; ch < meter->getNumChannels(); ++ch)
                playing = playing || meter->getRMSLevel (ch) > 0.0005f;
        row->active = connected && recvAllowed && playing;

        juce::StringArray parts;
        if (reconnecting)
            parts.add (processor.getRemotePeerReachable (i) ? "Reconnecting..." : "Offline - will reconnect when it is back");
        else if (! connected)
            parts.add ("Not connected");
        else
        {
            if (! recvAllowed)
                parts.add ("Muted");
            else
            {
                parts.add (playing ? "Playing" : "Silent");
                SonobusAudioProcessor::AudioCodecFormatInfo info;
                if (processor.getRemotePeerReceiveAudioCodecFormat (i, info) && info.name.isNotEmpty())
                    parts.add (info.name);
                if (rt.kbps >= 0) parts.add (juce::String (juce::roundToInt (rt.kbps)) + " kbps");
                parts.add ("buffer " + juce::String (juce::roundToInt (processor.getRemotePeerBufferTime (i))) + " ms");
                parts.add ("drops " + juce::String (processor.getRemotePeerPacketsDropped (i)));
            }
            SonobusAudioProcessor::LatencyInfo li;
            if (processor.getRemotePeerLatencyInfo (i, li) && li.pingMs > 0.0f)
                parts.add ("ping " + juce::String (juce::roundToInt (li.pingMs)) + " ms");
            if (processor.getRemotePeerSendActive (i))
                parts.add ("receiving my audio");
        }
        row->detail.setText (parts.joinIntoString ("  -  "), juce::dontSendNotification);
        row->repaint();
    }
}

//==============================================================================
void SimpleMainView::PeerRow::paint (juce::Graphics& g)
{
    drawCard (g, getLocalBounds());
    auto c = ! connected ? offColour : (mute.getToggleState() ? mutedColour : (active ? okColour : warnColour.withAlpha (0.8f)));
    drawDot (g, getLocalBounds().reduced (10, 8).removeFromTop (24).removeFromLeft (10), c);
}

void SimpleMainView::PeerRow::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    auto top = r.removeFromTop (24);
    disconnect.setBounds (top.removeFromRight (92));
    top.removeFromRight (6);
    mute.setBounds (top.removeFromRight (64));
    top.removeFromLeft (16);
    name.setBounds (top);
    detail.setBounds (r.removeFromTop (20).withTrimmedLeft (16));
    r.removeFromTop (2);
    volume.setBounds (r.withTrimmedLeft (12));
}

void SimpleMainView::PendingRow::paint (juce::Graphics& g)
{
    g.setColour (warnColour.withAlpha (0.18f));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
}

void SimpleMainView::PendingRow::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    ignore.setBounds (r.removeFromRight (70));
    r.removeFromRight (6);
    approve.setBounds (r.removeFromRight (80));
    r.removeFromRight (6);
    text.setBounds (r);
}

} // namespace tailsoncale
