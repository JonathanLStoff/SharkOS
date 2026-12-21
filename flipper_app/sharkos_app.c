#include <furi.h>
#include <furi_hal.h>
#include <furi_hal_subghz.h>
#include <lib/subghz/devices/cc1101_configs.h>
#include <gui/gui.h>
#include <gui/view_dispatcher.h>
#include <gui/modules/submenu.h>
#include <gui/modules/text_box.h>
#include <bt/bt_service/bt.h>
#include <furi_ble/profile_interface.h>
#include <services/serial_service.h>
#include <profiles/serial_profile.h>
#include <gap.h>
#include <string.h>
#include <stdio.h>

#define SHARK_LOG_CAP 1024

typedef enum {
    SharkViewSubmenu,
    SharkViewLog,
    SharkViewGuide,
} SharkView;

typedef enum {
    CmdCoaxCalibrate = 0,
    CmdCoaxToggleRadio,
    CmdCoaxStepPower,
    CmdCoaxStop,
    CmdCoaxGuide,
    CmdSubGhzScan,
    CmdSubGhzLoopback,
    CmdSubGhzTx,
    CmdLoraScan,
    CmdWifiScan,
    CmdWifiBeacon,
    CmdBleScan,
    CmdNfcPoll,
    CmdJammerGuard,
    CmdSysInfo,
    CmdStopAll,
    CmdShowLog,
} SharkCmdId;

typedef struct {
    FuriHalBleProfileBase base;
    BleServiceSerial* svc;
} SharkBleProfile;

typedef struct {
    Gui* gui;
    Bt* bt;
    FuriHalBleProfileBase* ble_profile;
    ViewDispatcher* view_dispatcher;
    Submenu* submenu;
    TextBox* text_box;
    TextBox* guide_box;
    FuriString* log_text;
    FuriMutex* mutex;
    bool connected;
    int coax_radio;
    int coax_power_idx;
    float coax_freq_mhz;
    char rx_line[256];
    size_t rx_len;
} SharkApp;

static const int kCoaxPowers[] = {-30, -20, -15, -10, 0, 10};
static const char* kCoaxWiringGuide =
    "COAX TRACER WIRING GUIDE\n"
    "------------------------\n"
    "Connect ESP32 CC1101 to\n"
    "coax with INVERTED polarity\n"
    "so the outer braid radiates:\n\n"
    "- CC1101 RF Center (inside)\n"
    "  -> Coax OUTER SHIELD\n"
    "- CC1101 RF Ground (outside)\n"
    "  -> Coax INNER CORE\n\n"
    "2 CC1101s? Not sure which?\n"
    "Hold Flipper touching coax\n"
    "and run 'Coax: Calibrate &\n"
    "Start'. It checks ambient\n"
    "noise (433/315/915 MHz),\n"
    "tests Radio #1 & #2, and\n"
    "locks onto the coax radio\n"
    "at -30 dBm pulsed.\n\n"
    "Then open Hot/Cold -> SubGHz\n"
    "to trace behind drywall.\n";

static SharkApp* g_app = NULL;

static void shark_append_log(SharkApp* app, const char* line) {
    if(!app || !line) return;
    furi_mutex_acquire(app->mutex, FuriWaitForever);
    furi_string_cat_printf(app->log_text, "%s\n", line);
    size_t len = furi_string_size(app->log_text);
    if(len > SHARK_LOG_CAP) {
        furi_string_right(app->log_text, len - SHARK_LOG_CAP);
    }
    text_box_set_text(app->text_box, furi_string_get_cstr(app->log_text));
    text_box_set_focus(app->text_box, TextBoxFocusEnd);
    furi_mutex_release(app->mutex);
}

static uint16_t shark_ble_serial_cb(SerialServiceEvent event, void* context) {
    SharkApp* app = (SharkApp*)context;
    if(!app) return 0;
    if(event.event == SerialServiceEventTypeDataReceived && event.data.buffer && event.data.size > 0) {
        for(uint16_t i = 0; i < event.data.size; i++) {
            char c = (char)event.data.buffer[i];
            if(c == '\n' || c == '\r') {
                if(app->rx_len > 0) {
                    app->rx_line[app->rx_len] = '\0';
                    shark_append_log(app, app->rx_line);
                    app->rx_len = 0;
                }
            } else if(app->rx_len + 1 < sizeof(app->rx_line)) {
                app->rx_line[app->rx_len++] = c;
            }
        }
    }
    return 0;
}

