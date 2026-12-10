# Measures what loading a plugin-like DLL costs on the calling (GUI) thread.
# mixed_dll links lhwm-cpp-wrapper.lib like the plugins (which makes it a mixed
# native/.NET image) but never calls it; native_dll is the same without the wrapper.
# Run probe_host.exe from the build folder: no lhwm-wrapper.dll there, so nothing
# can reach LibreHardwareMonitor or the hardware.
cmake_minimum_required(VERSION 3.16)
project(ClrLoadProbe LANGUAGES CXX)
set(LHWM_WRAPPER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/lhwm-cpp-wrapper")
add_library(mixed_dll SHARED probe_dll.cpp)
target_compile_definitions(mixed_dll PRIVATE USE_LHWM)
target_include_directories(mixed_dll PRIVATE ${LHWM_WRAPPER_DIR})
target_compile_options(mixed_dll PRIVATE /EHa)
target_link_libraries(mixed_dll PRIVATE "${LHWM_WRAPPER_DIR}/x64/Release/lhwm-cpp-wrapper.lib")
add_library(native_dll SHARED probe_dll.cpp)
add_executable(probe_host probe_host.cpp)
