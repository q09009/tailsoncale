// SPDX-License-Identifier: GPLv3-or-later
// Copyright (C) 2020 Jesse Chappell

package com.sonosaurus.sonobus;

import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Notification;
import android.app.Service;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.media.projection.MediaProjection;
import android.media.projection.MediaProjectionManager;
import android.os.Build;
import android.os.Handler;
import android.os.IBinder;
import android.os.Binder;
import android.os.Looper;

import android.util.Log;

public class SonoBusService extends Service {

     private final static String TAG = "SonoBus";
    private final static String FOREGROUND_CHANNEL_ID = "foreground_audio_sonobus";
    private NotificationManager mNotificationManager;
    
    public static final int NOTIFICATION_ID_FOREGROUND_SERVICE = 8468343;

    private IBinder mBinder = new MyBinder();
    
    @Override
    public IBinder onBind(Intent intent) {
        return mBinder;
    }
    @Override
    public void onCreate() {
        super.onCreate();

        if (BuildConfig.DEBUG) Log.d(TAG, "SonoBus service created");            

        mNotificationManager = (NotificationManager) getSystemService(NOTIFICATION_SERVICE);
        
        //doStartForeground();
    }
    
    // TailSONcale: audio playback capture session (Android 10+), kept across engine restarts
    private boolean foregroundRequested = false;
    private MediaProjection mProjection = null;
    private PlaybackCapture mCapture = null;
    private boolean mStoppingCapture = false;

    public void makeForegroundActive(boolean flag) 
    {
        foregroundRequested = flag;
        if (flag || mCapture != null) {
            doStartForeground();
        }
        else {
            stopForeground(true);
        }
    }

    boolean isCaptureActive() { return mCapture != null; }

    /** Starts (or re-rates) playback capture with a granted MediaProjection consent result. */
    void startPlaybackCapture(int resultCode, Intent data, int sampleRate)
    {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.Q) {
            PlaybackCapture.reportState(PlaybackCapture.STATE_FAILED, "Requires Android 10 or later");
            return;
        }
        releaseCapture();

        // a media projection may only be obtained while a foreground service of type mediaProjection runs
        mCapture = null;
        mProjection = null;
        try {
            startForegroundTyped(true);
            MediaProjectionManager mpm = (MediaProjectionManager) getSystemService(MEDIA_PROJECTION_SERVICE);
            mProjection = mpm.getMediaProjection(resultCode, data);
        } catch (Exception e) {
            Log.e(TAG, "getMediaProjection failed", e);
            mProjection = null;
        }
        if (mProjection == null) {
            restoreForeground();
            PlaybackCapture.reportState(PlaybackCapture.STATE_FAILED, "MediaProjection unavailable");
            return;
        }

        mProjection.registerCallback(new MediaProjection.Callback() {
            @Override
            public void onStop() {
                // ended by the system or the user (e.g. "stop sharing" in the status bar)
                if (mStoppingCapture) return;
                new Handler(Looper.getMainLooper()).post(() -> {
                    releaseCapture();
                    PlaybackCapture.reportState(PlaybackCapture.STATE_PROJECTION_ENDED, "");
                });
            }
        }, new Handler(Looper.getMainLooper()));

