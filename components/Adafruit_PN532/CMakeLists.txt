file(GLOB srcs "${CMAKE_CURRENT_LIST_DIR}/*.c" "${CMAKE_CURRENT_LIST_DIR}/*.cpp")
idf_component_register(SRCS ${srcs} INCLUDE_DIRS "." REQUIRES arduino-esp32 Adafruit_BusIO)
