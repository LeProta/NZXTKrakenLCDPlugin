cmake_minimum_required(VERSION 3.16)
set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
project(NZXTKrakenLCDBench LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
if(NOT DEFINED CMAKE_PREFIX_PATH AND EXISTS "C:/Qt/6.8.3/msvc2022_64")
    set(CMAKE_PREFIX_PATH "C:/Qt/6.8.3/msvc2022_64")
endif()
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui)

set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/../src)
if(NOT LHWM_WRAPPER_DIR)
    set(LHWM_WRAPPER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/lhwm-cpp-wrapper")
endif()
# Linked against tests/fakes_lcd.cpp, not lhwm-cpp-wrapper.lib: no LibreHardwareMonitor, no USB.
add_executable(bench_render bench_render.cpp fakes_lcd.cpp fakes_lcd.h ${SRC}/ui/UpdateChecker.h
    ${SRC}/renderer/FrameRenderer.cpp ${SRC}/sensors/SystemSensors.cpp)
target_include_directories(bench_render PRIVATE ${SRC} ${CMAKE_CURRENT_SOURCE_DIR} ${LHWM_WRAPPER_DIR})
target_compile_options(bench_render PRIVATE /EHa /utf-8 /bigobj)
target_compile_definitions(bench_render PRIVATE NOMINMAX _USE_MATH_DEFINES)
target_link_libraries(bench_render PRIVATE Qt6::Core Qt6::Gui)

# GUI thread test of the plugin widget against fakes (no USB, no LibreHardwareMonitor, no network).
find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets Test)
add_executable(tst_lcdwidget tst_lcdwidget.cpp fakes_lcd.cpp fakes_lcd.h fake_openrgb_api.h
    ${SRC}/ui/KrakenLCDWidget.cpp ${SRC}/ui/KrakenLCDWidget.h
    ${SRC}/ui/KrakenWorker.cpp ${SRC}/ui/KrakenWorker.h
    ${SRC}/ui/KrakenColorPicker.cpp ${SRC}/ui/KrakenColorPicker.h
    ${SRC}/ui/KrakenMediaCache.cpp ${SRC}/ui/KrakenOpenRGBSettings.cpp ${SRC}/ui/UpdateChecker.h
    ${SRC}/renderer/FrameRenderer.cpp ${SRC}/sensors/SystemSensors.cpp ${SRC}/sensors/MediaSession.cpp)
target_include_directories(tst_lcdwidget PRIVATE ${SRC} ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/openrgb ${LHWM_WRAPPER_DIR})
target_compile_options(tst_lcdwidget PRIVATE /EHa /utf-8 /bigobj)
target_compile_definitions(tst_lcdwidget PRIVATE NOMINMAX _USE_MATH_DEFINES)
target_link_libraries(tst_lcdwidget PRIVATE Qt6::Widgets Qt6::Test ole32 windowsapp)
enable_testing()
add_test(NAME tst_lcdwidget COMMAND tst_lcdwidget)

# NZXTKrakenDevice against in-memory hidapi/libusb (tests/fake_hidapi_libusb.cpp): no real device.
add_executable(tst_lcddevice tst_lcddevice.cpp fake_hidapi_libusb.cpp fake_hidapi_libusb.h
    ${SRC}/device/NZXTKrakenDevice.cpp ${SRC}/device/NZXTKrakenDevice.h)
target_include_directories(tst_lcddevice PRIVATE ${SRC} ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/hidapi/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/libusb/include)
target_compile_options(tst_lcddevice PRIVATE /EHa /utf-8)
target_compile_definitions(tst_lcddevice PRIVATE NOMINMAX)
target_link_libraries(tst_lcddevice PRIVATE Qt6::Core Qt6::Test)
add_test(NAME tst_lcddevice COMMAND tst_lcddevice)

# q565 encoder against a copy of the encoder before its speed-up (tests/q565_reference.h).
add_executable(tst_q565 tst_q565.cpp q565_reference.h ${SRC}/device/q565.h)
target_include_directories(tst_q565 PRIVATE ${SRC} ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(tst_q565 PRIVATE /utf-8)
target_link_libraries(tst_q565 PRIVATE Qt6::Gui Qt6::Test)
add_test(NAME tst_q565 COMMAND tst_q565)