static void shark_ble_get_gap_config(GapConfig* cfg, FuriHalBleProfileParams params) {
    ble_profile_serial->get_gap_config(cfg, params);
    cfg->adv_service.UUID_Type = 0x01; // 16-bit UUID
    cfg->adv_service.Service_UUID_16 = 0xFE60;
    cfg->bonding_mode = false;
    cfg->pairing_method = GapPairingNone; // No PIN required for headless ESP32-S3
    snprintf(cfg->adv_name, sizeof(cfg->adv_name), "SharkFAP");
}

static FuriHalBleProfileBase* shark_ble_start(FuriHalBleProfileParams params) {
    UNUSED(params);
    SharkBleProfile* prof = malloc(sizeof(SharkBleProfile));
    memset(prof, 0, sizeof(SharkBleProfile));
    prof->svc = ble_svc_serial_start();
    if(prof->svc) {
        ble_svc_serial_set_rpc_active(prof->svc, false);
        ble_svc_serial_set_callbacks(prof->svc, 512, shark_ble_serial_cb, g_app);
    }
    return &prof->base;
}

static void shark_ble_stop(FuriHalBleProfileBase* profile) {
    if(!profile) return;
    SharkBleProfile* prof = (SharkBleProfile*)profile;
    if(prof->svc) {
        ble_svc_serial_stop(prof->svc);
        prof->svc = NULL;
    }
    free(prof);
}

static const FuriHalBleProfileTemplate shark_ble_profile_template = {
    .start = shark_ble_start,
    .stop = shark_ble_stop,
    .get_gap_config = shark_ble_get_gap_config,
};

static void shark_bt_status_cb(BtStatus status, void* context) {
    SharkApp* app = (SharkApp*)context;
    if(!app) return;
    if(status == BtStatusConnected) {
        app->connected = true;
        shark_append_log(app, "[BLE] ESP32 Connected!");
    } else if(status == BtStatusAdvertising) {
        app->connected = false;
        shark_append_log(app, "[BLE] Adv: SharkFAP");
    } else if(status == BtStatusOff || status == BtStatusUnavailable) {
        app->connected = false;
    }
}

static void shark_send_cmd(SharkApp* app, const char* json_cmd) {
    if(!app || !app->ble_profile) {
        shark_append_log(app, "[ERR] BLE profile not ready");
        return;
    }
    SharkBleProfile* prof = (SharkBleProfile*)app->ble_profile;
    if(!prof->svc) {
        shark_append_log(app, "[ERR] Serial svc null");
        return;
    }
    size_t n = strlen(json_cmd);
    uint8_t buf[256];
    if(n + 1 >= sizeof(buf)) n = sizeof(buf) - 2;
    memcpy(buf, json_cmd, n);
    buf[n++] = '\n';
    bool ok = true;
    for(size_t off = 0; off < n; off += 20) {
        size_t chunk = (n - off > 20) ? 20 : (n - off);
        if(!ble_svc_serial_update_tx(prof->svc, buf + off, (uint16_t)chunk)) {
            ok = false;
            break;
        }
        furi_delay_ms(25);
    }
    shark_append_log(app, ok ? "> Sent cmd" : "> TX busy/fail");
}

static float shark_measure_rssi(uint32_t freq_hz, uint32_t samples, bool take_peak) {
    if(!furi_hal_subghz_is_frequency_valid(freq_hz)) {
        return -127.0f;
    }
    furi_hal_subghz_reset();
    furi_hal_subghz_idle();
    furi_hal_subghz_load_custom_preset(subghz_device_cc1101_preset_ook_650khz_async_regs);
    furi_hal_subghz_set_frequency_and_path(freq_hz);
    furi_hal_subghz_flush_rx();
    furi_hal_subghz_rx();
    furi_delay_ms(20);

    float sum = 0.0f;
    float peak = -127.0f;
    for(uint32_t i = 0; i < samples; i++) {
        float r = furi_hal_subghz_get_rssi();
        sum += r;
        if(r > peak) peak = r;
        furi_delay_ms(20);
    }

    furi_hal_subghz_idle();
    furi_hal_subghz_sleep();
    return take_peak ? peak : (sum / (float)samples);
}

