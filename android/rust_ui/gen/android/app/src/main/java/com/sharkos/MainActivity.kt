package com.sharkos

import android.os.Bundle
import androidx.activity.enableEdgeToEdge
import android.webkit.WebView
import android.webkit.JavascriptInterface
import androidx.core.app.ActivityCompat
import android.content.pm.PackageManager
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import org.json.JSONArray
import org.json.JSONObject
import android.view.View
import android.annotation.SuppressLint
import java.util.UUID

class MainActivity : TauriActivity() {
  // Enable webview back-navigation handling so Android back button navigates menus
  override val handleBackNavigation: Boolean = true

  private var webViewRef: WebView? = null
  // BLE GATT persistent state
  private var currentGatt: android.bluetooth.BluetoothGatt? = null
  private var gattCallback: android.bluetooth.BluetoothGattCallback? = null
  @Volatile private var isGattConnected = false
  @Volatile private var notificationsEnabled = false
  @Volatile private var lastGattMac: String? = null
  private var reconnectAttempts = 0
  private val reconnectHandler = android.os.Handler(android.os.Looper.getMainLooper())
  private val reconnectRunnable = Runnable { attemptAutoReconnect() }
  // Filtered UUID BLE scan fallback state (rate-limited to >= 7s between scans)
  private var uuidScanCallback: android.bluetooth.le.ScanCallback? = null
  @Volatile private var isUuidScanning = false
  @Volatile private var lastUuidScanMs = 0L
  private val stopUuidScanRunnable = Runnable {
    stopUuidScanFallback()
    if (!isGattConnected && lastGattMac != null) {
      scheduleAutoReconnect()
    }
  }
  // BLE heartbeat & stale-link auto-recovery state
  @Volatile private var lastRxTimestampMs = 0L
  @Volatile private var lastRssiDbm = 0
  @Volatile private var lastMtu = 23
  @Volatile private var missedHeartbeats = 0
  @Volatile private var heartbeatRunning = false
  private val heartbeatRunnable = object : Runnable {
    override fun run() {
      if (!heartbeatRunning) return
      val gatt = currentGatt
      if (isGattConnected && notificationsEnabled && gatt != null) {
        val now = System.currentTimeMillis()
        val writeInFlight = (writeLatch != null && writeLatch!!.count > 0L)
        if (!writeInFlight && now - lastRxTimestampMs >= 4500L) {
          if (missedHeartbeats >= 2) {
            handleStaleBleLink(gatt)
            return
          }
          missedHeartbeats += 1
          val started = try { gatt.readRemoteRssi() } catch (_: Exception) { false }
          android.util.Log.d("sharkos_lib::MainActivity", "[heartbeat] readRemoteRssi=$started missed=$missedHeartbeats")
          if (!started && missedHeartbeats >= 2) {
            handleStaleBleLink(gatt)
            return
          }
        } else if (now - lastRxTimestampMs < 4500L) {
          missedHeartbeats = 0
        }
      }
      if (heartbeatRunning) {
        reconnectHandler.postDelayed(this, 5000L)
      }
    }
  }

  private fun startHeartbeat() {
    missedHeartbeats = 0
    lastRxTimestampMs = System.currentTimeMillis()
    if (heartbeatRunning) return
    heartbeatRunning = true
    reconnectHandler.removeCallbacks(heartbeatRunnable)
    reconnectHandler.postDelayed(heartbeatRunnable, 5000L)
    android.util.Log.i("sharkos_lib::MainActivity", "[heartbeat] started (5s interval)")
  }

  private fun stopHeartbeat() {
    heartbeatRunning = false
    missedHeartbeats = 0
    reconnectHandler.removeCallbacks(heartbeatRunnable)
  }

  @SuppressLint("MissingPermission")
  private fun handleStaleBleLink(gatt: android.bluetooth.BluetoothGatt) {
    android.util.Log.w("sharkos_lib::MainActivity", "[heartbeat] stale link detected — refreshing cache & reconnecting")
    stopHeartbeat()
    isGattConnected = false
    notificationsEnabled = false
    resetChunkBuffer("stale_link")
    emitBleState(false)
    writeLatch?.countDown()
    refreshGattCache(gatt)
    try { gatt.disconnect(); gatt.close() } catch (_: Exception) {}
    if (currentGatt === gatt) currentGatt = null
    if (lastGattMac != null) {
      scheduleAutoReconnect()
    }
  }
  // Per-write synchronization (only one outstanding write at a time from JNI)
  // Per-write synchronization + serialized FIFO command queue (max 16, 15s TTL)
  private data class QueuedCmd(
    val payload: String,
    val idempotent: Boolean,
    val enqueuedAtMs: Long,
    var retriesLeft: Int = 1
  )
  private val writeSerializeLock = java.util.concurrent.locks.ReentrantLock(true)
  private val retryQueueLock = Any()
  private val retryQueue = java.util.ArrayDeque<QueuedCmd>()

  private fun isIdempotentCommand(payload: String): Boolean {
    return try {
      val cmd = JSONObject(payload).optString("command", "")
      cmd in setOf(
        "pair.set", "diag.get", "sys.info", "tx.power.get",
        "gpio.read", "dht.read", "gps.read", "i2c.scan.once"
      )
    } catch (_: Exception) {
      false
    }
  }

  private fun enqueueRetryIfSafe(payload: String) {
    if (!isIdempotentCommand(payload)) {
      android.util.Log.i("sharkos_lib::MainActivity", "[cmdQueue] skipping retry for non-idempotent payload")
      return
    }
    synchronized(retryQueueLock) {
      val now = System.currentTimeMillis()
      while (retryQueue.isNotEmpty() && now - retryQueue.first().enqueuedAtMs > 15_000L) {
        retryQueue.removeFirst()
      }
      if (retryQueue.size >= 16) retryQueue.removeFirst()
      retryQueue.addLast(QueuedCmd(payload, idempotent = true, enqueuedAtMs = now))
      android.util.Log.i("sharkos_lib::MainActivity", "[cmdQueue] queued idempotent retry (size=${retryQueue.size})")
    }
  }

  private fun popNextValidRetry(): String? {
    synchronized(retryQueueLock) {
      val now = System.currentTimeMillis()
      while (retryQueue.isNotEmpty()) {
        val next = retryQueue.removeFirst()
        if (now - next.enqueuedAtMs <= 15_000L && next.idempotent && next.retriesLeft > 0) {
          next.retriesLeft -= 1
          return next.payload
        }
      }
      return null
    }
  }

