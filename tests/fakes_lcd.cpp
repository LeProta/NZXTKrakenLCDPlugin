#include "fakes_lcd.h"
#include "device/NZXTKrakenDevice.h"
#include "ui/KrakenUiPersistence.h"
#include "ui/UpdateChecker.h"
#include "lhwm-cpp-wrapper.h"
#include <QThread>
#include <stdexcept>

namespace fakeLcd {
State state;
void reset()
{
    state.present = true; state.openOk = true; state.isOpen = false;
    state.sendFrameMs = 20; state.framesSent = 0;
    state.lhwmMapDelayMs = 0; state.lhwmMapCalls = 0; state.lhwmMapFailures = 0;
    state.config = NZXTKraken::FrameConfig();
    state.saves = 0;
}
} // namespace fakeLcd

using fakeLcd::state;

// ── Device: a Kraken Elite V2 that accepts every frame ───────────────────────
namespace NZXTKraken {

NZXTKrakenDevice::NZXTKrakenDevice() {}
NZXTKrakenDevice::~NZXTKrakenDevice() {}

bool NZXTKrakenDevice::open()
{
    if (!state.present || !state.openOk) return false;
    for (const auto& d : SUPPORTED_DEVICES)
        if (d.pid == 0x3012) m_info = &d;
    state.isOpen = true;
    return true;
}
bool NZXTKrakenDevice::open(uint16_t, uint16_t) { return open(); }
void NZXTKrakenDevice::close() { state.isOpen = false; m_info = nullptr; }
bool NZXTKrakenDevice::isOpen() const { return state.isOpen; }
std::string NZXTKrakenDevice::deviceName() const { return m_info ? m_info->name : "Not connected"; }
QString NZXTKrakenDevice::displayName() const { return QString::fromStdString(deviceName()); }

bool NZXTKrakenDevice::sendFrame(const QByteArray&, uint8_t)
{
    if (!state.isOpen) return false;
    QThread::msleep(state.sendFrameMs);
    ++state.framesSent;
    return true;
}

bool NZXTKrakenDevice::readSensors(DeviceReadings& out)
{
    if (!state.isOpen) return false;
    out.liquidTemp = 30.f; out.pumpRPM = 2000; out.fanRPM = 1200;
    return true;
}

bool NZXTKrakenDevice::setBrightness(int) { return state.isOpen; }
bool NZXTKrakenDevice::anySupportedPresent() { return state.present; }

// ── Persistence kept in memory (the real one writes to %APPDATA%) ────────────
QString KrakenUiPersistence::settingsFilePath() { return QString(); }
FrameConfig KrakenUiPersistence::load() { return state.config; }
bool KrakenUiPersistence::save(const FrameConfig&) { ++state.saves; return true; }

// ── Update checker: the real one queries api.github.com ──────────────────────
UpdateChecker::UpdateChecker(QObject* parent) : QObject(parent) {}
void UpdateChecker::check(const QString&) {}

} // namespace NZXTKraken

// ── LibreHardwareMonitor wrapper ──────────────────────────────────────────────
using SensorMap = std::map<std::string, std::vector<std::tuple<std::string, std::string, std::string>>>;

SensorMap LHWM::GetHardwareSensorMap()
{
    ++state.lhwmMapCalls;
    if (state.lhwmMapDelayMs > 0) QThread::msleep(state.lhwmMapDelayMs);
    if (state.lhwmMapFailures > 0) { --state.lhwmMapFailures; throw std::runtime_error("LHM not ready"); }
    return {
        { "AMD Ryzen 7 7800X3D", { { "Core (Tctl/Tdie)", "Temperature", "/amdcpu/0/temperature/2" },
                                   { "CPU Total", "Load", "/amdcpu/0/load/0" },
                                   { "Core #1", "Clock", "/amdcpu/0/clock/1" } } },
        { "AMD Radeon RX 9070 XT", { { "GPU Core", "Temperature", "/gpu-amd/0/temperature/0" },
                                     { "GPU Core", "Load", "/gpu-amd/0/load/0" },
                                     { "GPU Core", "Clock", "/gpu-amd/0/clock/0" } } },
        { "Generic Memory", { { "Memory", "Load", "/ram/load/0" } } },
    };
}
float LHWM::GetSensorValue(std::string) { return 42.f; }
void LHWM::SetControlValue(std::string, float) {}
void LHWM::SetControlDefault(std::string) {}
std::string LHWM::GetReport() { return {}; }
