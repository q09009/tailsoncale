// SPDX-License-Identifier: GPLv3-or-later
// TailSONcale - "Tailnet" panel: Tailscale state, devices, approvals, system audio capture.
// Every value shown here comes from tailscaled or from the running audio engine; nothing is invented.

#pragma once

#include <JuceHeader.h>
#include "TailscaleStatus.h"

class SonobusAudioProcessor;

namespace tailsoncale {

class TailnetView : public Component, private ::juce::Timer
{
public:
    /** embedded = shown inside SimpleMainView: no title, no capture toggle (Home has those) */
    explicit TailnetView (SonobusAudioProcessor& p, bool embedded = false);
    ~TailnetView() override;

    void resized() override;
    void paint (::juce::Graphics& g) override;
    void visibilityChanged() override;

    /** asks the processor to connect to host (IP or MagicDNS name); approves it as well */
    void connectTo (const ::juce::String& hostOrIp, const ::juce::String& label);

private:
    void timerCallback() override;
    void startStatusQuery();
    void rebuildRows();
    void updateCaptureLabel();

    struct Row : public Component
    {
        ::juce::Label name, detail;
        ::juce::TextButton approve, connect;
        void resized() override;
    };

    SonobusAudioProcessor& processor;
    const bool embedded;

    ::juce::Label titleLabel, tsStateLabel, captureStatusLabel, devicesLabel, addLabel, pendingLabel;
    ::juce::ToggleButton captureToggle { TRANS ("Share this computer's system audio") };
    ::juce::ToggleButton approvalToggle { TRANS ("Only accept approved devices") };
    ::juce::ToggleButton autoReconnectToggle { TRANS ("Reconnect automatically (sleep, restart, network change)") };
    ::juce::TextButton refreshButton { TRANS ("Refresh") };
    ::juce::TextEditor addressEditor;
    ::juce::TextButton addButton { TRANS ("Connect") };

    ::juce::Viewport viewport;
    Component rowContainer;
    ::juce::OwnedArray<Row> rows;

    TailnetStatus status;
    ::juce::StringArray lastPending;
    std::atomic<bool> queryRunning { false };
    std::shared_ptr<std::atomic<bool>> alive { std::make_shared<std::atomic<bool>> (true) };
    int tick = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TailnetView)
};

} // namespace tailsoncale