  @Volatile private var pendingPayload: String? = null
  private var writeLatch: java.util.concurrent.CountDownLatch? = null
  private var writeOk: java.util.concurrent.atomic.AtomicBoolean? = null
  // BLE UUIDs (class-level to avoid re-parsing)
  private val svcUuid: java.util.UUID = java.util.UUID.fromString("4fafc201-1fbd-459e-8fcc-c5c9c331914b")
  private val cmdCharUuid: java.util.UUID = java.util.UUID.fromString("2a73f2c0-1fbd-459e-8fcc-c5c9c331914c")
  private val statusCharUuid: java.util.UUID = java.util.UUID.fromString("3a2743a1-1fbd-459e-8fcc-c5c9c331914d")
  private val cccdUuid: java.util.UUID = java.util.UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")

  // Local Android SensorManager state (accelerometer)
  private var sensorManager: android.hardware.SensorManager? = null
  private var accelListener: android.hardware.SensorEventListener? = null
  @Volatile private var lastSensorEmitMs = 0L

  private val chunkLock = Any()
  private val chunkBuffer = StringBuilder()
  private var expectedChunks = 0
  private var lastChunkIdx = -1
  private var lastChunkMs = 0L
  @Volatile private var droppedChunkSeqs = 0

  private fun resetChunkBuffer(reason: String? = null) {
    synchronized(chunkLock) {
      if (expectedChunks > 0 || chunkBuffer.isNotEmpty()) {
        if (reason != null) {
          droppedChunkSeqs += 1
          android.util.Log.w("sharkos_lib::MainActivity", "[chunkWatchdog] reset ($reason); droppedChunkSeqs=$droppedChunkSeqs")
        }
      }
      chunkBuffer.setLength(0)
      expectedChunks = 0
      lastChunkIdx = -1
      lastChunkMs = 0L
    }
  }

  /**
   * Helper invoked from BLE callback when a notification arrives. Reassembles
   * `CHK:i/n:slice` multi-packet frames so MTU=256 devices never truncate JSON,
   * enforces a 2s watchdog + strict sequence ordering + 64 KB cap,
   * and emits `radio-signal` to the frontend.
   */
  private fun handleRadioNotification(bytes: ByteArray) {
    android.util.Log.i("sharkos_lib::MainActivity", "[handleRadioNotification] got ${bytes.size} bytes")
    // Binary protobuf telemetry frame starts with 0xAA 0x55
    if (bytes.size >= 4 && bytes[0] == 0xAA.toByte() && bytes[1] == 0x55.toByte()) {
      val b64 = android.util.Base64.encodeToString(bytes, android.util.Base64.NO_WRAP)
      val quoted = JSONObject.quote("PROTO:$b64")
      webViewRef?.post {
        webViewRef?.evaluateJavascript("window.dispatchEvent(new CustomEvent('radio-signal', { detail: $quoted }));", null)
      }
      return
    }

    val text = try { String(bytes, Charsets.UTF_8) } catch (_: Exception) { return }
    val fullText: String = if (text.startsWith("CHK:")) {
      val secondColon = text.indexOf(':', 4)
      val slash = text.indexOf('/', 4)
      if (slash in 5 until secondColon) {
        val idx = text.substring(4, slash).toIntOrNull() ?: -1
        val total = text.substring(slash + 1, secondColon).toIntOrNull() ?: -1
        val slice = text.substring(secondColon + 1)
        if (total !in 1..64 || idx !in 0 until total) {
          resetChunkBuffer("invalid_header:$idx/$total")
          return
        }
        val now = System.currentTimeMillis()
        val complete: String? = synchronized(chunkLock) {
          if (expectedChunks > 0 && now - lastChunkMs > 2000L) {
            droppedChunkSeqs += 1
            android.util.Log.w("sharkos_lib::MainActivity", "[chunkWatchdog] timeout (>2s) discarding stale $expectedChunks-chunk buffer")
            chunkBuffer.setLength(0)
            expectedChunks = 0
            lastChunkIdx = -1
          }
          if (idx == 0) {
            if (expectedChunks > 0) {
              droppedChunkSeqs += 1
              android.util.Log.w("sharkos_lib::MainActivity", "[chunkWatchdog] new seq started before prev finished")
            }
            chunkBuffer.setLength(0)
            expectedChunks = total
            lastChunkIdx = -1
          } else if (expectedChunks != total || idx != lastChunkIdx + 1) {
            droppedChunkSeqs += 1
            android.util.Log.w("sharkos_lib::MainActivity", "[chunkWatchdog] out_of_order got $idx/$total expected ${lastChunkIdx + 1}/$expectedChunks; droppedChunkSeqs=$droppedChunkSeqs")
            chunkBuffer.setLength(0)
            expectedChunks = 0
            lastChunkIdx = -1
            lastChunkMs = 0L
            return@synchronized null
          }
          if (chunkBuffer.length + slice.length > 65536) {
            droppedChunkSeqs += 1
            android.util.Log.w("sharkos_lib::MainActivity", "[chunkWatchdog] max_size_exceeded (>64KB)")
            chunkBuffer.setLength(0)
            expectedChunks = 0
            lastChunkIdx = -1
            lastChunkMs = 0L
            return@synchronized null
          }
          chunkBuffer.append(slice)
          lastChunkIdx = idx
          lastChunkMs = now
          if (idx + 1 < expectedChunks) {
            null
          } else {
            val done = chunkBuffer.toString()
            chunkBuffer.setLength(0)
            expectedChunks = 0
            lastChunkIdx = -1
            lastChunkMs = 0L
            android.util.Log.i("sharkos_lib::MainActivity", "[handleRadioNotification] reassembled $total chunks (${done.length} chars)")
            done
          }
        }
        complete ?: return
      } else {
        text
      }
    } else {
      synchronized(chunkLock) {
        if (expectedChunks > 0 && System.currentTimeMillis() - lastChunkMs > 2000L) {
          droppedChunkSeqs += 1
          android.util.Log.w("sharkos_lib::MainActivity", "[chunkWatchdog] timeout (>2s) before non-CHK frame")
          chunkBuffer.setLength(0)
          expectedChunks = 0
          lastChunkIdx = -1
          lastChunkMs = 0L
        }
      }
      text
    }

    val payload = JSONObject.quote(fullText)
    webViewRef?.post {
      webViewRef?.evaluateJavascript("window.dispatchEvent(new CustomEvent('radio-signal', { detail: $payload }));", null)
    }
  }

