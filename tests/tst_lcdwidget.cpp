#include <QtTest>
#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QTimer>
#include "fakes_lcd.h"
#include "fake_openrgb_api.h"
#include "ui/KrakenLCDWidget.h"
#include "ui/KrakenOpenRGBSettings.h"

using namespace NZXTKraken;

namespace {

// Longest gap between two ticks of a 5 ms timer on the GUI thread: any work done
// on that thread (by the widget or by slots it receives) shows up in this gap.
class GuiGapProbe {
public:
    GuiGapProbe()
    {
        m_timer.setTimerType(Qt::PreciseTimer);
        m_timer.setInterval(5);
        QObject::connect(&m_timer, &QTimer::timeout, [this] {
            const qint64 now = m_clock.elapsed();
            m_maxGap = std::max(m_maxGap, now - m_last);
            m_last = now;
        });
    }
    void start() { m_clock.start(); m_last = 0; m_maxGap = 0; m_timer.start(); }
    qint64 stop() { m_timer.stop(); return m_maxGap; }
private:
    QTimer        m_timer;
    QElapsedTimer m_clock;
    qint64        m_last = 0, m_maxGap = 0;
};

void runFor(int ms)
{
    QElapsedTimer t; t.start();
    while (t.elapsed() < ms) QTest::qWait(10);
}

} // namespace

class TestLcdWidget : public QObject {
    Q_OBJECT

    FakeOpenRGBApi m_api;

    void measure(const char* label, DisplayMode mode)
    {
        fakeLcd::reset();
        fakeLcd::state.config.mode   = mode;
        fakeLcd::state.lhwmMapDelayMs = 3000;   // LibreHardwareMonitor start at boot (logs: 3-11 s)
        m_api.controllerQueries = 0;
        m_api.queriesOffGuiThread = 0;
        GuiGapProbe probe;

        QElapsedTimer t; t.start();
        auto* w = new KrakenLCDWidget(&m_api);
        const qint64 ctorMs = t.elapsed();

        probe.start();
        runFor(5000);
        const qint64 hiddenGap = probe.stop();

        t.restart();
        w->resize(1100, 800);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        const qint64 showMs = t.elapsed();

        probe.start();
        runFor(3000);
        const qint64 shownGap = probe.stop();

        t.restart();
        delete w;
        const qint64 dtorMs = t.elapsed();

        qInfo("MEASURE lcd %s: ctor %lld ms | hidden max GUI gap %lld ms | first show %lld ms"
              " | shown max GUI gap %lld ms | dtor %lld ms | frames sent %d"
              " | GetRGBControllers %d calls, %d off GUI thread",
              label, ctorMs, hiddenGap, showMs, shownGap, dtorMs, int(fakeLcd::state.framesSent),
              int(m_api.controllerQueries), int(m_api.queriesOffGuiThread));
    }

private slots:
    void initTestCase()
    {
        m_api.configDir = filesystem::path(
            (QCoreApplication::applicationDirPath() + QStringLiteral("/tst_lcdwidget_config")).toStdWString());
        OpenRGBSettings::init(&m_api);
    }

    // Measurements, not pass/fail checks: GUI thread cost of the widget, hidden then shown.
    void guiThreadCostTriple() { measure("triple (5 fps)", DisplayMode::TRIPLE_INFOGRAPHIC); }
    void guiThreadCostClock()  { measure("clock (30 fps)", DisplayMode::CLOCKFACE); }

    // LibreHardwareMonitor can fail on the first call at boot (driver not loaded yet). The
    // pump plugin retries (PumpWorker::maybeRetryLhwm); the LCD values must come back too.
    void sensorsRecoverAfterFailedLhmStart()
    {
        fakeLcd::reset();
        fakeLcd::state.lhwmMapFailures = 1;
        SystemSensors sensors;
        sensors.startPolling();
        QTRY_VERIFY_WITH_TIMEOUT(sensors.read(SensorType::CPU_TEMP).available, 12000);
        QCOMPARE(sensors.read(SensorType::CPU_TEMP).value, 42.f);
        QCOMPARE(int(fakeLcd::state.lhwmMapCalls), 2);
        sensors.shutdown();
    }
};

QTEST_MAIN(TestLcdWidget)
#include "tst_lcdwidget.moc"
