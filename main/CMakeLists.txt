# SharkOS main component. app_sketch.cpp is the unified sketch (all main/*.ino merged
# with injected prototypes); the two real .cpp are compiled alongside it. The .ino files
# stay the source of truth and are ignored by this build (not listed as SRCS).
set(NOMODEM_DIR "${CMAKE_CURRENT_LIST_DIR}/../external/NoModem")
set(CELL_SCAN_DIR "${NOMODEM_DIR}/apps/cell_scan/main")
set(CELL_SCAN_SRCS
  "${CELL_SCAN_DIR}/scan.c"
  "${CELL_SCAN_DIR}/pss.c"
  "${CELL_SCAN_DIR}/sss.c"
  "${CELL_SCAN_DIR}/synth.c"
  "${CELL_SCAN_DIR}/sib1.c")

idf_component_register(
  SRCS "app_sketch.cpp" "ELECHOUSE_CC1101_SRC_DRV.cpp" "disrupt-stubs.cpp" "sdr_arbiter.cpp" "sdr_cell_buffer.cpp" "sdr_tx_interlock.cpp" "sdr_tx.cpp" "tx_power.cpp" "gov_sig.cpp" ${CELL_SCAN_SRCS}
  INCLUDE_DIRS "."
  REQUIRES arduino-esp32 fatfs wear_levelling Adafruit_PN532 Adafruit_BusIO ArduinoJson IRremote PubSubClient RF24 RadioLib
           esp_sdr sdr_os lte_phy board_xtal phy10 lte_ue esp_timer)

target_include_directories(${COMPONENT_LIB} PRIVATE "${CELL_SCAN_DIR}" "${NOMODEM_DIR}/components/lte_phy")
set_source_files_properties(
  "${CELL_SCAN_DIR}/pss.c"
  "${CELL_SCAN_DIR}/sss.c"
  "${CELL_SCAN_DIR}/synth.c"
  PROPERTIES COMPILE_OPTIONS "-O2;-ffast-math")