  // Persistent bounded error ring log (200 entries max, 1 KB stack cap)
  private val errorLogLock = Any()
  private val errorLogFile by lazy { java.io.File(filesDir, "sharkos_error_ring.json") }

  private fun sanitizeErrorText(raw: String, maxLen: Int = 1024): String {
    val redacted = raw.replace(Regex("(?i)(pin|password|pass|secret|token)(\"\\s*:\\s*\"|=)[^\"\\s,&]+")) { m ->
      "${m.groupValues[1]}${m.groupValues[2]}[REDACTED]"
    }
    return if (redacted.length > maxLen) redacted.substring(0, maxLen) + "…" else redacted
  }

  private fun appendErrorLogEntry(source: String, message: String, stack: String = "", tab: String = "") {
    try {
      synchronized(errorLogLock) {
        val arr = if (errorLogFile.exists()) {
          try { JSONArray(errorLogFile.readText(Charsets.UTF_8)) } catch (_: Exception) { JSONArray() }
        } else JSONArray()
        val entry = JSONObject()
        entry.put("ts", System.currentTimeMillis())
        entry.put("source", sanitizeErrorText(source, 40))
        entry.put("message", sanitizeErrorText(message, 400))
        entry.put("stack", sanitizeErrorText(stack, 1024))
        entry.put("tab", sanitizeErrorText(tab, 40))
        arr.put(entry)
        val trimmed = if (arr.length() > 200) {
          val out = JSONArray()
          for (i in (arr.length() - 200) until arr.length()) out.put(arr.get(i))
          out
        } else arr
        val tmp = java.io.File(filesDir, "sharkos_error_ring.json.tmp")
        tmp.writeText(trimmed.toString(), Charsets.UTF_8)
        tmp.renameTo(errorLogFile)
      }
    } catch (_: Exception) {}
  }

  private fun readErrorLogJson(): String {
    return try {
      synchronized(errorLogLock) {
        if (errorLogFile.exists()) errorLogFile.readText(Charsets.UTF_8) else "[]"
      }
    } catch (_: Exception) { "[]" }
  }

  private fun clearErrorLogEntries() {
    try {
      synchronized(errorLogLock) {
        if (errorLogFile.exists()) errorLogFile.delete()
      }
    } catch (_: Exception) {}
  }

  override fun onCreate(savedInstanceState: Bundle?) {
    enableEdgeToEdge()
    super.onCreate(savedInstanceState)
    val prevHandler = Thread.getDefaultUncaughtExceptionHandler()
    Thread.setDefaultUncaughtExceptionHandler { thread, throwable ->
      appendErrorLogEntry(
        "kotlin:${thread.name}",
        throwable.message ?: throwable.javaClass.simpleName,
        android.util.Log.getStackTraceString(throwable)
      )
      prevHandler?.uncaughtException(thread, throwable)
    }
    applyImmersiveMode()
  }

  override fun onWebViewCreate(webView: WebView) {
    super.onWebViewCreate(webView)
    webViewRef = webView

    // Add a small JS bridge for requesting runtime permissions from the frontend
    webView.addJavascriptInterface(object {
      @JavascriptInterface
      fun hasPermissions(permissionsJson: String): Boolean {
        return try {
          val arr = JSONArray(permissionsJson)
          val perms = Array(arr.length()) { i -> arr.getString(i) }
          PermissionHelper.hasPermissions(this@MainActivity, perms)
        } catch (e: Exception) {
          false
        }
      }

      @JavascriptInterface
      fun requestPermissions(permissionsJson: String) {
        try {
          val arr = JSONArray(permissionsJson)
          val perms = Array(arr.length()) { i -> arr.getString(i) }
          val toRequest = perms.filter { p -> !PermissionHelper.hasPermissions(this@MainActivity, arrayOf(p)) }
          if (toRequest.isNotEmpty()) {
            // requestPermissions MUST run on the UI thread or Android silently ignores it
            this@MainActivity.runOnUiThread {
              ActivityCompat.requestPermissions(this@MainActivity, toRequest.toTypedArray(), PERMISSION_REQUEST_CODE)
            }
          } else {
            val res = JSONObject()
            res.put("granted", true)
            webViewRef?.post { webViewRef?.evaluateJavascript("window.dispatchEvent(new CustomEvent('permissions-result', { detail: ${res.toString()} }));", null) }
          }
        } catch (e: Exception) {
          val res = JSONObject()
          res.put("error", e.message)
          webViewRef?.post { webViewRef?.evaluateJavascript("window.dispatchEvent(new CustomEvent('permissions-result', { detail: ${res.toString()} }));", null) }
        }
      }

      @JavascriptInterface
      fun logError(source: String, message: String, stack: String, tab: String) {
        appendErrorLogEntry(source, message, stack, tab)
      }

      @JavascriptInterface
      fun getErrorLog(): String = readErrorLogJson()

      @JavascriptInterface
      fun clearErrorLog() {
        clearErrorLogEntries()
      }

      @JavascriptInterface
      fun getBleStats(): String {
        val obj = JSONObject()
        obj.put("connected", isGattConnected)
        obj.put("notifications", notificationsEnabled)
        obj.put("rssi_dbm", lastRssiDbm)
        obj.put("reconnect_attempts", reconnectAttempts)
        obj.put("missed_heartbeats", missedHeartbeats)
        obj.put("dropped_chunk_seqs", droppedChunkSeqs)
        return obj.toString()
      }

      @JavascriptInterface
      fun setBleKeepAlive(enabled: Boolean) {
        try {
          if (enabled) {
            SharkBleService.onDisconnectRequested = {
              stopHeartbeat()
              stopUuidScanFallback()
              try { currentGatt?.disconnect(); currentGatt?.close() } catch (_: Exception) {}
              currentGatt = null
              isGattConnected = false
              notificationsEnabled = false
              emitBleState(false)
            }
            SharkBleService.start(this@MainActivity, if (isGattConnected) "Connected · SharkOS" else "Waiting for SharkOS")
          } else {
            SharkBleService.stop(this@MainActivity)
          }
        } catch (e: Exception) {
          android.util.Log.w("sharkos_lib::MainActivity", "setBleKeepAlive error: ${e.message}")
        }
      }

      @JavascriptInterface
      fun setWifiFailover(enabled: Boolean) {
        wifiFailoverEnabled = enabled
        if (!enabled) closeWifiTcp()
      }
    }, "AndroidBridge")

    webView.post { applyImmersiveMode() }
  }