static void shark_coax_calibrate_and_start(SharkApp* app) {
    static const uint32_t kFreqsHz[] = {433920000, 315000000, 915000000};
    static const char* kFreqsStr[] = {"433.92", "315.00", "915.00"};
    static const float kFreqsMhz[] = {433.92f, 315.00f, 915.00f};
    static char line[96];
    static char cmd[160];

    shark_append_log(app, "[COAX] Standing test...");
    // 1. Calibrate ambient on 433.92 MHz; move if noisy (> -75 dBm)
    int best_idx = 0;
    float best_amb = shark_measure_rssi(kFreqsHz[0], 10, false);
    snprintf(line, sizeof(line), "Amb 433.92: %d dBm", (int)best_amb);
    shark_append_log(app, line);

    if(best_amb > -75.0f) {
        shark_append_log(app, "433 noisy, checking 315/915");
        for(int i = 1; i < 3; i++) {
            float amb = shark_measure_rssi(kFreqsHz[i], 8, false);
            snprintf(line, sizeof(line), "Amb %s: %d dBm", kFreqsStr[i], (int)amb);
            shark_append_log(app, line);
            if(amb < best_amb) {
                best_amb = amb;
                best_idx = i;
            }
        }
    }
    app->coax_freq_mhz = kFreqsMhz[best_idx];
    uint32_t freq_hz = kFreqsHz[best_idx];
    const char* freq_str = kFreqsStr[best_idx];

    // 2. Test Radio #1 at -10 dBm
    snprintf(
        cmd,
        sizeof(cmd),
        "{\"command\":\"coax.beacon.start\",\"params\":{\"radio\":1,\"freq_mhz\":%s,\"power_dbm\":-10,\"on_ms\":100,\"off_ms\":100}}",
        freq_str);
    shark_send_cmd(app, cmd);
    furi_delay_ms(250);
    float r1 = shark_measure_rssi(freq_hz, 15, true);

    // 3. Test Radio #2 at -10 dBm
    snprintf(
        cmd,
        sizeof(cmd),
        "{\"command\":\"coax.beacon.start\",\"params\":{\"radio\":2,\"freq_mhz\":%s,\"power_dbm\":-10,\"on_ms\":100,\"off_ms\":100}}",
        freq_str);
    shark_send_cmd(app, cmd);
    furi_delay_ms(250);
    float r2 = shark_measure_rssi(freq_hz, 15, true);

    app->coax_radio = (r2 > r1) ? 2 : 1;
    app->coax_power_idx = 4; // Start tracing at 0 dBm (safe indoor max; +10 dBm available)

    FURI_LOG_I("COAX", "Amb=%d R1=%d R2=%d Winner=#%d Freq=%s", (int)best_amb, (int)r1, (int)r2, app->coax_radio, freq_str);

    snprintf(
        line,
        sizeof(line),
        "R1:%d R2:%d -> Use #%d",
        (int)r1,
        (int)r2,
        app->coax_radio);
    shark_append_log(app, line);

    // 4. Lock winning radio at -15 dBm (include R1/R2 in params for PC log visibility)
    snprintf(
        cmd,
        sizeof(cmd),
        "{\"command\":\"coax.beacon.start\",\"params\":{\"radio\":%d,\"freq_mhz\":%s,\"power_dbm\":%d,\"on_ms\":100,\"off_ms\":100,\"r1\":%d,\"r2\":%d,\"amb\":%d}}",
        app->coax_radio,
        freq_str,
        kCoaxPowers[app->coax_power_idx],
        (int)r1,
        (int)r2,
        (int)best_amb);
    shark_send_cmd(app, cmd);
    snprintf(
        line,
        sizeof(line),
        "ON #%d %sMHz %ddBm",
        app->coax_radio,
        freq_str,
        kCoaxPowers[app->coax_power_idx]);
    shark_append_log(app, line);
}

static const char* shark_freq_str(float f) {
    if(f < 350.0f) return "315.00";
    if(f > 800.0f) return "915.00";
    return "433.92";
}

