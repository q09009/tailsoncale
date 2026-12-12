// SPDX-License-Identifier: GPLv3-or-later
// TailSONcale - Android system audio capture (AudioPlaybackCapture, Android 10+).
//
// Records what other apps play (media, game and unknown usages) through the official
// AudioPlaybackCapture API. Apps that opt out of capture and DRM-protected audio are never
// captured. TailSONcale's own uid is excluded, so audio received from other devices and
// played here is not sent back (no retransmission loop).

package com.sonosaurus.sonobus;

import android.annotation.TargetApi;
import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioPlaybackCaptureConfiguration;
import android.media.AudioRecord;
import android.media.projection.MediaProjection;
import android.os.Build;
import android.os.Process;
import android.util.Log;

@TargetApi(Build.VERSION_CODES.Q)
public class PlaybackCapture
{
    private final static String TAG = "TailSONcale";

    // states reported to C++ (keep in sync with SystemAudioCapture.cpp)
    public static final int STATE_STOPPED = 0;
    public static final int STATE_RUNNING = 1;
    public static final int STATE_DECLINED = 2;
    public static final int STATE_FAILED = 3;
    public static final int STATE_PROJECTION_ENDED = 4;

    static native void nativeOnCapturedAudio (float[] interleaved, int frames);
    static native void nativeOnCaptureState (int state, String message);

    static void reportState (int state, String message)
    {
        try {
            nativeOnCaptureState (state, message != null ? message : "");
        } catch (UnsatisfiedLinkError e) {
            Log.w(TAG, "capture state not delivered: " + e);
        }
    }

    private final MediaProjection projection;
    private AudioRecord record;
    private Thread thread;
    private volatile boolean stopRequested;
    private int sampleRate;

    PlaybackCapture (MediaProjection projection)
    {
        this.projection = projection;
    }

    int getSampleRate() { return sampleRate; }

    /** (Re)starts recording at the given rate; returns false (and reports STATE_FAILED) on error. */
    synchronized boolean start (int rate)
    {
        stopRecording();

        try {
            AudioPlaybackCaptureConfiguration config = new AudioPlaybackCaptureConfiguration.Builder(projection)
                .addMatchingUsage(AudioAttributes.USAGE_MEDIA)
                .addMatchingUsage(AudioAttributes.USAGE_GAME)
                .addMatchingUsage(AudioAttributes.USAGE_UNKNOWN)
                .excludeUid(Process.myUid())
                .build();

            AudioFormat format = new AudioFormat.Builder()
                .setEncoding(AudioFormat.ENCODING_PCM_FLOAT)
                .setSampleRate(rate)
                .setChannelMask(AudioFormat.CHANNEL_IN_STEREO)
                .build();

            int minBytes = AudioRecord.getMinBufferSize(rate, AudioFormat.CHANNEL_IN_STEREO, AudioFormat.ENCODING_PCM_FLOAT);
            int bytes = Math.max(minBytes, rate / 10 * 2 * 4); // >= 100 ms

            record = new AudioRecord.Builder()
                .setAudioFormat(format)
                .setBufferSizeInBytes(bytes)
                .setAudioPlaybackCaptureConfig(config)
                .build();

            if (record.getState() != AudioRecord.STATE_INITIALIZED) {
                record.release();
                record = null;
                reportState(STATE_FAILED, "AudioRecord could not be initialised");
                return false;
            }

            record.startRecording();
        }
        catch (Exception e) { // SecurityException, IllegalArgumentException, UnsupportedOperationException
            Log.e(TAG, "playback capture start failed", e);
            if (record != null) { record.release(); record = null; }
            reportState(STATE_FAILED, e.getClass().getSimpleName() + ": " + e.getMessage());
            return false;
        }

        sampleRate = rate;
        stopRequested = false;
        final AudioRecord rec = record;
        final int chunkFrames = Math.max(64, rate / 100); // 10 ms reads
        thread = new Thread(() -> readLoop(rec, chunkFrames), "TailSONcale capture");
        thread.setPriority(Thread.MAX_PRIORITY);
        thread.start();

        reportState(STATE_RUNNING, "");
        return true;
    }

    private void readLoop (AudioRecord rec, int chunkFrames)
    {
        Process.setThreadPriority(Process.THREAD_PRIORITY_URGENT_AUDIO);
        float[] buf = new float[chunkFrames * 2];
        while (!stopRequested) {
            int n = rec.read(buf, 0, buf.length, AudioRecord.READ_BLOCKING);
            if (n < 0) {
                if (!stopRequested) reportState(STATE_FAILED, "AudioRecord read error " + n);
                break;
            }
            if (n >= 2) nativeOnCapturedAudio(buf, n / 2);
        }
    }

    private void stopRecording()
    {
        stopRequested = true;
        if (record != null) {
            try { record.stop(); } catch (IllegalStateException ignored) {}
        }
        if (thread != null) {
            try { thread.join(1000); } catch (InterruptedException ignored) {}
            thread = null;
        }
        if (record != null) {
            record.release();
            record = null;
        }
    }

    /** Stops recording and ends the projection. */
    synchronized void release()
    {
        stopRecording();
        try { projection.stop(); } catch (Exception ignored) {}
    }
}