  override fun onWindowFocusChanged(hasFocus: Boolean) {
    super.onWindowFocusChanged(hasFocus)
    if (hasFocus) {
      applyImmersiveMode()
    }
  }

  @Deprecated("Deprecated in Java")
  override fun onBackPressed() {
    val webView = webViewRef
    if (webView != null && webView.canGoBack()) {
      webView.goBack()
      return
    }
    super.onBackPressed()
  }

  private fun applyImmersiveMode() {
    WindowCompat.setDecorFitsSystemWindows(window, false)
    val controller = WindowInsetsControllerCompat(window, window.decorView)
    controller.hide(WindowInsetsCompat.Type.statusBars() or WindowInsetsCompat.Type.navigationBars())
    controller.systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
  }

  override fun onRequestPermissionsResult(requestCode: Int, permissions: Array<String>, grantResults: IntArray) {
    super.onRequestPermissionsResult(requestCode, permissions, grantResults)
    val obj = JSONObject()
    val granted = JSONObject()
    for (i in permissions.indices) {
      granted.put(permissions[i], grantResults[i] == PackageManager.PERMISSION_GRANTED)
    }
    obj.put("granted", granted)
    webViewRef?.post { webViewRef?.evaluateJavascript("window.dispatchEvent(new CustomEvent('permissions-result', { detail: ${obj.toString()} }));", null) }
  }

  // ---------- BLE GATT helpers ----------

  @SuppressLint("MissingPermission")
  private fun writePendingCommand(gatt: android.bluetooth.BluetoothGatt) {
    val payload = pendingPayload
    if (payload == null) {
      android.util.Log.i("sharkos_lib::MainActivity", "writePendingCommand: no pending payload")
      writeLatch?.countDown()
      return
    }
    val svc = gatt.getService(svcUuid)
    if (svc == null) {
      android.util.Log.i("sharkos_lib::MainActivity", "writePendingCommand: service not found")
      writeLatch?.countDown()
      return
    }
    val ch = svc.getCharacteristic(cmdCharUuid)
    if (ch == null) {
      android.util.Log.i("sharkos_lib::MainActivity", "writePendingCommand: cmd char not found")
      writeLatch?.countDown()
      return
    }
    ch.value = payload.toByteArray(Charsets.UTF_8)
    val ok = gatt.writeCharacteristic(ch)
    android.util.Log.i("sharkos_lib::MainActivity", "writePendingCommand: writeCharacteristic('$payload') = $ok")
    if (!ok) writeLatch?.countDown()
  }

  @SuppressLint("MissingPermission")
  private fun enableNotificationsOnStatusChar(gatt: android.bluetooth.BluetoothGatt): Boolean {
    val svc = gatt.getService(svcUuid)
    if (svc == null) {
      android.util.Log.i("sharkos_lib::MainActivity", "enableNotifications: service not found")
      return false
    }
    val statusCh = svc.getCharacteristic(statusCharUuid)
    if (statusCh == null) {
      android.util.Log.i("sharkos_lib::MainActivity", "enableNotifications: status char not found")
      return false
    }
    gatt.setCharacteristicNotification(statusCh, true)
    val desc = statusCh.getDescriptor(cccdUuid)
    if (desc == null) {
      android.util.Log.i("sharkos_lib::MainActivity", "enableNotifications: CCCD descriptor not found")
      return false
    }
    desc.value = android.bluetooth.BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
    val ok = gatt.writeDescriptor(desc)
    android.util.Log.i("sharkos_lib::MainActivity", "enableNotifications: writeDescriptor = $ok")
    return ok
  }

  @SuppressLint("MissingPermission")
  private fun refreshGattCache(gatt: android.bluetooth.BluetoothGatt?) {
    if (gatt == null) return
    try {
      val m = gatt.javaClass.getMethod("refresh")
      val ok = m.invoke(gatt) as? Boolean ?: false
      android.util.Log.i("sharkos_lib::MainActivity", "refreshGattCache=$ok")
    } catch (_: Exception) {}
  }

  @SuppressLint("MissingPermission")
  private fun scheduleAutoReconnect() {
    val delayMs = when {
      reconnectAttempts < 2 -> 2000L
      reconnectAttempts < 5 -> 3000L
      reconnectAttempts < 10 -> 5000L
      else -> 8000L
    }
    reconnectAttempts += 1
    android.util.Log.i("sharkos_lib::MainActivity", "scheduling auto-reconnect #$reconnectAttempts in ${delayMs}ms")
    emitBleLinkStats()
    reconnectHandler.removeCallbacks(reconnectRunnable)
    reconnectHandler.postDelayed(reconnectRunnable, delayMs)
  }

  @SuppressLint("MissingPermission")
  private fun stopUuidScanFallback() {
    if (!isUuidScanning) return
    isUuidScanning = false
    reconnectHandler.removeCallbacks(stopUuidScanRunnable)
    val cb = uuidScanCallback ?: return
    uuidScanCallback = null
    try {
      val mgr = getSystemService(android.content.Context.BLUETOOTH_SERVICE) as? android.bluetooth.BluetoothManager
      mgr?.adapter?.bluetoothLeScanner?.stopScan(cb)
      android.util.Log.i("sharkos_lib::MainActivity", "[uuidScanFallback] stopped")
    } catch (_: Exception) {}
  }