static void shark_submenu_cb(void* context, uint32_t index) {
    SharkApp* app = (SharkApp*)context;
    static char cmd[160];
    switch(index) {
    case CmdCoaxCalibrate:
        view_dispatcher_switch_to_view(app->view_dispatcher, SharkViewLog);
        shark_coax_calibrate_and_start(app);
        return;
    case CmdCoaxToggleRadio:
        app->coax_radio = (app->coax_radio == 1) ? 2 : 1;
        snprintf(
            cmd,
            sizeof(cmd),
            "{\"command\":\"coax.beacon.config\",\"params\":{\"radio\":%d,\"freq_mhz\":%s,\"power_dbm\":%d}}",
            app->coax_radio,
            shark_freq_str(app->coax_freq_mhz),
            kCoaxPowers[app->coax_power_idx]);
        shark_send_cmd(app, cmd);
        break;
    case CmdCoaxStepPower:
        app->coax_power_idx = (app->coax_power_idx + 1) % 6;
        snprintf(
            cmd,
            sizeof(cmd),
            "{\"command\":\"coax.beacon.config\",\"params\":{\"radio\":%d,\"freq_mhz\":%s,\"power_dbm\":%d}}",
            app->coax_radio,
            shark_freq_str(app->coax_freq_mhz),
            kCoaxPowers[app->coax_power_idx]);
        shark_send_cmd(app, cmd);
        break;
    case CmdCoaxStop:
        shark_send_cmd(app, "{\"command\":\"coax.beacon.stop\"}");
        break;
    case CmdCoaxGuide:
        view_dispatcher_switch_to_view(app->view_dispatcher, SharkViewGuide);
        return;
    case CmdSubGhzScan:
        shark_send_cmd(app, "{\"command\":\"subghz.read.start\",\"params\":{\"bottom_frequency_mhz\":420,\"top_frequency_mhz\":445,\"modulation_one\":\"2-FSK\",\"modulation_two\":\"OOK\"}}");
        break;
    case CmdSubGhzLoopback:
        shark_send_cmd(app, "{\"command\":\"subghz.test\"}");
        break;
    case CmdSubGhzTx:
        shark_send_cmd(app, "{\"command\":\"subghz.packet.send\",\"params\":{\"frequency_mhz\":433.92,\"modulation\":\"2-FSK\",\"data\":\"534841524B3031\"}}");
        break;
    case CmdLoraScan:
        shark_send_cmd(app, "{\"command\":\"subghz.read.start\",\"params\":{\"bottom_frequency_mhz\":902,\"top_frequency_mhz\":928,\"modulation_one\":\"LoRa\"}}");
        break;
    case CmdWifiScan:
        shark_send_cmd(app, "{\"command\":\"wifi.sniffer.start\"}");
        break;
    case CmdWifiBeacon:
        shark_send_cmd(app, "{\"command\":\"wifi.beacon.send\",\"params\":{\"ssid\":\"SharkFAP-Test\",\"channel\":6}}");
        break;
    case CmdBleScan:
        shark_send_cmd(app, "{\"command\":\"ble.scan.start\"}");
        break;
    case CmdNfcPoll:
        shark_send_cmd(app, "{\"command\":\"nfc.poll.start\"}");
        break;
    case CmdJammerGuard:
        shark_send_cmd(app, "{\"command\":\"jammer.detect.start\",\"params\":{\"thresh_dbm\":-62}}");
        break;
    case CmdSysInfo:
        shark_send_cmd(app, "{\"command\":\"sys.info\"}");
        break;
    case CmdStopAll:
        shark_send_cmd(app, "{\"command\":\"sys.stop\"}");
        break;
    case CmdShowLog:
        break;
    }
    view_dispatcher_switch_to_view(app->view_dispatcher, SharkViewLog);
}

static uint32_t shark_nav_exit_cb(void* context) {
    UNUSED(context);
    return VIEW_NONE;
}

static uint32_t shark_nav_back_to_menu_cb(void* context) {
    UNUSED(context);
    return SharkViewSubmenu;
}

