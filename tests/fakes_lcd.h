#pragma once
#include <QByteArray>
#include <atomic>
#include "renderer/FrameRenderer.h"

// Test doubles for the LCD plugin: no USB/HID, no LibreHardwareMonitor, no network,
// no file outside the test's build directory.
namespace fakeLcd {

struct State {
    bool              present        = true;
    bool              openOk         = true;
    std::atomic<bool> isOpen{false};
    int               sendFrameMs    = 20;     // simulated USB transfer time per frame
    std::atomic<int>  framesSent{0};
    int               lhwmMapDelayMs = 0;      // simulated slow LibreHardwareMonitor start (boot)
    std::atomic<int>  lhwmMapCalls{0};
    std::atomic<int>  lhwmMapFailures{0};      // next N GetHardwareSensorMap() calls throw
    NZXTKraken::FrameConfig config;            // what KrakenUiPersistence::load() returns
    std::atomic<int>  saves{0};
};

extern State state;
void reset();

} // namespace fakeLcd