  @SuppressLint("MissingPermission")
  private fun startUuidScanFallback(adapter: android.bluetooth.BluetoothAdapter): Boolean {
    if (isUuidScanning || isGattConnected) return false
    val now = System.currentTimeMillis()
    if (now - lastUuidScanMs < 7000L) return false // respect Android 5-scans/30s throttle
    if (android.os.Build.VERSION.SDK_INT >= 31 &&
      ActivityCompat.checkSelfPermission(this, android.Manifest.permission.BLUETOOTH_SCAN) != PackageManager.PERMISSION_GRANTED
    ) {
      android.util.Log.w("sharkos_lib::MainActivity", "[uuidScanFallback] BLUETOOTH_SCAN denied — falling back to direct MAC retry")
      return false
    }
    val scanner = adapter.bluetoothLeScanner ?: return false
    val filter = android.bluetooth.le.ScanFilter.Builder()
      .setServiceUuid(android.os.ParcelUuid(svcUuid))
      .build()
    val settings = android.bluetooth.le.ScanSettings.Builder()
      .setScanMode(android.bluetooth.le.ScanSettings.SCAN_MODE_LOW_LATENCY)
      .build()
    val cb = object : android.bluetooth.le.ScanCallback() {
      override fun onScanResult(callbackType: Int, result: android.bluetooth.le.ScanResult) {
        val dev = result.device ?: return
        val addr = dev.address ?: return
        android.util.Log.i("sharkos_lib::MainActivity", "[uuidScanFallback] matched SharkOS UUID at $addr (rssi=${result.rssi})")
        lastGattMac = addr
        stopUuidScanFallback()
        if (!isGattConnected) {
          val gattCb = ensureGattCallback()
          try { currentGatt?.close() } catch (_: Exception) {}
          currentGatt = try {
            dev.connectGatt(
              this@MainActivity, false, gattCb,
              android.bluetooth.BluetoothDevice.TRANSPORT_LE,
              android.bluetooth.BluetoothDevice.PHY_LE_1M,
              reconnectHandler
            )
          } catch (e: Exception) {
            android.util.Log.e("sharkos_lib::MainActivity", "[uuidScanFallback] connectGatt failed: ${e.message}")
            null
          }
          if (currentGatt == null) scheduleAutoReconnect()
        }
      }

      override fun onScanFailed(errorCode: Int) {
        android.util.Log.w("sharkos_lib::MainActivity", "[uuidScanFallback] scan failed code=$errorCode")
        stopUuidScanFallback()
        if (!isGattConnected && lastGattMac != null) scheduleAutoReconnect()
      }
    }
    uuidScanCallback = cb
    lastUuidScanMs = now
    isUuidScanning = true
    return try {
      scanner.startScan(listOf(filter), settings, cb)
      android.util.Log.i("sharkos_lib::MainActivity", "[uuidScanFallback] started 3s filtered scan for $svcUuid")
      reconnectHandler.removeCallbacks(stopUuidScanRunnable)
      reconnectHandler.postDelayed(stopUuidScanRunnable, 3000L)
      true
    } catch (e: Exception) {
      android.util.Log.e("sharkos_lib::MainActivity", "[uuidScanFallback] startScan error: ${e.message}")
      isUuidScanning = false
      uuidScanCallback = null
      false
    }
  }

  @SuppressLint("MissingPermission")
  private fun attemptAutoReconnect() {
    val mac = lastGattMac ?: return
    if (isGattConnected) return
    val mgr = getSystemService(android.content.Context.BLUETOOTH_SERVICE) as? android.bluetooth.BluetoothManager ?: return
    val adapter = mgr.adapter ?: return
    if (!adapter.isEnabled) return
    // After 2 failed direct connects, try a rate-limited 3s UUID scan fallback
    if (reconnectAttempts >= 2 && startUuidScanFallback(adapter)) {
      return
    }
    // After 3 failed BLE attempts, probe SharkOS-LINK Wi-Fi TCP (192.168.4.1:5555)
    if (reconnectAttempts >= 3 && wifiFailoverEnabled) {
      Thread { probeAndConnectWifiTcp() }.apply { isDaemon = true; start() }
    }
    val cb = ensureGattCallback()
    try {
      currentGatt?.close()
    } catch (_: Exception) {}
    android.util.Log.i("sharkos_lib::MainActivity", "auto-reconnecting GATT to $mac (attempt $reconnectAttempts)")
    currentGatt = try {
      adapter.getRemoteDevice(mac).connectGatt(
        this, false, cb,
        android.bluetooth.BluetoothDevice.TRANSPORT_LE,
        android.bluetooth.BluetoothDevice.PHY_LE_1M,
        reconnectHandler
      )
    } catch (e: Exception) {
      android.util.Log.e("sharkos_lib::MainActivity", "auto-reconnect failed: ${e.message}")
      null
    }
    if (currentGatt == null) {
      scheduleAutoReconnect()
    }
  }

  @Volatile private var activeTransport = "ble"
  @Volatile private var wifiFailoverEnabled = false
  @Volatile private var wifiTcpSocket: java.net.Socket? = null
  @Volatile private var wifiTcpConnected = false
  private val wifiTcpLock = Any()

  private fun closeWifiTcp() {
    synchronized(wifiTcpLock) {
      wifiTcpConnected = false
      try { wifiTcpSocket?.close() } catch (_: Exception) {}
      wifiTcpSocket = null
      if (activeTransport == "wifi_tcp") activeTransport = "ble"
    }
  }

  private fun probeAndConnectWifiTcp(): Boolean {
    if (!wifiFailoverEnabled || isGattConnected || wifiTcpConnected) return wifiTcpConnected
    return try {
      val sock = java.net.Socket()
      sock.connect(java.net.InetSocketAddress("192.168.4.1", 5555), 1500)
      sock.soTimeout = 0
      synchronized(wifiTcpLock) {
        wifiTcpSocket = sock
        wifiTcpConnected = true
        activeTransport = "wifi_tcp"
      }
      android.util.Log.i("sharkos_lib::MainActivity", "[wifiFailover] connected to 192.168.4.1:5555")
      emitBleLinkStats()
      emitBleState(true)
      Thread {
        try {
          val reader = java.io.BufferedReader(java.io.InputStreamReader(sock.getInputStream(), Charsets.UTF_8))
          while (wifiTcpConnected) {
            val line = reader.readLine() ?: break
            if (line.isNotEmpty()) handleRadioNotification(line.toByteArray(Charsets.UTF_8))
          }
        } catch (_: Exception) {
        } finally {
          closeWifiTcp()
          emitBleState(false)
        }
      }.apply { isDaemon = true; start() }
      true
    } catch (_: Exception) {
      false
    }
  }

