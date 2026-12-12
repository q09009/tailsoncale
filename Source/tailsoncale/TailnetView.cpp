// SPDX-License-Identifier: GPLv3-or-later
#include "TailnetView.h"
#include "../SonobusPluginProcessor.h"

namespace tailsoncale {

static constexpr int tailsoncalePort = 11000;

TailnetView::TailnetView (SonobusAudioProcessor& p, bool embedded_) : processor (p), embedded (embedded_)
{
    titleLabel.setText ("TailSONcale", juce::dontSendNotification);
    titleLabel.setFont (juce::Font (18.0f, juce::Font::bold));
    addAndMakeVisible (titleLabel);

    tsStateLabel.setText (TRANS ("Tailscale: checking..."), juce::dontSendNotification);
    addAndMakeVisible (tsStateLabel);

    addAndMakeVisible (refreshButton);
    refreshButton.onClick = [this] { startStatusQuery(); };

   #if JUCE_ANDROID
    captureToggle.setButtonText (TRANS ("Share this phone's audio"));
   #endif
    captureToggle.setEnabled (SystemAudioCapture::isSupported());
    captureToggle.setToggleState (processor.isSystemAudioCaptureEnabled(), juce::dontSendNotification);
    captureToggle.onClick = [this] {
        processor.setSystemAudioCaptureEnabled (captureToggle.getToggleState());
        updateCaptureLabel();
    };
    addAndMakeVisible (captureToggle);
    captureStatusLabel.setFont (juce::Font (13.0f));
    addAndMakeVisible (captureStatusLabel);

    approvalToggle.setToggleState (processor.getRequireDeviceApproval(), juce::dontSendNotification);
    approvalToggle.onClick = [this] { processor.setRequireDeviceApproval (approvalToggle.getToggleState()); };
    addAndMakeVisible (approvalToggle);

    autoReconnectToggle.setToggleState (processor.getAutoReconnectEnabled(), juce::dontSendNotification);
    autoReconnectToggle.setTooltip (TRANS ("Devices you connected keep being reconnected until you disconnect them"));
    autoReconnectToggle.onClick = [this] { processor.setAutoReconnectEnabled (autoReconnectToggle.getToggleState()); };
    addAndMakeVisible (autoReconnectToggle);

    addLabel.setText (TRANS ("Add device (Tailscale IP or MagicDNS name):"), juce::dontSendNotification);
    addAndMakeVisible (addLabel);
    addressEditor.setTextToShowWhenEmpty ("100.x.y.z or my-phone", juce::Colours::grey);
    addressEditor.onReturnKey = [this] { addButton.triggerClick(); };
    addAndMakeVisible (addressEditor);
    addButton.onClick = [this] {
        auto t = addressEditor.getText().trim();
        if (t.isNotEmpty()) connectTo (t, t);
    };
    addAndMakeVisible (addButton);

    devicesLabel.setText (TRANS ("Devices"), juce::dontSendNotification);
    devicesLabel.setFont (juce::Font (15.0f, juce::Font::bold));
    addAndMakeVisible (devicesLabel);

    viewport.setViewedComponent (&rowContainer, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);

    updateCaptureLabel();
    startStatusQuery();
    startTimer (1000);

    if (embedded)
    {
        titleLabel.setVisible (false);
        captureToggle.setVisible (false);
        captureStatusLabel.setVisible (false);
    }
}

void TailnetView::visibilityChanged()
{
    if (isVisible())
    {
        rebuildRows();
        startStatusQuery();
        startTimer (1000);
    }
    else
        stopTimer();
}

TailnetView::~TailnetView()
{
    alive->store (false);
    stopTimer();
}

void TailnetView::paint (juce::Graphics& g)
{
    if (! embedded)
        g.fillAll (findColour (juce::ResizableWindow::backgroundColourId));
}

void TailnetView::resized()
{
    auto r = getLocalBounds().reduced (embedded ? 0 : 10);
    auto top = r.removeFromTop (28);
    refreshButton.setBounds (top.removeFromRight (80));
    if (embedded)
        tsStateLabel.setBounds (top);
    else
    {
        titleLabel.setBounds (top);
        tsStateLabel.setBounds (r.removeFromTop (22));
        r.removeFromTop (6);
        captureToggle.setBounds (r.removeFromTop (26));
        captureStatusLabel.setBounds (r.removeFromTop (36));
    }
    approvalToggle.setBounds (r.removeFromTop (26));
    autoReconnectToggle.setBounds (r.removeFromTop (26));
    r.removeFromTop (6);
    addLabel.setBounds (r.removeFromTop (20));
    auto addRow = r.removeFromTop (28);
    addButton.setBounds (addRow.removeFromRight (90));
    addRow.removeFromRight (6);
    addressEditor.setBounds (addRow);
    r.removeFromTop (8);
    devicesLabel.setBounds (r.removeFromTop (22));
    viewport.setBounds (r);

    const int rowH = 46;
    rowContainer.setSize (viewport.getMaximumVisibleWidth(), juce::jmax (1, rows.size() * rowH));
    for (int i = 0; i < rows.size(); ++i)
        rows[i]->setBounds (0, i * rowH, rowContainer.getWidth(), rowH - 2);
}

void TailnetView::Row::resized()
{
    auto r = getLocalBounds().reduced (2);
    connect.setBounds (r.removeFromRight (80).reduced (2, 6));
    approve.setBounds (r.removeFromRight (80).reduced (2, 6));
    name.setBounds (r.removeFromTop (r.getHeight() / 2));
    detail.setBounds (r);
}

void TailnetView::connectTo (const juce::String& hostOrIp, const juce::String& label)
{
    juce::Component::SafePointer<TailnetView> safe (this);
    auto host = hostOrIp;
    // name resolution can block - do it off the message thread
    juce::Thread::launch ([safe, host, label, alive = alive] {
        auto ip = TailscaleStatus::resolveHost (host);
        juce::MessageManager::callAsync ([safe, ip, host, label, alive] {
            if (! alive->load() || safe == nullptr) return;
            if (ip.isEmpty()) {
                (safe->embedded ? safe->tsStateLabel : safe->captureStatusLabel).setText (TRANS ("Could not resolve {host}").replace ("{host}", host), juce::dontSendNotification);
                return;
            }
            // connecting to a device is an explicit approval of that device, and it is remembered
            // for auto-reconnect until the user disconnects it
            safe->processor.addApprovedAddress (ip, label);
            safe->processor.setAddressAutoReconnect (ip, true);
            safe->processor.connectRemotePeer (ip, tailsoncalePort);
            safe->rebuildRows();
        });
    });
}

void TailnetView::startStatusQuery()
{
    if (queryRunning.exchange (true)) return;
    juce::Component::SafePointer<TailnetView> safe (this);
    juce::Thread::launch ([safe, alive = alive] {
        auto st = TailscaleStatus::query();
        juce::MessageManager::callAsync ([safe, st, alive] {
            if (! alive->load() || safe == nullptr) return;
            safe->queryRunning = false;
            safe->status = st;
            juce::String s;
            if (! st.available)
                s = "Tailscale: " + st.error;
            else
                s = "Tailscale: " + st.backendState
                    + (st.self.hostName.isNotEmpty() ? "  |  " + TRANS ("this device:") + " " + st.self.hostName + " " + st.self.primaryIp() : juce::String());
            safe->tsStateLabel.setText (s, juce::dontSendNotification);
            safe->rebuildRows();
        });
    });
}

void TailnetView::updateCaptureLabel()
{
    if (! SystemAudioCapture::isSupported()) {
        captureStatusLabel.setText (TRANS ("System audio capture is not available on this platform yet (receive only)."), juce::dontSendNotification);
        return;
    }
    const auto& cap = processor.getSystemAudioCapture();
    juce::String s;
    if (! processor.isSystemAudioCaptureEnabled())
        s = TRANS ("Off - the selected audio input is sent instead.");
    else {
        s = cap.getModeDescription();
        if (cap.isRunning())
            s << "  |  " << (cap.hasRecentSignal() ? TRANS ("audio playing") : TRANS ("silent"))
              << "  |  " << TRANS ("underruns") << " " << cap.getUnderrunCount();
        auto err = cap.getLastError();
        if (err.isNotEmpty()) s << "\n" << err;
    }
    captureStatusLabel.setText (s, juce::dontSendNotification);
}

void TailnetView::timerCallback()
{
    updateCaptureLabel();
    auto pending = processor.getPendingApprovalAddresses();
    if (pending != lastPending) rebuildRows();
    if (++tick % 10 == 0) startStatusQuery(); // tailscale state every 10 s
}

void TailnetView::rebuildRows()
{
    rows.clear();
    lastPending = processor.getPendingApprovalAddresses();
    auto approved = processor.getAllApprovedAddresses();

    auto addRow = [this] (const juce::String& title, const juce::String& detail, const juce::String& ip, bool isApproved, bool canConnect) {
        auto* row = rows.add (new Row());
        row->name.setText (title, juce::dontSendNotification);
        row->name.setFont (juce::Font (14.0f, juce::Font::bold));
        row->detail.setText (detail, juce::dontSendNotification);
        row->detail.setFont (juce::Font (12.0f));
        row->approve.setButtonText (isApproved ? TRANS ("Revoke") : TRANS ("Approve"));
        row->connect.setButtonText (TRANS ("Connect"));
        row->connect.setEnabled (canConnect && ip.isNotEmpty());
        row->approve.setEnabled (ip.isNotEmpty());
        juce::Component::SafePointer<TailnetView> safe (this);
        row->approve.onClick = [safe, ip, isApproved, title] {
            if (safe == nullptr) return;
            if (isApproved) safe->processor.removeApprovedAddress (ip);
            else safe->processor.addApprovedAddress (ip, title);
            juce::MessageManager::callAsync ([safe] { if (safe) safe->rebuildRows(); });
        };
        row->connect.onClick = [safe, ip, title] { if (safe) safe->connectTo (ip, title); };
        for (auto* c : { (juce::Component*) &row->name, (juce::Component*) &row->detail, (juce::Component*) &row->approve, (juce::Component*) &row->connect })
            row->addAndMakeVisible (c);
        rowContainer.addAndMakeVisible (row);
    };

    // devices waiting for approval first
    for (auto& ip : lastPending) {
        juce::String name = ip;
        for (auto& peer : status.peers) if (peer.ips.contains (ip)) name = peer.hostName;
        addRow (TRANS ("Wants to connect:") + " " + name, ip + "  -  " + TRANS ("approve, then it can reconnect"), ip, false, false);
    }

    juce::StringArray shown;
    for (auto& peer : status.peers) {
        auto ip = peer.primaryIp();
        shown.add (ip);
        juce::String d = ip + "  |  " + (peer.online ? TRANS ("online") : TRANS ("offline"));
        if (peer.online) d << "  |  " << peer.connectionType();
        if (peer.os.isNotEmpty()) d << "  |  " << peer.os;
        addRow (peer.hostName, d, ip, approved.contains (ip), peer.online);
    }
    // approved devices that are not in the tailscale list (no CLI on this platform, or manual entry)
    for (auto& ip : approved)
        if (! shown.contains (ip))
            addRow (ip, TRANS ("approved (added manually)"), ip, true, true);

    resized();
}

} // namespace tailsoncale