        mCapture = new PlaybackCapture(mProjection);
        if (!mCapture.start(sampleRate)) {
            releaseCapture();
        }
    }

    /** Restarts recording at a new rate without asking for consent again. */
    void setCaptureSampleRate(int sampleRate)
    {
        if (mCapture == null) return;
        if (mCapture.getSampleRate() == sampleRate) {
            PlaybackCapture.reportState(PlaybackCapture.STATE_RUNNING, "");
            return;
        }
        if (!mCapture.start(sampleRate)) {
            releaseCapture();
        }
    }

    void stopPlaybackCapture()
    {
        releaseCapture();
        PlaybackCapture.reportState(PlaybackCapture.STATE_STOPPED, "");
    }

    private void releaseCapture()
    {
        if (mCapture != null) {
            mStoppingCapture = true;
            mCapture.release();
            mStoppingCapture = false;
            mCapture = null;
            mProjection = null;
            restoreForeground();
        }
    }

    private void restoreForeground()
    {
        if (foregroundRequested) startForegroundTyped(false);
        else stopForeground(true);
    }

    private void startForegroundTyped(boolean capturing)
    {
        Notification n = buildNotification(capturing);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            int type = ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK;
            if (capturing) type |= ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PROJECTION;
            startForeground(1555, n, type);
        } else {
            startForeground(1555, n);
        }
    }

    public void doStartForeground()
    {
        startForegroundTyped(mCapture != null);
    }

    private Notification buildNotification(boolean capturing)
    {
        Bitmap icon = BitmapFactory.decodeResource(getResources(),
                                                   R.drawable.icon);
        
        //Toast.makeText(this,"Creating Notification",Toast.LENGTH_SHORT).show();
        
        // handle build version above android oreo
        if (android.os.Build.VERSION.SDK_INT >= android.os.Build.VERSION_CODES.O &&
            mNotificationManager.getNotificationChannel(FOREGROUND_CHANNEL_ID) == null) {
            CharSequence name = "TailSONcale Audio"; //getString(R.string.text_name_notification);
            int importance = NotificationManager.IMPORTANCE_LOW;
            NotificationChannel channel = new NotificationChannel(FOREGROUND_CHANNEL_ID, name, importance);
            channel.enableVibration(false);
            mNotificationManager.createNotificationChannel(channel);
            //Log.d(TAG, "starting notification on O");            
        }
        
        Intent notificationIntent = new Intent(this, SonoBusActivity.class);
        notificationIntent.setAction(Intent.ACTION_MAIN);
        notificationIntent.addCategory(Intent.CATEGORY_LAUNCHER);
        notificationIntent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        
        // if min sdk goes below honeycomb
        /*if (android.os.Build.VERSION.SDK_INT >= android.os.Build.VERSION_CODES.HONEYCOMB) {
         notificationIntent.setFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
         } else {
         notificationIntent.setFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
         }*/
		 
        int immutableflag = 0x04000000; // done to avoid version checking
        
		PendingIntent pendingIntent = PendingIntent.getActivity(this, 0, notificationIntent, PendingIntent.FLAG_UPDATE_CURRENT | immutableflag);
        
        
        // TailSONcale: platform Notification.Builder (no androidx dependency needed)
        Notification.Builder notificationBuilder;
        if (android.os.Build.VERSION.SDK_INT >= android.os.Build.VERSION_CODES.O) {
            notificationBuilder = new Notification.Builder(this, FOREGROUND_CHANNEL_ID);
        } else {
            notificationBuilder = new Notification.Builder(this);
            notificationBuilder.setPriority(Notification.PRIORITY_LOW);
        }
        
        notificationBuilder.setContentTitle("TailSONcale")
        .setContentText(capturing ? "Sharing this phone's audio over your tailnet" : "Receiving / sending audio over your tailnet")
        .setOnlyAlertOnce(true)
        .setAutoCancel(true)
        .setCategory(Notification.CATEGORY_SERVICE)
        .setContentIntent(pendingIntent)
        .setSmallIcon(R.drawable.ic_notify)
        //.setPriority(Notification.PRIORITY_MAX)
        .setLargeIcon(Bitmap.createScaledBitmap(icon, 128, 128, false))
        .setOngoing(true).build();
        
        if (android.os.Build.VERSION.SDK_INT >= android.os.Build.VERSION_CODES.LOLLIPOP) {
            notificationBuilder.setVisibility(Notification.VISIBILITY_PUBLIC);
        }
        
        return notificationBuilder.build();
        
    }
    
    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {

        //doStartForeground();
        
        return START_STICKY;
    }
    @Override
    public void onDestroy() {
       if (BuildConfig.DEBUG) Log.d(TAG, "SonoBus service stopped");            
       if (mCapture != null) {
           mStoppingCapture = true;
           mCapture.release();
           mCapture = null;
           mProjection = null;
           PlaybackCapture.reportState(PlaybackCapture.STATE_STOPPED, "");
       }
    }
    
    public class MyBinder extends Binder {
        SonoBusService getService() {
            return SonoBusService.this;
        }
    }
    
}