  private fun wifiTcpWrite(payload: String): Boolean {
    return try {
      val sock = synchronized(wifiTcpLock) { wifiTcpSocket } ?: return false
      val out = sock.getOutputStream()
      out.write((payload + "\n").toByteArray(Charsets.UTF_8))
      out.flush()
      true
    } catch (e: Exception) {
      android.util.Log.w("sharkos_lib::MainActivity", "[wifiFailover] write failed: ${e.message}")
      closeWifiTcp()
      false
    }
  }

  private fun emitBleLinkStats() {
    val obj = JSONObject()
    obj.put("connected", isGattConnected || wifiTcpConnected)
    obj.put("transport", activeTransport)
    obj.put("rssi", lastRssiDbm)
    obj.put("mtu", lastMtu)
    obj.put("attempts", reconnectAttempts)
    val js = obj.toString()
    runOnUiThread {
      try {
        webViewRef?.evaluateJavascript("window.dispatchEvent(new CustomEvent('ble-link-stats', { detail: $js }));", null)
      } catch (_: Exception) {}
    }
  }

  private fun emitBleState(connected: Boolean) {
    runOnUiThread {
      try {
        webViewRef?.evaluateJavascript("window.__onSharkBleState && window.__onSharkBleState($connected);", null)
      } catch (_: Exception) {}
    }
    emitBleLinkStats()
  }

  @SuppressLint("MissingPermission")
  private fun ensureGattCallback(): android.bluetooth.BluetoothGattCallback {
    gattCallback?.let { return it }
    val cb = object : android.bluetooth.BluetoothGattCallback() {
      override fun onConnectionStateChange(gatt: android.bluetooth.BluetoothGatt, status: Int, newState: Int) {
        android.util.Log.i("sharkos_lib::MainActivity", "onConnectionStateChange status=$status newState=$newState")
        if (newState == android.bluetooth.BluetoothProfile.STATE_CONNECTED) {
          isGattConnected = true
          reconnectAttempts = 0
          stopUuidScanFallback()
          reconnectHandler.removeCallbacks(reconnectRunnable)
          startHeartbeat()
          emitBleState(true)
          // Request a larger MTU so BLE notifications > 20 bytes are not truncated.
          // The ESP32 typically supports 512; Android will negotiate the actual value.
          android.util.Log.i("sharkos_lib::MainActivity", "GATT connected – requesting MTU 512")
          gatt.requestMtu(512)
        } else if (newState == android.bluetooth.BluetoothProfile.STATE_DISCONNECTED) {
          stopHeartbeat()
          isGattConnected = false
          notificationsEnabled = false
          resetChunkBuffer("ble_disconnected")
          emitBleState(false)
          android.util.Log.i("sharkos_lib::MainActivity", "GATT disconnected (status=$status)")
          writeLatch?.countDown()
          if (lastGattMac != null) {
            if (status == 133) refreshGattCache(gatt)
            scheduleAutoReconnect()
          }
        }
      }

      override fun onServicesDiscovered(gatt: android.bluetooth.BluetoothGatt, status: Int) {
        android.util.Log.i("sharkos_lib::MainActivity", "onServicesDiscovered status=$status")
        if (status != android.bluetooth.BluetoothGatt.GATT_SUCCESS) {
          android.util.Log.i("sharkos_lib::MainActivity", "service discovery failed — refreshing cache")
          refreshGattCache(gatt)
          writeLatch?.countDown()
          return
        }
        if (!notificationsEnabled) {
          // Enable notifications first; the actual command write happens in
          // onDescriptorWrite after the CCCD write completes.
          val ok = enableNotificationsOnStatusChar(gatt)
          if (!ok) {
            // Could not start notification subscription – write command anyway
            writePendingCommand(gatt)
          }
        } else {
          writePendingCommand(gatt)
        }
      }

      override fun onMtuChanged(gatt: android.bluetooth.BluetoothGatt, mtu: Int, status: Int) {
        android.util.Log.i("sharkos_lib::MainActivity", "onMtuChanged mtu=$mtu status=$status")
        if (status == android.bluetooth.BluetoothGatt.GATT_SUCCESS) {
          lastMtu = mtu
          emitBleLinkStats()
        }
        // MTU negotiated, now discover services
        gatt.discoverServices()
      }

      override fun onDescriptorWrite(gatt: android.bluetooth.BluetoothGatt, descriptor: android.bluetooth.BluetoothGattDescriptor, status: Int) {
        android.util.Log.i("sharkos_lib::MainActivity", "onDescriptorWrite status=$status")
        notificationsEnabled = (status == android.bluetooth.BluetoothGatt.GATT_SUCCESS)
        // After an ESP32 reboot or RADIO_DARK auto-reconnect, pendingPayload is null:
        // automatically re-authenticate with pair.set so the user never has to re-pair.
        if (pendingPayload == null && notificationsEnabled) {
          pendingPayload = """{"command":"pair.set","params":{"pin":"6942"}}"""
          android.util.Log.i("sharkos_lib::MainActivity", "auto-sending pair.set after reconnect")
        }
        // Now safe to write the actual command (only one GATT op at a time)
        writePendingCommand(gatt)
      }

      override fun onCharacteristicWrite(gatt: android.bluetooth.BluetoothGatt, characteristic: android.bluetooth.BluetoothGattCharacteristic, status: Int) {
        android.util.Log.i("sharkos_lib::MainActivity", "onCharacteristicWrite status=$status")
        val ok = (status == android.bluetooth.BluetoothGatt.GATT_SUCCESS)
        pendingPayload = null
        writeOk?.set(ok)
        writeLatch?.countDown()
        // Drain any safe idempotent command queued during a brief drop
        if (ok && notificationsEnabled) {
          val nextRetry = popNextValidRetry()
          if (nextRetry != null) {
            android.util.Log.i("sharkos_lib::MainActivity", "[cmdQueue] replaying queued idempotent command")
            pendingPayload = nextRetry
            writePendingCommand(gatt)
          }
        }
      }

      override fun onCharacteristicChanged(gatt: android.bluetooth.BluetoothGatt, characteristic: android.bluetooth.BluetoothGattCharacteristic) {
        val bytes = characteristic.value
        lastRxTimestampMs = System.currentTimeMillis()
        missedHeartbeats = 0
        android.util.Log.i("sharkos_lib::MainActivity", "[onCharacteristicChanged] ${bytes?.size ?: 0} bytes")
        if (bytes != null && bytes.isNotEmpty()) handleRadioNotification(bytes)
      }

      override fun onReadRemoteRssi(gatt: android.bluetooth.BluetoothGatt, rssi: Int, status: Int) {
        if (status == android.bluetooth.BluetoothGatt.GATT_SUCCESS) {
          lastRxTimestampMs = System.currentTimeMillis()
          lastRssiDbm = rssi
          missedHeartbeats = 0
          emitBleLinkStats()
          android.util.Log.i("sharkos_lib::MainActivity", "[heartbeat] alive rssi=${rssi} dBm")
        } else {
          android.util.Log.w("sharkos_lib::MainActivity", "[heartbeat] readRemoteRssi failed status=$status missed=$missedHeartbeats")
          if (missedHeartbeats >= 2) handleStaleBleLink(gatt)
        }
      }
    }
    gattCallback = cb
    return cb
  }

