// SPDX-License-Identifier: GPLv3-or-later
// TailSONcale - system audio capture (what you hear on this computer).
//
// Windows: WASAPI loopback.
//   Preferred mode  = process loopback that EXCLUDES this process tree (Windows 10 2004 / build 19041+).
//                     Audio received from other devices and played by TailSONcale is therefore
//                     never re-captured, which prevents retransmission loops.
//   Fallback mode   = classic endpoint loopback of the default render device. This one DOES
//                     include TailSONcale's own output; the UI warns about it.
// Linux:   PulseAudio "simple" API (also provided by PipeWire via pipewire-pulse), loaded at
//          runtime, recording "@DEFAULT_MONITOR@" = everything played on the default output.
//          This DOES include TailSONcale's own output (no per-process exclusion); the UI warns.
// Android: AudioPlaybackCapture (Android 10+) via MediaProjection consent and a foreground service,
//          see PlaybackCapture.java. Captures media/game/unknown usages of apps that allow it, never
//          TailSONcale's own playback and never DRM-protected audio. The Java capture session outlives
//          start()/stop() (engine restarts) so consent is not asked again; releasePlatformSession() ends it.
// Other platforms: not implemented yet - isSupported() returns false.
//
// Note: loopback capture does not mute the local speakers. "Remote only" output on Windows
// requires muting the local device or a virtual audio device; see docs/KNOWN_LIMITATIONS.md.

#pragma once

#include <JuceHeader.h>
#include "CaptureFifo.h"

namespace tailsoncale {

class SystemAudioCapture
{
public:
    enum class Mode { None, ProcessLoopbackExcludeSelf, EndpointLoopback, MonitorSource, AndroidPlaybackCapture };

    SystemAudioCapture();
    ~SystemAudioCapture();

    static bool isSupported();

    /** Ends a platform capture session that outlives stop() (Android: the MediaProjection consent).
        No-op elsewhere. Call when the user turns sharing off. */
    static void releasePlatformSession();

    /** Start capturing at the given sample rate (format conversion done by the OS).
        maxBlockSize is the largest block that read() will be asked for, blockSize the block
        size actually in use (0 = same as maxBlockSize). The queued audio, which adds directly
        to the end-to-end latency, is kept near 40 ms + blockSize. */
    bool start (double sampleRate, int maxBlockSize, int blockSize = 0);
    void stop();

    bool isRunning() const { return running.load(); }
    Mode getMode() const { return mode.load(); }
    ::juce::String getLastError() const;
    ::juce::String getModeDescription() const;

    /** true if capture stopped for a reason that needs the user (permission or consent declined, sharing
        ended from the system UI). Cleared by the next start(). */
    bool hasFailed() const { return failed.load(); }

    /** Called from the audio thread. Returns false if no captured audio was available. */
    bool read (float* left, float* right, int numFrames) noexcept { return fifo.read (left, right, numFrames); }

    /** true if the captured signal had non-silent content recently */
    bool hasRecentSignal() const { return ::juce::Time::getMillisecondCounter() - lastNonSilentMs.load() < 2000; }

    int getUnderrunCount() const { return fifo.getUnderrunCount(); }
    int getFifoLevelFrames() const { return fifo.getNumReady(); }
    double getDriftRatio() const { return fifo.getCurrentRatio(); }

    struct Impl;

private:
    void captureThreadMain (double sampleRate);
    void setError (const ::juce::String& e);

    CaptureFifo fifo;
    std::unique_ptr<std::thread> thread;
    std::atomic<bool> running { false };
    std::atomic<bool> shouldStop { false };
    std::atomic<bool> failed { false };
    std::atomic<Mode> mode { Mode::None };
    std::atomic<::juce::uint32> lastNonSilentMs { 0 };
    mutable ::juce::CriticalSection errorLock;
    ::juce::String lastError;
};

} // namespace tailsoncale
