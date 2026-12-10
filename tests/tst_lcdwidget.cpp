#include <QtTest>
#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QTimer>
#include <QtWidgets>
#include <windows.h>
#include <intrin.h>
#include "fakes_lcd.h"
#include "fake_openrgb_api.h"
#include "ui/KrakenLCDWidget.h"
#include "ui/KrakenWorker.h"
#include "device/NZXTKrakenDevice.h"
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

// OpenRGB's own window is up before a plugin tab is shown: fonts, style and native
// windowing are already initialised there, so do it here before measuring.
void warmUpQt()
{
    QWidget warm;
    auto* l = new QVBoxLayout(&warm);
    auto* cb = new QComboBox; cb->addItems({ QStringLiteral("a"), QStringLiteral("b") });
    l->addWidget(cb); l->addWidget(new QLabel(QStringLiteral("x"))); l->addWidget(new QPushButton(QStringLiteral("y")));
    l->addWidget(new QLineEdit); l->addWidget(new QSpinBox); l->addWidget(new QSlider); l->addWidget(new QCheckBox);
    warm.show();
    if (!QTest::qWaitForWindowExposed(&warm))
        qWarning("warm-up window not exposed");
}

// CPU time (all threads, user + kernel) used by this process so far, in ms. Counted in
// cycles (QueryProcessCycleTime, exact) rather than GetProcessTimes (15.6 ms quanta), and
// converted with the time-stamp counter rate measured once.
double processCpuMs()
{
    static const double tscPerMs = [] {
        QElapsedTimer t; t.start();
        const unsigned long long c0 = __rdtsc();
        while (t.elapsed() < 200) {}
        return double(__rdtsc() - c0) / (t.nsecsElapsed() / 1e6);
    }();
    ULONG64 cycles = 0;
    QueryProcessCycleTime(GetCurrentProcess(), &cycles);
    return double(cycles) / tscPerMs;
}

// Mean CPU ms used per second of wall time over ms milliseconds.
double cpuPerSecond(int ms)
{
    const double c0 = processCpuMs();
    runFor(ms);
    return (processCpuMs() - c0) * 1000.0 / ms;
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

        warmUpQt();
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

    // Measurement, not a pass/fail check: CPU used by the whole plugin (render, encode,
    // sensors, GUI) per second, widget hidden, after a 2 s warm-up; idle = same loop, no widget.
    void cpuCost()
    {
        if (!qEnvironmentVariableIsSet("NZXT_MEASURE_CPU"))
            QSKIP("~50 s measurement: set NZXT_MEASURE_CPU=1 to run it");
        QTemporaryDir tmp;
        const QString picture = tmp.filePath(QStringLiteral("picture.png"));   // bench_render's test picture
        {
            QImage im(1200, 1200, QImage::Format_RGB32);
            for (int y = 0; y < im.height(); ++y)
                for (int x = 0; x < im.width(); ++x)
                    im.setPixel(x, y, qRgb((x * 255) / 1200, (y * 255) / 1200, ((x ^ y) * 37) & 0xFF));
            QVERIFY(im.save(picture));
        }
        const QString gif = qEnvironmentVariable("NZXT_MEASURE_GIF");   // optional: an animated GIF to measure
        const double idle = cpuPerSecond(5000);
        const struct { const char* name; DisplayMode mode; int style; bool gif; } cases[] = {
            { "single", DisplayMode::SINGLE_INFOGRAPHIC, 0, false }, { "triple", DisplayMode::TRIPLE_INFOGRAPHIC, 0, false },
            { "clock", DisplayMode::CLOCKFACE, 0, false }, { "clock arc", DisplayMode::CLOCKFACE, 1, false },
            { "digital", DisplayMode::CLOCKFACE, 2, false }, { "picture", DisplayMode::IMAGE_GIF, 0, false },
            { "gif", DisplayMode::IMAGE_GIF, 0, true },
        };
        for (const auto& c : cases) {
            if (c.gif && gif.isEmpty())
                continue;
            fakeLcd::reset();
            fakeLcd::state.config.mode = c.mode;
            fakeLcd::state.config.clockStyle = c.style;
            fakeLcd::state.config.gifPath = c.gif ? gif : picture;
            auto* w = new KrakenLCDWidget(&m_api);
            runFor(2000);
            const double busy = cpuPerSecond(10000);
            const int sent = fakeLcd::state.framesSent;
            delete w;
            qInfo("MEASURE lcd cpu %-9s: %6.1f ms CPU/s (idle loop %4.1f) | frames sent %d",
                  c.name, busy, idle, sent);
        }
    }

    // An unchanged frame is not sent again for a second, then is (the device needs it).
    void unchangedFrameIsResentEverySecond()
    {
        fakeLcd::reset();
        fakeLcd::state.config.mode = DisplayMode::TRIPLE_INFOGRAPHIC;   // fake sensors do not change
        fakeLcd::state.sendFrameMs = 0;
        KrakenLCDWidget w(&m_api);
        QTRY_VERIFY_WITH_TIMEOUT(fakeLcd::state.framesSent >= 1, 3000);
        const int first = fakeLcd::state.framesSent;
        runFor(3300);
        const int resent = fakeLcd::state.framesSent - first;
        QVERIFY2(resent >= 2 && resent <= 4, qPrintable(QString::number(resent)));
    }

    // Frames drawn per 2 s by the worker for each clock style. The arc and digital clocks show
    // hours and minutes only: drawn 5 times a second like the infographics, not 30. The analog
    // clock keeps 30 for its seconds hand. A style change while running applies at once.
    void clockCadence_data()
    {
        QTest::addColumn<int>("startStyle");
        QTest::addColumn<int>("style");
        QTest::addColumn<int>("minFrames");
        QTest::addColumn<int>("maxFrames");
        QTest::newRow("analog") << 0 << 0 << 30 << 70;
        QTest::newRow("arc") << 1 << 1 << 6 << 14;
        QTest::newRow("digital") << 2 << 2 << 6 << 14;
        QTest::newRow("analog -> arc") << 0 << 1 << 6 << 14;
        QTest::newRow("arc -> analog") << 1 << 0 << 30 << 70;
    }
    void clockCadence()
    {
        QFETCH(int, startStyle);
        QFETCH(int, style);
        QFETCH(int, minFrames);
        QFETCH(int, maxFrames);
        fakeLcd::reset();
        fakeLcd::state.sendFrameMs = 0;
        NZXTKrakenDevice dev;
        SystemSensors sensors;
        KrakenWorker worker(&dev, &sensors);
        FrameConfig cfg;
        cfg.mode = DisplayMode::CLOCKFACE;
        cfg.clockStyle = startStyle;
        worker.setConfig(cfg);
        int frames = 0;
        connect(&worker, &KrakenWorker::previewReady, this, [&] { ++frames; });
        worker.start();
        runFor(500);
        cfg.clockStyle = style;
        worker.setConfig(cfg);
        QTest::qWait(50);
        frames = 0;
        runFor(2000);
        worker.stop();
        QVERIFY2(frames >= minFrames && frames <= maxFrames, qPrintable(QString::number(frames)));
    }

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