  // Synchronous helper exposed to JNI: connect to device by MAC, discover
  // services, enable notifications, and write the provided payload to the
  // command characteristic.  Maintains a persistent GATT connection so
  // subsequent writes re-use it and notifications keep flowing.
  @SuppressLint("MissingPermission")
  fun gattWriteCommand(mac: String, payload: String): Boolean {
    var locked = false
    try {
      locked = writeSerializeLock.tryLock(6, java.util.concurrent.TimeUnit.SECONDS)
      if (!locked) {
        android.util.Log.w("sharkos_lib::MainActivity", "[cmdQueue] write lock timed out (6s)")
        enqueueRetryIfSafe(payload)
        return false
      }
      android.util.Log.i("sharkos_lib::MainActivity",
        "gattWriteCommand: mac=$mac payload='$payload' connected=$isGattConnected transport=$activeTransport")
      if (wifiTcpConnected && activeTransport == "wifi_tcp") {
        if (wifiTcpWrite(payload)) return true
      }

      val adapter = android.bluetooth.BluetoothAdapter.getDefaultAdapter()
      if (adapter == null) {
        android.util.Log.i("sharkos_lib::MainActivity", "gattWriteCommand: no adapter")
        return false
      }
      if (ActivityCompat.checkSelfPermission(this,
            android.Manifest.permission.BLUETOOTH_CONNECT) != PackageManager.PERMISSION_GRANTED) {
        android.util.Log.i("sharkos_lib::MainActivity", "gattWriteCommand: missing BLUETOOTH_CONNECT")
        return false
      }

      // Per-write synchronization state
      pendingPayload = payload
      val latch = java.util.concurrent.CountDownLatch(1)
      writeLatch = latch
      val result = java.util.concurrent.atomic.AtomicBoolean(false)
      writeOk = result

      val cb = ensureGattCallback()

      if (isGattConnected && currentGatt != null) {
        // ---- fast path: reuse existing connection ----
        android.util.Log.i("sharkos_lib::MainActivity", "gattWriteCommand: reusing existing connection")
        val gatt = currentGatt!!
        val svc = gatt.getService(svcUuid)
        if (svc != null && notificationsEnabled) {
          writePendingCommand(gatt)
        } else if (svc != null) {
          val ok = enableNotificationsOnStatusChar(gatt)
          if (!ok) writePendingCommand(gatt)
        } else {
          gatt.discoverServices()
        }
      } else {
        // ---- slow path: establish new BLE connection ----
        lastGattMac = mac
        reconnectAttempts = 0
        reconnectHandler.removeCallbacks(reconnectRunnable)
        val device = adapter.getRemoteDevice(mac)
        this.runOnUiThread {
          if (currentGatt != null) {
            android.util.Log.i("sharkos_lib::MainActivity", "gattWriteCommand: closing stale GATT")
            try { currentGatt?.disconnect(); currentGatt?.close() } catch (_: Exception) {}
            currentGatt = null
            isGattConnected = false
            notificationsEnabled = false
          }
          try { adapter.cancelDiscovery() } catch (_: Exception) {}

          android.util.Log.i("sharkos_lib::MainActivity",
            "gattWriteCommand: connectGatt to $mac (TRANSPORT_LE, PHY_LE_1M, mainHandler)")
          currentGatt = try {
            val handler = android.os.Handler(android.os.Looper.getMainLooper())
            device.connectGatt(this, false, cb,
              android.bluetooth.BluetoothDevice.TRANSPORT_LE,
              android.bluetooth.BluetoothDevice.PHY_LE_1M, handler)
          } catch (e: Exception) {
            android.util.Log.e("sharkos_lib::MainActivity", "connectGatt threw: ${e.message}")
            writeLatch?.countDown()
            null
          }
          android.util.Log.i("sharkos_lib::MainActivity",
            "gattWriteCommand: connectGatt returned $currentGatt")
        }
      }

      // Wait briefly for the write to complete so the UI never freezes for 30s.
      val completed = latch.await(6, java.util.concurrent.TimeUnit.SECONDS)
      if (!completed) {
        android.util.Log.i("sharkos_lib::MainActivity", "gattWriteCommand: timed out (6s)")
        enqueueRetryIfSafe(payload)
        // Don't close – connection may still be establishing
        return false
      }
      if (!result.get()) enqueueRetryIfSafe(payload)
      return result.get()
    } catch (ex: Exception) {
      android.util.Log.e("sharkos_lib::MainActivity", "gattWriteCommand exception: ${ex.message}")
      ex.printStackTrace()
      return false
    } finally {
      if (locked) writeSerializeLock.unlock()
    }
  }

  override fun onDestroy() {
    closeWifiTcp()
    SharkBleService.stop(this)
    stopHeartbeat()
    stopUuidScanFallback()
    stopSensorListener()
    reconnectHandler.removeCallbacks(reconnectRunnable)
    try { currentGatt?.close() } catch (_: Exception) {}
    super.onDestroy()
  }

  // ---------- Local Android Sensors & Cell Info ----------

