// SPDX-License-Identifier: GPLv3-or-later
// Copyright (C) 2020 Jesse Chappell


package com.sonosaurus.sonobus;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.content.ServiceConnection;
import android.content.ComponentName;
import android.os.IBinder;
import android.app.Activity;

import android.content.res.Configuration;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Bundle;
import android.os.Looper;
import android.os.Handler;
import android.os.ParcelUuid;
import android.os.Environment;
import android.os.Build;
import android.media.projection.MediaProjectionManager;
import android.view.*;
import android.graphics.*;
import java.util.*;
import java.io.*;

import  android.content.BroadcastReceiver;
import  android.content.IntentFilter;

import android.util.Log;
import java.lang.ref.WeakReference;



//==============================================================================
public class SonoBusActivity   extends Activity
{
    //==============================================================================
    private native void appNewIntent (Intent intent);
    private native void appOnResume();

    private final static String TAG = "SonoBus";
 
    SonoBusService sbService = null;

    //==============================================================================
    private native void constructNativeClass();
    private native void destroyNativeClass();

    private long cppCounterpartInstance;

    private boolean inForeground = true;

    @Override
    public final void onCreate (Bundle savedInstanceState)
    {
        super.onCreate (savedInstanceState);

        // call the native C++ class constructor
        constructNativeClass();
        
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.LOLLIPOP) {
            Window window = getWindow();
            window.addFlags(WindowManager.LayoutParams.FLAG_DRAWS_SYSTEM_BAR_BACKGROUNDS);
            window.setNavigationBarColor(Color.BLACK);
        }
    }

    

    @Override
    protected final void onDestroy()
    {
        if (BuildConfig.DEBUG) Log.d(TAG, "onDestroy");

        // call the native C++ class destructor
        destroyNativeClass();

        super.onDestroy();

        if (sbService != null) {
            // Detach the service connection.
            unbindService(mConnection);
        }

    }


    private ServiceConnection mConnection = new ServiceConnection() {
       @Override
       public void onServiceConnected(ComponentName componentName, IBinder iBinder) {
               SonoBusService.MyBinder myBinder = (SonoBusService.MyBinder) iBinder;
               sbService = myBinder.getService();
               if (BuildConfig.DEBUG) Log.v(TAG, "Got SonoBusService Connection");
               // now you have the instance of service.
               if (pendingCaptureData != null) {
                   Intent data = pendingCaptureData;
                   pendingCaptureData = null;
                   sbService.startPlaybackCapture(pendingCaptureResult, data, captureSampleRate);
               }
        }

        @Override
        public void onServiceDisconnected(ComponentName componentName) {
           sbService = null;
        }
    };

    // TailSONcale: system audio capture consent (MediaProjection), Android 10+
    private static final int REQUEST_PLAYBACK_CAPTURE = 0x7a5c;
    private boolean captureConsentPending = false;
    private boolean captureWanted = false;
    private int captureSampleRate = 48000;
    private int pendingCaptureResult = 0;
    private Intent pendingCaptureData = null;

    /** Called from C++: start sharing this phone's audio, asking for consent if no session is active. */
    public final void requestPlaybackCapture(final int sampleRate)
    {
        runOnUiThread(() -> {
            captureSampleRate = sampleRate;
            captureWanted = true;
            if (Build.VERSION.SDK_INT < Build.VERSION_CODES.Q) {
                PlaybackCapture.reportState(PlaybackCapture.STATE_FAILED, "Requires Android 10 or later");
                return;
            }
            if (sbService != null && sbService.isCaptureActive()) {
                sbService.setCaptureSampleRate(sampleRate);
                return;
            }
            if (captureConsentPending || pendingCaptureData != null) return; // rate is picked up when it resolves

            try {
                MediaProjectionManager mpm = (MediaProjectionManager) getSystemService(Context.MEDIA_PROJECTION_SERVICE);
                captureConsentPending = true;
                // Android 14+ offers "a single app" in the consent dialog, which would limit audio
                // capture to that one app. Request the whole display so all apps' audio is shared.
                Intent consent = (Build.VERSION.SDK_INT >= 34)
                        ? mpm.createScreenCaptureIntent(android.media.projection.MediaProjectionConfig.createConfigForDefaultDisplay())
                        : mpm.createScreenCaptureIntent();
                startActivityForResult(consent, REQUEST_PLAYBACK_CAPTURE);
            } catch (Exception e) {
                captureConsentPending = false;
                PlaybackCapture.reportState(PlaybackCapture.STATE_FAILED, e.toString());
            }
        });
    }

    /** Called from C++: end the capture session. */
    public final void stopPlaybackCapture()
    {
        runOnUiThread(() -> {
            captureWanted = false;
            pendingCaptureData = null;
            if (sbService != null) sbService.stopPlaybackCapture();
        });
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data)
    {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode != REQUEST_PLAYBACK_CAPTURE) return;

        captureConsentPending = false;
        if (!captureWanted) return; // sharing was turned off while the dialog was open
        if (resultCode != Activity.RESULT_OK || data == null) {
            PlaybackCapture.reportState(PlaybackCapture.STATE_DECLINED, "");
            return;
        }
        if (sbService != null) {
            sbService.startPlaybackCapture(resultCode, data, captureSampleRate);
        } else {
            // the service binds shortly after start; finish there
            pendingCaptureResult = resultCode;
            pendingCaptureData = data;
        }
    }


    private final void startSonoBusService()
    {
    	startService(new Intent(this, SonoBusService.class));
    	// bind to the service.
    	bindService(new Intent(this, SonoBusService.class), mConnection, Context.BIND_AUTO_CREATE);
	}
	
    @Override
       protected final void onStart()
       {
           super.onStart();

           // do this here to prevent issues starting service in background
           if (sbService == null) {
               int any_delay_in_ms = 1000; //1 Second delay
               new Handler(Looper.getMainLooper()).postDelayed(() -> {
                   startSonoBusService();
               }, any_delay_in_ms);
           }
       }


    public final void setForegroundServiceActive(boolean flag) 
    {
        if (sbService != null) {
            sbService.makeForegroundActive(flag);
        }
    }


    @Override
    protected void onNewIntent (Intent intent)
    {
        super.onNewIntent(intent);
        setIntent(intent);

        appNewIntent (intent);
    }
}
