#include <QtTest>
#include <QImage>
#include <QPainter>
#include <QConicalGradient>
#include <QRandomGenerator>
#include "device/q565.h"
#include "q565_reference.h"

// The q565 stream sent to the Kraken Elite V2 must stay byte for byte what the encoder
// produced before it was sped up (tests/q565_reference.h).
class TestQ565 : public QObject {
    Q_OBJECT

    static QImage image(const QString& kind, int w, int h, QImage::Format fmt = QImage::Format_ARGB32_Premultiplied)
    {
        QImage im(w, h, fmt);
        QRandomGenerator rng(1234);
        if (kind == QLatin1String("black")) {
            im.fill(Qt::black);
        } else if (kind == QLatin1String("white")) {
            im.fill(Qt::white);
        } else if (kind == QLatin1String("gradient")) {
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    im.setPixel(x, y, qRgb(x * 255 / std::max(1, w - 1), y * 255 / std::max(1, h - 1), (x + y) & 0xFF));
        } else if (kind == QLatin1String("photo")) {   // bench_render's test picture
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    im.setPixel(x, y, qRgb((x * 255) / w, (y * 255) / h, ((x ^ y) * 37) & 0xFF));
        } else if (kind == QLatin1String("noise")) {   // alpha too: the encoder compares whole QRgb words
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    im.setPixel(x, y, rng.generate());
        } else if (kind == QLatin1String("palette")) { // more colours than the 64-entry table, with repeats
            QRgb pal[70];
            for (QRgb& c : pal) c = 0xFF000000u | (rng.generate() & 0xFFFFFF);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    im.setPixel(x, y, pal[rng.bounded(70)]);
        } else if (kind == QLatin1String("runs")) {    // run lengths 1..140 around the 62-pixel limit
            int x = 0, y = 0, len = 1, c = 0;
            while (y < h) {
                for (int i = 0; i < len && y < h; ++i) {
                    im.setPixel(x, y, c ? qRgb(200, 30, 90) : qRgb(10, 250, 40));
                    if (++x == w) { x = 0; ++y; }
                }
                c ^= 1; len = len % 140 + 1;
            }
        } else if (kind == QLatin1String("ui")) {      // what the renderer draws: arcs, text, round dots
            im.fill(Qt::black);
            QPainter p(&im);
            p.setRenderHint(QPainter::Antialiasing);
            QConicalGradient g(w / 2.0, h / 2.0, 30);
            g.setColorAt(0, QColor("#00b4ff")); g.setColorAt(1, QColor("#f100ff"));
            p.setPen(QPen(QBrush(g), w * 0.04, Qt::SolidLine, Qt::RoundCap));
            p.drawArc(QRectF(w * 0.03, h * 0.03, w * 0.94, h * 0.94), 16 * 220, -16 * 200);
            p.setBrush(QColor("#7C3AED")); p.setPen(Qt::NoPen);
            p.drawEllipse(QPointF(w * 0.3, h * 0.7), w * 0.05, w * 0.05);
            QFont f; f.setPixelSize(std::max(1, h / 4));
            p.setFont(f); p.setPen(Qt::white);
            p.drawText(QRectF(0, 0, w, h), Qt::AlignCenter, QStringLiteral("42°"));
        }
        return im;
    }

private slots:
    void sameBytesAsReference_data()
    {
        QTest::addColumn<QImage>("img");
        const QStringList kinds = { "black", "white", "gradient", "photo", "noise", "palette", "runs", "ui" };
        for (const QString& k : kinds) {
            QTest::newRow(qPrintable(k + " 640x640")) << image(k, 640, 640);
            QTest::newRow(qPrintable(k + " 480x480")) << image(k, 480, 480);
            QTest::newRow(qPrintable(k + " 63x5")) << image(k, 63, 5);
            QTest::newRow(qPrintable(k + " RGB32 200x130")) << image(k, 200, 130, QImage::Format_RGB32);
        }
        QTest::newRow("1x1") << image(QStringLiteral("noise"), 1, 1);
        QTest::newRow("null") << QImage();
    }
    void sameBytesAsReference()
    {
        QFETCH(QImage, img);
        const QByteArray want = Q565_Reference::encode(img);
        QCOMPARE(Q565_Encoder::encode(img), want);
        QByteArray reused(1 << 21, '\x5A');            // FrameRenderer::toQ565 reuses one buffer
        Q565_Encoder::encode(img, &reused);
        QCOMPARE(reused, want);
        Q565_Encoder::encode(img, &reused);
        QCOMPARE(reused, want);
    }

    // Measurement, not a pass/fail check: ms per 640x640 frame, reference vs current encoder.
    void speed()
    {
        for (const char* k : { "black", "ui", "photo", "noise" }) {
            const QImage img = image(QString::fromLatin1(k), 640, 640);
            QByteArray buf; buf.reserve(1 << 21);
            const auto time = [&](auto encode) {
                for (int i = 0; i < 3; ++i) encode(img, &buf);
                QElapsedTimer t; t.start();
                int n = 0;
                do { encode(img, &buf); ++n; } while (t.elapsed() < 500);
                return t.nsecsElapsed() / 1e6 / n;
            };
            const double ref = time([](const QImage& i, QByteArray* b) { Q565_Reference::encode(i, b); });
            const double cur = time([](const QImage& i, QByteArray* b) { Q565_Encoder::encode(i, b); });
            qInfo("MEASURE q565 %-6s: reference %.2f ms, current %.2f ms per frame (%lld bytes)",
                  k, ref, cur, qint64(buf.size()));
        }
    }
};

QTEST_MAIN(TestQ565)
#include "tst_q565.moc"
