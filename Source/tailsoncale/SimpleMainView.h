// SPDX-License-Identifier: GPLv3-or-later
// TailSONcale - simple main screen shown instead of the SonoBus collaboration UI.
//
// Home: "This device" card (use as output / join), the devices on the tailnet with their role,
// per-device volume and mute for devices playing here, and a one-time approval popup.
// Settings: the Tailnet panel (manual add, approvals, auto-reconnect), audio settings and the
// full SonoBus mixer ("Advanced").
// Every value shown is read from the running engine, the presence protocol or tailscaled.

#pragma once

#include <JuceHeader.h>
#include <set>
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
    enum class Page { Home, Settings };

    struct DeviceItem
    {
        ::juce::String address, name, status;
        ::juce::Colour dot;
        int peerIndex = -1;       // connected SonoBus peer, -1 if none
        int order = 0;            // sort: output, joined, running, online, offline
    };

    struct DeviceRow : public Component
    {
        ::juce::Label name, detail;
        ::juce::Slider volume { ::juce::Slider::LinearHorizontal, ::juce::Slider::NoTextBox };
        ::juce::TextButton mute { TRANS ("Mute") };
        ::juce::Colour dot;
        bool hasControls = false;
        void paint (::juce::Graphics& g) override;
        void resized() override;
    };

    struct ApprovalPopup : public Component
    {
        ::juce::Label text, hint;
        ::juce::TextButton allow { TRANS ("Allow") }, deny { TRANS ("Deny") };
        void paint (::juce::Graphics& g) override;
        void resized() override;
    };

    void timerCallback() override;
    void showPage (Page p);
    void refreshAll();
    void updateHeader();
    void updateThisDevice();
    void updateDevices();
    void updateApproval();
    void updateBufferBox();
    ::juce::Array<DeviceItem> collectDevices();
    ::juce::String nameForAddress (const ::juce::String& ip) const;
    ::juce::String peerAddress (int peerIndex) const;
    bool peerPlaying (int peerIndex) const;
    ::juce::String captureText() const;

    SonobusAudioProcessor& processor;
    Page page = Page::Home;
    TailnetStatus status;
    const bool hasTailscaleCli;

    ::juce::Label title, tsState;
    ::juce::TextButton settingsButton { TRANS ("Settings") };

    // ---- this device
    ::juce::Label deviceTitle, deviceName;
    ::juce::ToggleButton outputToggle { TRANS ("Use this device as the output (listen here)") };
    ::juce::TextButton joinButton { TRANS ("Join") };
    ::juce::Label roleStatus, qualityLabel;
    ::juce::Label masterLabel;
    ::juce::Slider masterSlider { ::juce::Slider::LinearHorizontal, ::juce::Slider::NoTextBox };
    ::juce::TextButton masterMute { TRANS ("Mute") };
    ::juce::Label bufferLabel;
    ::juce::ComboBox bufferBox;
    std::unique_ptr<::juce::AudioProcessorValueTreeState::SliderAttachment> masterAttachment;
    std::unique_ptr<::juce::AudioProcessorValueTreeState::ButtonAttachment> masterMuteAttachment;

    // ---- devices
    ::juce::Label devicesHeader, emptyLabel;
    ::juce::Viewport deviceViewport;
    Component deviceContainer;
    ::juce::OwnedArray<DeviceRow> deviceRows;
    ::juce::StringArray rowKeys;

    // ---- approval
    ApprovalPopup approval;
    ::juce::String approvalAddress;
    std::set<::juce::String> deniedThisSession;

    // ---- settings page
    std::unique_ptr<TailnetView> tailnetView;
    ::juce::TextButton audioSettingsButton { TRANS ("Audio settings") }, advancedButton { TRANS ("Advanced (SonoBus mixer)") };

    ::juce::Rectangle<int> deviceCardBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimpleMainView)
};

} // namespace tailsoncale