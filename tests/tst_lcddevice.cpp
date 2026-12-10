#include <QtTest>
#include <QByteArray>
#include <QElapsedTimer>
#include <QMutex>
#include <atomic>
#include <cmath>
#include <string>
#include <vector>
#include <windows.h>
#include "fake_hidapi_libusb.h"
// Test access to the HID handle: open() would enumerate the real cooler.
#define private public
#include "device/NZXTKrakenDevice.h"
#undef private

using namespace NZXTKraken;

namespace {

// 0x75 0x01 status report, laid out as NZXTKrakenDevice::readSensors() parses it.
std::vector<uint8_t> statusReport(float liquidC)
{
    std::vector<uint8_t> r(512, 0);
    r[0] = 0x75; r[1] = 0x01;
    r[15] = uint8_t(liquidC);
    r[16] = uint8_t(std::lround((liquidC - std::floor(liquidC)) * 10.f));
    r[17] = 0xD0; r[18] = 0x07;   // pump 2000 RPM
    return r;
}

// Elite V2 reached through hidapi only (no WinHID handle, no libusb).
void attachFakeHid(NZXTKrakenDevice& d)
{
    for (const auto& i : SUPPORTED_DEVICES)
        if (i.pid == 0x3012) d.m_info = &i;
    d.m_hid = fakeHid::handle();
}

} // namespace

class TestLcdDevice : public QObject {
    Q_OBJECT
private slots:
    void init() { fakeHid::reset(); }

    // The cooler pushes status reports on its own and answers the pump plugin's 0x74
    // requests on every open handle: a report already queued is not the answer to this request.
    void readSensorsReturnsTheReplyToItsRequest()
    {
        NZXTKrakenDevice dev;
        attachFakeHid(dev);
        fakeHid::inputQueue.push_back(statusReport(25.0f));            // queued earlier
        fakeHid::onWrite = [](const std::vector<uint8_t>& cmd) {
            if (cmd.size() >= 2 && cmd[0] == 0x74 && cmd[1] == 0x01)
                fakeHid::inputQueue.push_back(statusReport(31.5f));   // reply to this request
        };

        DeviceReadings r;
        QVERIFY(dev.readSensors(r));
        QCOMPARE(r.liquidTemp, 31.5f);
        QCOMPARE(r.pumpRPM, 2000);
    }

    // Another report (answer to another command, from this or the pump plugin's handle)
    // can arrive between the drain and the status reply: skip it, as the pump plugin does.
    void readSensorsSkipsOtherReports()
    {
        NZXTKrakenDevice dev;
        attachFakeHid(dev);
        fakeHid::onWrite = [](const std::vector<uint8_t>& cmd) {
            if (cmd.size() >= 2 && cmd[0] == 0x74 && cmd[1] == 0x01) {
                fakeHid::inputQueue.push_back({ 0x73, 0x01, 0x00, 0x00 });
                fakeHid::inputQueue.push_back(statusReport(31.5f));
            }
        };

        DeviceReadings r;
        QVERIFY(dev.readSensors(r));
        QCOMPARE(r.liquidTemp, 31.5f);
    }
};

QTEST_GUILESS_MAIN(TestLcdDevice)
#include "tst_lcddevice.moc"
