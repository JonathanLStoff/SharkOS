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
  // Per-write synchronization (only one outstanding write at a time from JNI)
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

  private val chunkBuffer = StringBuilder()
  private var expectedChunks = 0

  /**
   * Helper invoked from BLE callback when a notification arrives. Reassembles
   * `CHK:i/n:slice` multi-packet frames so MTU=256 devices never truncate JSON,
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
        val idx = text.substring(4, slash).toIntOrNull() ?: 0
        val total = text.substring(slash + 1, secondColon).toIntOrNull() ?: 1
        val slice = text.substring(secondColon + 1)
        if (idx == 0) {
          chunkBuffer.setLength(0)
          expectedChunks = total
        }
        chunkBuffer.append(slice)
        if (idx + 1 < expectedChunks) {
          return
        }
        val complete = chunkBuffer.toString()
        chunkBuffer.setLength(0)
        android.util.Log.i("sharkos_lib::MainActivity", "[handleRadioNotification] reassembled $total chunks (${complete.length} chars)")
        complete
      } else {
        text
      }
    } else {
      text
    }

    val payload = JSONObject.quote(fullText)
    webViewRef?.post {
      webViewRef?.evaluateJavascript("window.dispatchEvent(new CustomEvent('radio-signal', { detail: $payload }));", null)
    }
  }

  override fun onCreate(savedInstanceState: Bundle?) {
    enableEdgeToEdge()
    super.onCreate(savedInstanceState)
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
    reconnectHandler.removeCallbacks(reconnectRunnable)
    reconnectHandler.postDelayed(reconnectRunnable, delayMs)
  }

  @SuppressLint("MissingPermission")
  private fun attemptAutoReconnect() {
    val mac = lastGattMac ?: return
    if (isGattConnected) return
    val mgr = getSystemService(android.content.Context.BLUETOOTH_SERVICE) as? android.bluetooth.BluetoothManager ?: return
    val adapter = mgr.adapter ?: return
    if (!adapter.isEnabled) return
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

  private fun emitBleState(connected: Boolean) {
    runOnUiThread {
      try {
        webViewRef?.evaluateJavascript("window.__onSharkBleState && window.__onSharkBleState($connected);", null)
      } catch (_: Exception) {}
    }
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
          reconnectHandler.removeCallbacks(reconnectRunnable)
          emitBleState(true)
          // Request a larger MTU so BLE notifications > 20 bytes are not truncated.
          // The ESP32 typically supports 512; Android will negotiate the actual value.
          android.util.Log.i("sharkos_lib::MainActivity", "GATT connected – requesting MTU 512")
          gatt.requestMtu(512)
        } else if (newState == android.bluetooth.BluetoothProfile.STATE_DISCONNECTED) {
          isGattConnected = false
          notificationsEnabled = false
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
        writeOk?.set(status == android.bluetooth.BluetoothGatt.GATT_SUCCESS)
        writeLatch?.countDown()
      }

      override fun onCharacteristicChanged(gatt: android.bluetooth.BluetoothGatt, characteristic: android.bluetooth.BluetoothGattCharacteristic) {
        val bytes = characteristic.value
        android.util.Log.i("sharkos_lib::MainActivity", "[onCharacteristicChanged] ${bytes?.size ?: 0} bytes")
        if (bytes != null && bytes.isNotEmpty()) handleRadioNotification(bytes)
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
    try {
      android.util.Log.i("sharkos_lib::MainActivity",
        "gattWriteCommand: mac=$mac payload='$payload' connected=$isGattConnected")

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
        // Don't close – connection may still be establishing
        return false
      }
      return result.get()
    } catch (ex: Exception) {
      android.util.Log.e("sharkos_lib::MainActivity", "gattWriteCommand exception: ${ex.message}")
      ex.printStackTrace()
      return false
    }
  }

  override fun onDestroy() {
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

