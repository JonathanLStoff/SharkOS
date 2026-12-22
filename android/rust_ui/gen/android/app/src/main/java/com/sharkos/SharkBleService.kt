package com.sharkos

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.os.Build
import android.os.IBinder
import android.os.PowerManager
import androidx.core.app.NotificationCompat

/**
 * Low-priority foreground service keeping SharkOS's BLE GATT connection and
 * reconnect loop alive during screen-off captures and app switches.
 */
class SharkBleService : Service() {
  private var wakeLock: PowerManager.WakeLock? = null

  override fun onCreate() {
    super.onCreate()
    ensureChannel()
  }

  override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
    when (intent?.action) {
      ACTION_STOP -> {
        releaseWakeLock()
        stopForeground(STOP_FOREGROUND_REMOVE)
        stopSelf()
        onDisconnectRequested?.invoke()
        return START_NOT_STICKY
      }
      ACTION_UPDATE -> {
        val text = intent.getStringExtra(EXTRA_STATUS) ?: "Connected · SharkOS"
        val mgr = getSystemService(Context.NOTIFICATION_SERVICE) as NotificationManager
        mgr.notify(NOTIF_ID, buildNotification(text))
        return START_STICKY
      }
      else -> {
        val text = intent?.getStringExtra(EXTRA_STATUS) ?: "Keeping BLE link alive"
        val notif = buildNotification(text)
        if (Build.VERSION.SDK_INT >= 34) {
          startForeground(NOTIF_ID, notif, ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE)
        } else {
          startForeground(NOTIF_ID, notif)
        }
        acquireWakeLock()
        return START_STICKY
      }
    }
  }

  override fun onBind(intent: Intent?): IBinder? = null

  override fun onDestroy() {
    releaseWakeLock()
    super.onDestroy()
  }

  private fun acquireWakeLock() {
    if (wakeLock?.isHeld == true) return
    val pm = getSystemService(Context.POWER_SERVICE) as? PowerManager ?: return
    wakeLock = pm.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "SharkOS:BleKeepAlive").apply {
      setReferenceCounted(false)
      acquire(30 * 60 * 1000L) // scoped 30-min safety timeout
    }
  }

  private fun releaseWakeLock() {
    try {
      if (wakeLock?.isHeld == true) wakeLock?.release()
    } catch (_: Exception) {}
    wakeLock = null
  }

  private fun ensureChannel() {
    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
      val ch = NotificationChannel(
        CHANNEL_ID,
        "SharkOS BLE Link",
        NotificationManager.IMPORTANCE_LOW
      ).apply {
        description = "Keeps the ESP32-S3 BLE connection alive in background"
      }
      val mgr = getSystemService(Context.NOTIFICATION_SERVICE) as NotificationManager
      mgr.createNotificationChannel(ch)
    }
  }

  private fun buildNotification(statusText: String): Notification {
    val openIntent = Intent(this, MainActivity::class.java).apply {
      flags = Intent.FLAG_ACTIVITY_SINGLE_TOP or Intent.FLAG_ACTIVITY_CLEAR_TOP
    }
    val openPi = PendingIntent.getActivity(
      this, 0, openIntent,
      PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
    )
    val stopIntent = Intent(this, SharkBleService::class.java).apply { action = ACTION_STOP }
    val stopPi = PendingIntent.getService(
      this, 1, stopIntent,
      PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
    )
    return NotificationCompat.Builder(this, CHANNEL_ID)
      .setContentTitle("SharkOS")
      .setContentText(statusText)
      .setSmallIcon(android.R.drawable.stat_sys_data_bluetooth)
      .setOngoing(true)
      .setOnlyAlertOnce(true)
      .setContentIntent(openPi)
      .addAction(0, "Disconnect", stopPi)
      .build()
  }

  companion object {
    const val CHANNEL_ID = "sharkos_ble_link"
    const val NOTIF_ID = 7042
    const val ACTION_START = "com.sharkos.BLE_KEEPALIVE_START"
    const val ACTION_UPDATE = "com.sharkos.BLE_KEEPALIVE_UPDATE"
    const val ACTION_STOP = "com.sharkos.BLE_KEEPALIVE_STOP"
    const val EXTRA_STATUS = "status"

    @Volatile var onDisconnectRequested: (() -> Unit)? = null

    fun start(ctx: Context, status: String) {
      val i = Intent(ctx, SharkBleService::class.java).apply {
        action = ACTION_START
        putExtra(EXTRA_STATUS, status)
      }
      if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) ctx.startForegroundService(i)
      else ctx.startService(i)
    }

    fun update(ctx: Context, status: String) {
      val i = Intent(ctx, SharkBleService::class.java).apply {
        action = ACTION_UPDATE
        putExtra(EXTRA_STATUS, status)
      }
      try { ctx.startService(i) } catch (_: Exception) {}
    }

    fun stop(ctx: Context) {
      val i = Intent(ctx, SharkBleService::class.java).apply { action = ACTION_STOP }
      try { ctx.startService(i) } catch (_: Exception) {}
    }
  }
}
