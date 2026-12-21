file(GLOB_RECURSE srcs "${CMAKE_CURRENT_LIST_DIR}/src/*.c" "${CMAKE_CURRENT_LIST_DIR}/src/*.cpp")
idf_component_register(SRCS ${srcs} INCLUDE_DIRS "src" REQUIRES arduino-esp32)
