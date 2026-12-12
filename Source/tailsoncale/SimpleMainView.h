// SPDX-License-Identifier: GPLv3-or-later
// TailSONcale - simple main screen shown instead of the SonoBus collaboration UI.
// Home: Tailscale state, system audio sharing, send quality, connected devices with
// per-device volume / mute / disconnect, pending approvals and master volume.
// Devices: the Tailnet panel (device list, approvals, manual add).
// Every value shown is read from the running engine or tailscaled; nothing is invented.

#pragma once

#include <JuceHeader.h>
#include "TailscaleStatus.h"

class SonobusAudioProcessor;

namespace tailsoncale {

class TailnetView;

class SimpleMainView : public Component, private ::juce::Timer
{
public:
    explicit SimpleMainView (SonobusAudioProcessor& p);
    ~SimpleMainView() override;

    void paint (::juce::Graphics& g) override;
    void resized() override;
    void visibilityChanged() override;

    std::function<void()> onShowAdvanced;
    std::function<void()> onShowSettings;

private:
    enum class Page { Home, Devices };

    struct PeerRow : public Component
    {
        ::juce::Label name, detail;
        ::juce::Slider volume { ::juce::Slider::LinearHorizontal, ::juce::Slider::NoTextBox };
        ::juce::TextButton mute { "Mute" }, disconnect { "Disconnect" };
        bool active = false, connected = false;
        void paint (::juce::Graphics& g) override;
        void resized() override;
    };

    struct PendingRow : public Component
    {
        ::juce::Label text;
        ::juce::TextButton approve { "Approve" }, ignore { "Ignore" };
        void paint (::juce::Graphics& g) override;
        void resized() override;
    };

    void timerCallback() override;
    void showPage (Page p);
    void startStatusQuery();
    void rebuildPeerRows();
    void updatePeerRows();
    void updateHeader();
    void updateCapture();
    ::juce::String displayNameFor (int peerIndex) const;
    ::juce::String nameForAddress (const ::juce::String& ip) const;
    void layoutHome (::juce::Rectangle<int> r);

    SonobusAudioProcessor& processor;
    Page page = Page::Home;

    ::juce::Label title, tsState;
    ::juce::TextButton homeTab { "Home" }, devicesTab { "Devices" }, settingsButton { "Audio" }, advancedButton { "Advanced" };

    ::juce::ToggleButton shareToggle { "Share this device's audio" };
    ::juce::Label shareStatus, qualityLabel;

    ::juce::Label devicesHeader, emptyLabel;
    ::juce::TextButton addDeviceButton { "Add device" };
    ::juce::Viewport peerViewport;
    Component peerContainer;
    ::juce::OwnedArray<PeerRow> peerRows;
    ::juce::OwnedArray<PendingRow> pendingRows;
    ::juce::StringArray lastPending;

    ::juce::Label masterLabel;
    ::juce::Slider masterSlider { ::juce::Slider::LinearHorizontal, ::juce::Slider::NoTextBox };
    ::juce::TextButton masterMute { "Mute all" };
    ::juce::Label bufferLabel, bufferHint;
    ::juce::ComboBox bufferBox;
    void updateBufferBox();
    std::unique_ptr<::juce::AudioProcessorValueTreeState::SliderAttachment> masterAttachment;
    std::unique_ptr<::juce::AudioProcessorValueTreeState::ButtonAttachment> masterMuteAttachment;

    std::unique_ptr<TailnetView> tailnetView;

    TailnetStatus status;
    std::atomic<bool> queryRunning { false };
    std::shared_ptr<std::atomic<bool>> alive { std::make_shared<std::atomic<bool>> (true) };
    int tick = 0;

    struct RateTracker { juce::int64 bytes = -1; double kbps = -1.0; };
    ::juce::Array<RateTracker> rates;

    ::juce::Rectangle<int> homeCardBounds, masterCardBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimpleMainView)
};

} // namespace tailsoncale
