// SPDX-License-Identifier: GPLv3-or-later
// TailSONcale - drift-compensating stereo FIFO between a capture thread and the audio callback.
//
// The system-audio capture (e.g. WASAPI loopback) runs on the clock of the *render* device,
// while SonoBus' processBlock runs on the clock of the device chosen in the audio settings.
// Those clocks drift apart over long sessions. This FIFO keeps the fill level near a target
// by reading with a very slightly varying speed ratio (max +-0.2 %, inaudible) instead of
// dropping or inserting whole blocks, which would click.
//
// Threading: exactly one writer thread (write) and one reader thread (read). Lock free.

#pragma once

#include <atomic>
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstring>

namespace tailsoncale {

class CaptureFifo
{
public:
    static constexpr int numChannels = 2;

    /** capacityFrames: total ring size. targetFrames: desired steady state fill level. */
    void prepare (int capacityFrames, int targetFrames, int maxReadFrames)
    {
        capacity = std::max (capacityFrames, 16);
        target = std::clamp (targetFrames, 1, capacity / 2);
        ring.assign ((size_t) capacity * numChannels, 0.0f);
        scratch.assign ((size_t) (maxReadFrames * 2 + 16) * numChannels, 0.0f);
        writePos.store (0);
        readPos.store (0);
        frac = 0.0;
        ratio = 1.0;
        primed = false;
        underruns.store (0);
        overruns.store (0);
    }

    /** Writer side: append interleaved stereo frames. If full, the oldest data is discarded
        by the writer only when the reader has been idle (overrun counted). */
    void write (const float* interleaved, int frames) noexcept
    {
        const auto w = writePos.load (std::memory_order_relaxed);
        const auto r = readPos.load (std::memory_order_acquire);
        const auto freeFrames = capacity - 1 - (int) (w - r);

        if (frames > freeFrames) {
            // reader is not keeping up (or stopped) - drop the incoming excess
            overruns.fetch_add (1, std::memory_order_relaxed);
            frames = std::max (0, freeFrames);
        }

        for (int i = 0; i < frames; ++i) {
            const auto idx = (size_t) ((w + (uint64_t) i) % (uint64_t) capacity) * numChannels;
            ring[idx]     = interleaved[i * 2];
            ring[idx + 1] = interleaved[i * 2 + 1];
        }
        writePos.store (w + (uint64_t) frames, std::memory_order_release);
    }

    int getNumReady() const noexcept
    {
        return (int) (writePos.load (std::memory_order_acquire) - readPos.load (std::memory_order_acquire));
    }

    /** Reader side: produce exactly numFrames into left/right (non-interleaved).
        Returns true if real audio was produced, false if output is silence (starved). */
    bool read (float* left, float* right, int numFrames) noexcept
    {
        const auto r = readPos.load (std::memory_order_relaxed);
        const auto ready = (int) (writePos.load (std::memory_order_acquire) - r);

        if (! primed) {
            if (ready < target) {
                std::memset (left, 0, sizeof (float) * (size_t) numFrames);
                std::memset (right, 0, sizeof (float) * (size_t) numFrames);
                return false;
            }
            primed = true;
            frac = 0.0;
            ratio = 1.0;
        }

        // proportional controller on fill level, heavily smoothed
        const double err = (double) (ready - target) / (double) target;
        const double wanted = 1.0 + std::clamp (err * 0.002, -maxRatioDev, maxRatioDev);
        ratio += (wanted - ratio) * 0.05;

        const double needed = frac + ratio * (double) numFrames;
        const int needFrames = (int) std::ceil (needed) + 1; // +1 for linear interpolation lookahead

        if (needFrames > ready || needFrames * numChannels > (int) scratch.size()) {
            // underrun: emit silence and re-prime to avoid stutter loops
            underruns.fetch_add (1, std::memory_order_relaxed);
            primed = false;
            std::memset (left, 0, sizeof (float) * (size_t) numFrames);
            std::memset (right, 0, sizeof (float) * (size_t) numFrames);
            return false;
        }

        for (int i = 0; i < needFrames; ++i) {
            const auto idx = (size_t) ((r + (uint64_t) i) % (uint64_t) capacity) * numChannels;
            scratch[(size_t) i * 2]     = ring[idx];
            scratch[(size_t) i * 2 + 1] = ring[idx + 1];
        }

        double pos = frac;
        for (int i = 0; i < numFrames; ++i) {
            const int i0 = (int) pos;
            const float t = (float) (pos - i0);
            const float* a = &scratch[(size_t) i0 * 2];
            left[i]  = a[0] + (a[2] - a[0]) * t;
            right[i] = a[1] + (a[3] - a[1]) * t;
            pos += ratio;
        }

        const int consumed = (int) pos;
        frac = pos - consumed;
        readPos.store (r + (uint64_t) consumed, std::memory_order_release);
        return true;
    }

    void reset() noexcept
    {
        readPos.store (writePos.load());
        primed = false;
    }

    double getCurrentRatio() const noexcept { return ratio; }
    int getTarget() const noexcept { return target; }
    int getUnderrunCount() const noexcept { return underruns.load(); }
    int getOverrunCount() const noexcept { return overruns.load(); }

    static constexpr double maxRatioDev = 0.002;

private:
    std::vector<float> ring;
    std::vector<float> scratch;
    int capacity = 0;
    int target = 0;
    std::atomic<uint64_t> writePos { 0 };
    std::atomic<uint64_t> readPos { 0 };
    std::atomic<int> underruns { 0 };
    std::atomic<int> overruns { 0 };

    // reader-only state
    double frac = 0.0;
    double ratio = 1.0;
    bool primed = false;
};

} // namespace tailsoncale