int32_t sharkos_control_app(void* p) {
    UNUSED(p);
    SharkApp* app = malloc(sizeof(SharkApp));
    memset(app, 0, sizeof(SharkApp));
    g_app = app;
    app->mutex = furi_mutex_alloc(FuriMutexTypeNormal);
    app->coax_radio = 1;
    app->coax_power_idx = 4;
    app->coax_freq_mhz = 433.92f;
    app->log_text = furi_string_alloc_set("SharkOS BLE Remote\nWaiting for ESP32...\n");

    app->gui = furi_record_open(RECORD_GUI);
    app->bt = furi_record_open(RECORD_BT);

    app->view_dispatcher = view_dispatcher_alloc();
    view_dispatcher_attach_to_gui(app->view_dispatcher, app->gui, ViewDispatcherTypeFullscreen);

    app->submenu = submenu_alloc();
    submenu_set_header(app->submenu, "SharkOS BLE Control");
    submenu_add_item(app->submenu, "Coax: Calibrate & Start", CmdCoaxCalibrate, shark_submenu_cb, app);
    submenu_add_item(app->submenu, "Coax: Toggle Radio #1/#2", CmdCoaxToggleRadio, shark_submenu_cb, app);
    submenu_add_item(app->submenu, "Coax: Step Power (-30..+10)", CmdCoaxStepPower, shark_submenu_cb, app);
    submenu_add_item(app->submenu, "Coax: Stop Beacon", CmdCoaxStop, shark_submenu_cb, app);
    submenu_add_item(app->submenu, "Coax: Wiring Guide", CmdCoaxGuide, shark_submenu_cb, app);
    submenu_add_item(app->submenu, "Sub-GHz Scan (420-445)", CmdSubGhzScan, shark_submenu_cb, app);
    submenu_add_item(app->submenu, "Sub-GHz Loopback Test", CmdSubGhzLoopback, shark_submenu_cb, app);
    submenu_add_item(app->submenu, "Sub-GHz TX (433.92)", CmdSubGhzTx, shark_submenu_cb, app);
    submenu_add_item(app->submenu, "LoRa Scan (902-928)", CmdLoraScan, shark_submenu_cb, app);
    submenu_add_item(app->submenu, "Wi-Fi AP Scan", CmdWifiScan, shark_submenu_cb, app);
    submenu_add_item(app->submenu, "Wi-Fi Beacon 1x", CmdWifiBeacon, shark_submenu_cb, app);
    submenu_add_item(app->submenu, "BLE Remote Scan", CmdBleScan, shark_submenu_cb, app);
    submenu_add_item(app->submenu, "NFC / ApplePay Poll", CmdNfcPoll, shark_submenu_cb, app);
    submenu_add_item(app->submenu, "Jammer Guard Start", CmdJammerGuard, shark_submenu_cb, app);
    submenu_add_item(app->submenu, "ESP32 Sys Info", CmdSysInfo, shark_submenu_cb, app);
    submenu_add_item(app->submenu, "Stop Active Script", CmdStopAll, shark_submenu_cb, app);
    submenu_add_item(app->submenu, "View Response Log", CmdShowLog, shark_submenu_cb, app);
    view_set_previous_callback(submenu_get_view(app->submenu), shark_nav_exit_cb);
    view_dispatcher_add_view(app->view_dispatcher, SharkViewSubmenu, submenu_get_view(app->submenu));

    app->text_box = text_box_alloc();
    text_box_set_font(app->text_box, TextBoxFontText);
    text_box_set_text(app->text_box, furi_string_get_cstr(app->log_text));
    view_set_previous_callback(text_box_get_view(app->text_box), shark_nav_back_to_menu_cb);
    view_dispatcher_add_view(app->view_dispatcher, SharkViewLog, text_box_get_view(app->text_box));

    app->guide_box = text_box_alloc();
    text_box_set_font(app->guide_box, TextBoxFontText);
    text_box_set_text(app->guide_box, kCoaxWiringGuide);
    view_set_previous_callback(text_box_get_view(app->guide_box), shark_nav_back_to_menu_cb);
    view_dispatcher_add_view(app->view_dispatcher, SharkViewGuide, text_box_get_view(app->guide_box));

    bt_disconnect(app->bt);
    bt_set_status_changed_callback(app->bt, shark_bt_status_cb, app);
    app->ble_profile = bt_profile_start(app->bt, &shark_ble_profile_template, NULL);

    view_dispatcher_switch_to_view(app->view_dispatcher, SharkViewSubmenu);
    view_dispatcher_run(app->view_dispatcher);

    bt_set_status_changed_callback(app->bt, NULL, NULL);
    bt_profile_restore_default(app->bt);
    app->ble_profile = NULL;

    view_dispatcher_remove_view(app->view_dispatcher, SharkViewSubmenu);
    view_dispatcher_remove_view(app->view_dispatcher, SharkViewLog);
    view_dispatcher_remove_view(app->view_dispatcher, SharkViewGuide);
    submenu_free(app->submenu);
    text_box_free(app->text_box);
    text_box_free(app->guide_box);
    view_dispatcher_free(app->view_dispatcher);
    furi_record_close(RECORD_BT);
    furi_record_close(RECORD_GUI);
    furi_string_free(app->log_text);
    furi_mutex_free(app->mutex);
    g_app = NULL;
    free(app);
    return 0;
}