  fun startSensorListener(): Boolean {
    return try {
      val mgr = getSystemService(android.content.Context.SENSOR_SERVICE) as? android.hardware.SensorManager
        ?: return false
      val accel = mgr.getDefaultSensor(android.hardware.Sensor.TYPE_ACCELEROMETER)
        ?: return false
      sensorManager = mgr
      stopSensorListener()
      val listener = object : android.hardware.SensorEventListener {
        override fun onSensorChanged(event: android.hardware.SensorEvent) {
          val now = System.currentTimeMillis()
          if (now - lastSensorEmitMs < 100L) return // throttle to ~10 Hz
          lastSensorEmitMs = now
          val x = event.values.getOrNull(0) ?: 0f
          val y = event.values.getOrNull(1) ?: 0f
          val z = event.values.getOrNull(2) ?: 0f
          val obj = JSONObject()
          obj.put("x", x.toDouble())
          obj.put("y", y.toDouble())
          obj.put("z", z.toDouble())
          obj.put("timestamp", now)
          val payload = obj.toString()
          webViewRef?.post {
            webViewRef?.evaluateJavascript(
              "window.dispatchEvent(new CustomEvent('sensor-update', { detail: $payload }));",
              null
            )
          }
        }
        override fun onAccuracyChanged(sensor: android.hardware.Sensor?, accuracy: Int) {}
      }
      accelListener = listener
      val ok = mgr.registerListener(listener, accel, android.hardware.SensorManager.SENSOR_DELAY_UI)
      android.util.Log.i("sharkos_lib::MainActivity", "startSensorListener ok=$ok")
      ok
    } catch (e: Exception) {
      android.util.Log.e("sharkos_lib::MainActivity", "startSensorListener error: ${e.message}")
      false
    }
  }

  fun stopSensorListener(): Boolean {
    return try {
      val l = accelListener
      if (l != null) {
        sensorManager?.unregisterListener(l)
        accelListener = null
      }
      true
    } catch (_: Exception) {
      false
    }
  }

  @SuppressLint("MissingPermission")
  fun cellScanStart(): String {
    return try {
      val needed = arrayOf(
        android.Manifest.permission.ACCESS_FINE_LOCATION,
        android.Manifest.permission.READ_PHONE_STATE
      )
      val missing = needed.filter {
        ActivityCompat.checkSelfPermission(this, it) != PackageManager.PERMISSION_GRANTED
      }
      if (missing.isNotEmpty()) {
        runOnUiThread {
          ActivityCompat.requestPermissions(this, missing.toTypedArray(), PERMISSION_REQUEST_CODE)
        }
        val err = JSONObject()
        err.put("ok", false)
        err.put("error", "permission_required")
        err.put("missing", JSONArray(missing))
        return err.toString()
      }

      val tm = getSystemService(android.content.Context.TELEPHONY_SERVICE) as? android.telephony.TelephonyManager
      if (tm == null) {
        return JSONObject().put("ok", false).put("error", "no_telephony_service").toString()
      }

      val cells = JSONArray()
      val list = try { tm.allCellInfo } catch (se: SecurityException) {
        return JSONObject().put("ok", false).put("error", "security_exception:${se.message}").toString()
      } ?: emptyList()

      val now = System.currentTimeMillis()
      for (info in list) {
        val c = JSONObject()
        c.put("registered", info.isRegistered)
        c.put("timestamp", now)
        when {
          info is android.telephony.CellInfoLte -> {
            val id = info.cellIdentity
            val ss = info.cellSignalStrength
            c.put("type", "LTE")
            c.put("mcc", id.mccString?.toIntOrNull() ?: 0)
            c.put("mnc", id.mncString?.toIntOrNull() ?: 0)
            c.put("cid", id.ci)
            c.put("pci", id.pci)
            c.put("tac", id.tac)
            c.put("earfcn", id.earfcn)
            c.put("signal_dbm", ss.dbm)
            c.put("rsrp", if (android.os.Build.VERSION.SDK_INT >= 26) ss.rsrp else ss.dbm)
          }
          android.os.Build.VERSION.SDK_INT >= 29 && info is android.telephony.CellInfoNr -> {
            val id = info.cellIdentity as? android.telephony.CellIdentityNr
            val ss = info.cellSignalStrength as? android.telephony.CellSignalStrengthNr
            c.put("type", "NR5G")
            c.put("mcc", id?.mccString?.toIntOrNull() ?: 0)
            c.put("mnc", id?.mncString?.toIntOrNull() ?: 0)
            c.put("cid", id?.nci ?: 0L)
            c.put("pci", id?.pci ?: 0)
            c.put("tac", id?.tac ?: 0)
            c.put("earfcn", id?.nrarfcn ?: 0)
            c.put("signal_dbm", ss?.dbm ?: -140)
            c.put("rsrp", ss?.ssRsrp ?: (ss?.dbm ?: -140))
          }
          info is android.telephony.CellInfoWcdma -> {
            val id = info.cellIdentity
            val ss = info.cellSignalStrength
            c.put("type", "WCDMA")
            c.put("mcc", id.mccString?.toIntOrNull() ?: 0)
            c.put("mnc", id.mncString?.toIntOrNull() ?: 0)
            c.put("cid", id.cid)
            c.put("pci", id.psc)
            c.put("tac", id.lac)
            c.put("earfcn", id.uarfcn)
            c.put("signal_dbm", ss.dbm)
          }
          info is android.telephony.CellInfoGsm -> {
            val id = info.cellIdentity
            val ss = info.cellSignalStrength
            c.put("type", "GSM")
            c.put("mcc", id.mccString?.toIntOrNull() ?: 0)
            c.put("mnc", id.mncString?.toIntOrNull() ?: 0)
            c.put("cid", id.cid)
            c.put("tac", id.lac)
            c.put("earfcn", id.arfcn)
            c.put("signal_dbm", ss.dbm)
          }
          else -> continue
        }
        cells.put(c)
      }

      val res = JSONObject()
      res.put("ok", true)
      res.put("operator", tm.networkOperatorName ?: "")
      res.put("count", cells.length())
      res.put("timestamp", now)
      res.put("cells", cells)
      android.util.Log.i("sharkos_lib::MainActivity", "cellScanStart found ${cells.length()} cells (op=${tm.networkOperatorName})")
      res.toString()
    } catch (e: Exception) {
      android.util.Log.e("sharkos_lib::MainActivity", "cellScanStart error: ${e.message}")
      JSONObject().put("ok", false).put("error", e.message ?: "unknown").toString()
    }
  }

  companion object {
    const val PERMISSION_REQUEST_CODE = 4242
  }
}

