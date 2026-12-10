#include <QGuiApplication>
#include <QElapsedTimer>
#include <QImage>
#include <QPainter>
#include <QTemporaryDir>
#include <cmath>
#include <cstdio>
#include "renderer/FrameRenderer.h"

using namespace NZXTKraken;

// Per-frame cost of each step of KrakenWorker::renderTick (worker thread) and of
// LCDPreviewWidget::setFrame (GUI thread). Sensors come from tests/fakes_lcd.cpp.
struct Stat { double render = 0, scale = 0, q565 = 0, jpeg = 0, hash = 0, preview = 0, cmp = 0; qint64 q565Bytes = 0, jpegBytes = 0; };

// Music-like levels for the audio visualiser, new every frame (no WASAPI capture).
static QVector<float> musicBands(int frame)
{
    QVector<float> b(64);
    for (int i = 0; i < 64; ++i)
        b[i] = 0.25f + 0.2f * std::sin(i * 0.37f + frame * 0.45f) + 0.1f * std::sin(i * 1.3f - frame * 0.8f);
    return b;
}

static Stat run(FrameRenderer& r, const FrameConfig& cfg, int frames, bool music = false)
{
    Stat s;
    QElapsedTimer t;
    QImage previous;
    for (int i = 0; i < frames; ++i) {
        if (music) r.setAudioLevels(musicBands(i));
        t.start();
        const QImage frame = r.render(cfg);
        s.render += t.nsecsElapsed() / 1e6;

        t.start();
        volatile bool same = (frame == previous);   // KrakenWorker's unchanged-frame check
        (void)same;
        s.cmp += t.nsecsElapsed() / 1e6;
        previous = frame;

        t.start();
        const QByteArray q = FrameRenderer::toQ565(frame);
        s.q565 += t.nsecsElapsed() / 1e6;
        s.q565Bytes += q.size();

        t.start();
        volatile size_t h = qHash(q);   // unchanged-frame check
        (void)h;
        s.hash += t.nsecsElapsed() / 1e6;

        t.start();
        const QImage preview = frame.scaled(208, 208, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        s.preview += t.nsecsElapsed() / 1e6;

        t.start();
        const QImage small = frame.scaled(480, 480, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        s.scale += t.nsecsElapsed() / 1e6;

        t.start();
        const QByteArray j = FrameRenderer::toJpeg(small, 90);
        s.jpeg += t.nsecsElapsed() / 1e6;
        s.jpegBytes += j.size();
    }
    s.render /= frames; s.scale /= frames; s.q565 /= frames; s.jpeg /= frames; s.hash /= frames; s.preview /= frames;
    s.cmp /= frames;
    s.q565Bytes /= frames; s.jpegBytes /= frames;
    return s;
}

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    const int frames = argc > 1 ? atoi(argv[1]) : 200;

    QTemporaryDir tmp;
    QString img = argc > 2 ? QString::fromLocal8Bit(argv[2]) : tmp.filePath("test.png");
    if (argc <= 2) {
        QImage im(1200, 1200, QImage::Format_RGB32);
        for (int y = 0; y < im.height(); ++y)
            for (int x = 0; x < im.width(); ++x)
                im.setPixel(x, y, qRgb((x * 255) / 1200, (y * 255) / 1200, ((x ^ y) * 37) & 0xFF));
        im.save(img);
    }

    SystemSensors sensors;
    sensors.startPolling();          // fake LibreHardwareMonitor: every sensor reads 42
    sensors.setLiquidTemp(31.5f);
    FrameRenderer r(&sensors);

    struct Case { const char* name; FrameConfig cfg; bool music = false; };
    QVector<Case> cases;
    FrameConfig c;
    c.mode = DisplayMode::SINGLE_INFOGRAPHIC; cases.append({ "single infographic", c });
    c.mode = DisplayMode::DUAL_INFOGRAPHIC;   cases.append({ "dual infographic", c });
    c.mode = DisplayMode::TRIPLE_INFOGRAPHIC; cases.append({ "triple infographic", c });
    c.mode = DisplayMode::CLOCKFACE;          cases.append({ "clock", c });
    c.clockStyle = 1;                         cases.append({ "clock arc", c });
    c.clockStyle = 2;                         cases.append({ "clock digital", c });
    c.mode = DisplayMode::AUDIO_VISUAL;       cases.append({ "audio visual", c });
    cases.append({ "audio bars music", c, true });
    c.audioConnected = true;                  cases.append({ "audio contour music", c, true });
    c.mode = DisplayMode::NOW_PLAYING;        cases.append({ "now playing (idle)", c });
    c.mode = DisplayMode::IMAGE_GIF; c.gifPath = img; cases.append({ "static image", c });

    std::printf("%-20s %9s %9s %9s %9s %9s %9s %9s %11s %11s\n", "mode (ms/frame)", "render", "cmp", "q565", "hash",
                "prev208", "scale480", "jpeg480", "q565 bytes", "jpeg bytes");
    for (const Case& k : cases) {
        run(r, k.cfg, 5, k.music);
        const Stat s = run(r, k.cfg, frames, k.music);
        std::printf("%-20s %9.2f %9.2f %9.2f %9.2f %9.2f %9.2f %9.2f %11lld %11lld\n", k.name, s.render, s.cmp,
                    s.q565, s.hash, s.preview, s.scale, s.jpeg, s.q565Bytes, s.jpegBytes);
    }
    return 0;
}
