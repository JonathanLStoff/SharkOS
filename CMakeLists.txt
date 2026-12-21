# ESP-IDF 6.1.1 build of SharkOS with arduino-esp32 4.0.0 as a component.
# The Arduino sketch (main/*.ino) is compiled via main/app_sketch.cpp, a unified
# translation unit regenerated from the .ino files (see tools/gen_unified.sh).
# The legacy arduino-cli build (Makefile) is left intact and still works.
cmake_minimum_required(VERSION 3.22)

# NoModem SDR components (vendored, no component manager). The build compiles only
# what main REQUIRES pulls in: esp_sdr/sdr_os/lte_phy/board_xtal for the cell scanner.
# phy10/lte_ue/lte20/lte_netif stay unreferenced and are not compiled.
# See @sdr-component-port / @epic-sdr-lte-spectrum.
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/external/NoModem/components")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(sharkos)

# arduino-esp32 4.0.0 on IDF 6.1.1 trips two -Werror promotions inside Espressif's
# own headers/libraries; relax just those (appended last, so they win on the line).
idf_build_set_property(COMPILE_OPTIONS "-Wno-error=missing-field-initializers" APPEND)
idf_build_set_property(COMPILE_OPTIONS "-Wno-error=cpp" APPEND)
# SharkOS's own code (ported from the warning-tolerant Arduino build) trips a few more.
idf_build_set_property(COMPILE_OPTIONS "-Wno-error=type-limits" APPEND)
idf_build_set_property(COMPILE_OPTIONS "-Wno-error=maybe-uninitialized" APPEND)
idf_build_set_property(COMPILE_OPTIONS "-Wno-error=unused-function" APPEND)
idf_build_set_property(COMPILE_OPTIONS "-Wno-error=unused-variable" APPEND)
idf_build_set_property(COMPILE_OPTIONS "-Wno-error=unused-but-set-variable" APPEND)
idf_build_set_property(COMPILE_OPTIONS "-Wno-error=format" APPEND)
# Route Arduino `Serial` to USB-Serial/JTAG (HWCDC) so Serial.print reaches USB, not UART0 pins.
idf_build_set_property(COMPILE_DEFINITIONS "ARDUINO_USB_CDC_ON_BOOT=1" APPEND)
idf_build_set_property(COMPILE_DEFINITIONS "ARDUINO_USB_MODE=1" APPEND)
