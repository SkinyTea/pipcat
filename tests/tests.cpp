#include "overlay.h"
#include "panel.h"
#include "playground.h"

#include <KCModule>
#include <KPluginFactory>
#include <QComboBox>
#include <QPluginLoader>
#include <QSlider>
#include <QTemporaryDir>
#include <QTest>
#include <effect/effect.h>
#include <algorithm>
#include <cmath>
#include <numbers>

using namespace Pip;
class PipTests : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void staysBesidePointer()
    {
        Cat cat;
        Settings s;
        qint64 now = 0;
        for (auto screen : {QRectF(0, 0, 1920, 1080), QRectF(-1600, -180, 1600, 900)}) {
            for (int i = 0; i < 250; ++i) {
                s.size = i % 2 ? 112 : 32;
                const auto p
                    = screen.topLeft() + QPointF((i * 197) % int(screen.width()), (i * 61) % int(screen.height()));
                auto frame = cat.step(now += 16, p, screen, s);
                QVERIFY(screen.contains(frame.rect));
                QVERIFY(!frame.rect.contains(p));
                QVERIFY(screen.contains(frame.paintRect()));
                QVERIFY(!frame.paintRect().contains(p));
                QCOMPARE(frame.rect.width(), s.size);
            }
        }
    }

    void followsAndFlips()
    {
        Cat cat;
        const QRectF screen(0, 0, 800, 600);
        const auto frame = [&](int t, int x) { return cat.step(t, {qreal(x), 85}, screen, {}); };
        QCOMPARE(frame(0, 600).pose.side, 0);
        QVERIFY(frame(16, 300).pose.gait > 0);
        const auto start = frame(32, 799);
        QVERIFY(start.pose.side > 0 && start.pose.side < .1);
        for (int t = 48; t <= 480; t += 16) {
            auto f = frame(t, 799);
            QVERIFY(!f.rect.contains(799, 85));
        }
        QCOMPARE(frame(496, 725).pose.side, 1);
        for (int t = 512; t <= 900; t += 16)
            frame(t, 600);
        QCOMPARE(frame(910, 600).pose.side, 0);
    }

    void sleepsAndBoops()
    {
        Cat cat;
        const auto frame = [&](int t) { return cat.step(t, {45, 55}, {0, 0, 800, 600}, {}); };
        QCOMPARE(frame(0).pose.sleep, 0);
        for (int t = 16; t < 9100; t += 16) {
            auto f = frame(t);
            if (t == 2000) {
                QCOMPARE(f.pose.sit, 1);
                QCOMPARE(f.pose.lie, 0);
            }
            if (t == 7744)
                QVERIFY(f.pose.lie > .8 && f.pose.sleep < .1);
        }
        const auto nap = frame(9100);
        QCOMPARE(nap.pose.sleep, 1);
        QVERIFY(nap.delayMs > 0);
        cat.button(Qt::LeftButton, true, {45, 55}, 9200);
        const auto wake = frame(9200);
        QCOMPARE(wake.pose.lie, 1.);
        QVERIFY(wake.pose.sleep < .1);
        QCOMPARE(wake.pose.left, 0.);
        cat.button(Qt::LeftButton, false, {45, 55}, 9250);
        auto boop = frame(9300);
        QVERIFY(boop.pose.sleep < .1);
        QVERIFY(boop.pose.lie < .5 && boop.pose.left == 0.);
        boop = frame(9420);
        QVERIFY(boop.pose.left > .8 && boop.pose.right == 0);
        QCOMPARE(boop.delayMs, 0);
        QVERIFY(frame(9450).pose.stretch > .9);
        const auto tap = frame(9550);
        QVERIFY(tap.pose.leftReach > .95 && tap.pose.leftImpact > .95);
        cat.button(Qt::RightButton, true, {45, 55}, 9800);
        boop = frame(9900);
        QVERIFY(boop.pose.left == 0 && boop.pose.right > .8);
        QCOMPARE(frame(10400).pose.right, 0);
    }

    void walkAndRun()
    {
        for (int hz : {30, 60, 120, 144, 240}) {
            Cat cat;
            const auto frame = [&](int i, double x) {
                return cat.step(qRound(1000. * i / hz), {x, 300}, {0, 0, 1920, 1080}, {});
            };
            for (int i = 0; i < hz; ++i)
                frame(i, 1500 - 180. * i / hz);
            auto walk = frame(hz, 1320);
            QVERIFY(walk.pose.gait > .9 && walk.pose.run < .1);
            QVERIFY(std::abs(walk.rect.x() - 1352) < 4);
            for (int i = 1; i < hz; ++i)
                frame(hz + i, 1320 - 1020. * i / hz);
            auto run = frame(hz * 2, 300);
            QVERIFY(run.pose.gait > .9 && run.pose.run > .9);
            QVERIFY(run.pose.lookX < -.9);
            QCOMPARE(run.delayMs, 0);
            for (int i = 1; i < hz; ++i)
                frame(hz * 2 + i, 300);
            auto rest = frame(hz * 3, 300);
            QCOMPARE(rest.pose.gait, 0);
            QVERIFY(std::abs(rest.rect.x() - 322) < .1);
        }
    }

    void stride_data()
    {
        QTest::addColumn<int>("coat");
        QTest::addColumn<int>("direction");
        QTest::newRow("midnight-left") << int(Midnight) << -1;
        QTest::newRow("midnight-right") << int(Midnight) << 1;
        QTest::newRow("fox-left") << int(RedFox) << -1;
        QTest::newRow("fox-right") << int(RedFox) << 1;
    }

    void stride()
    {
        QFETCH(int, coat);
        QFETCH(int, direction);
        const Settings settings{.coat = coat, .size = 112};
        const QRectF screen(-1440, 0, 2880, 900);
        int walkArea = 0, walkWidth = 0;
        for (int speed : {160, 400, 800}) {
            Cat cat;
            int area = 0, width = 0;
            for (int i = 0; i < 80; ++i) {
                const int t = qRound(1000. * i / 60);
                const QPointF pointer(direction * speed * t / 1000., 400);
                const auto f = cat.step(t, pointer, screen, settings);
                if (i < 20)
                    continue;
                QVERIFY(screen.contains(f.paintRect()));
                const double gap = f.paintRect().left() - pointer.x();
                QVERIFY(gap >= (speed == 160 ? 14 : 21.9));
                QVERIFY(speed == 160 ? f.pose.run < .1 : f.pose.run > .9);
                const auto image = f.render(coat, 1);
                QCOMPARE(image.size(), QSize(qCeil(f.paintRect().width()), settings.size));
                int first = image.width(), last = -1;
                for (int y = 0; y < image.height(); ++y) {
                    const auto line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
                    for (int x = 0; x < image.width(); ++x) {
                        if (qAlpha(line[x]) > 120) {
                            first = std::min(first, x);
                            last = std::max(last, x);
                            ++area;
                        }
                    }
                }
                width += last - first + 1;
            }
            // Compare whole cycles. A bounding animal should extend on
            // average and keep its mass, even during the fastest chase.
            if (speed == 160) {
                walkArea = area;
                walkWidth = width;
            } else {
                QVERIFY(area > .9 * walkArea);
                QVERIFY(width > walkWidth * (coat == Midnight ? 1.25 : 1.12));
            }
        }
    }

    void steadyMotion()
    {
        for (int hz : {60, 120, 144, 165, 240}) {
            for (double speed : {-900., -300., 200., 250., 300., 450., 1100.}) {
                Cat cat;
                double last = 0;
                for (int i = 0; i < hz; ++i) {
                    const int t = qRound(1000. * i / hz);
                    auto f = cat.step(t, {1200. + speed * t / 1000., 300}, {0, 0, 3000, 750}, {});
                    if (i > hz / 2) {
                        const int elapsed = t - qRound(1000. * (i - 1) / hz);
                        const auto measured = 1000. * (f.rect.x() - last) / elapsed;
                        QVERIFY(std::abs(measured - speed) < std::abs(speed) * .02);
                    }
                    last = f.rect.x();
                }
            }
        }
    }

    void turns()
    {
        for (int hz : {60, 120, 144, 240}) {
            Cat cat;
            const auto follow = [&](int i, double x, double y) {
                return cat.step(qRound(1000. * i / hz), {x, y}, {0, 0, 1200, 800}, {}).pose;
            };
            for (int i = 0; i < hz; ++i)
                follow(i, 100 + 180. * i / hz, 400);
            Pose p = follow(hz, 280, 400);
            QVERIFY(std::abs(p.heading - std::numbers::pi / 2) < .02);
            bool leads = false;
            for (int i = 1; i <= hz; ++i) {
                const double previous = p.heading;
                p = follow(hz + i, 280, 400 - 160. * i / hz);
                QVERIFY(std::abs(p.heading - previous) < .42);
                if (p.headHeading > p.heading + .045 && p.tailHeading < p.heading - .045)
                    leads = true;
            }
            QVERIFY(leads);
            QVERIFY(std::abs(p.heading - std::numbers::pi) < .02);
            for (int i = 1; i < hz / 3; ++i)
                p = follow(2 * hz + i, 280, 240);
            QVERIFY(std::abs(p.heading - std::numbers::pi) < .02);
        }
    }

    void scroll()
    {
        for (int direction : {-1, 1}) {
            Cat cat;
            auto step = [&](int t) { return cat.step(t, {140, 180}, {0, 0, 800, 600}, {}); };
            step(0);
            cat.scroll(0, 1);
            QCOMPARE(step(2).pose.tuck, 0.);
            double previous = 0;
            for (int t = 10; t <= 1250; t += 10) {
                if (t <= 1000)
                    cat.scroll(direction, t);
                auto f = step(t);
                const double angle = f.pose.roll * direction;
                QVERIFY(angle >= previous && angle - previous <= 7.51);
                if (t >= 150) {
                    QCOMPARE(f.pose.tuck, 1.);
                    QCOMPARE(f.delayMs, 0);
                }
                previous = angle;
            }
            QVERIFY(previous > 720);
            QCOMPARE(step(1970).pose.tuck, 0.);
            cat.scroll(-direction, 2000);
            QVERIFY(step(2200).pose.roll * direction < 0);
            const auto before = step(2230).pose.roll;
            cat.scroll(direction, 2230);
            const auto after = step(2230).pose.roll;
            QVERIFY(std::abs(std::remainder(after - before, 360.)) < .001);
            QVERIFY((step(2250).pose.roll - after) * direction > 0);
            QCOMPARE(step(3100).pose.roll, 0.);
        }
    }

    void subpixelMotion()
    {
        // The global alpha centroid should continue moving smoothly over a
        // texture boundary even though the scene item's origin is rounded.
        for (qreal scale : {1., 1.25, 1.5, 2.}) {
            double start = 0;
            for (int i = 0; i <= 8; ++i) {
                Frame frame{{-410. + i / (8 * scale), 20, 72, 72}, {}, 0};
                const QImage image = frame.render(Midnight, scale);
                double weight = 0, sum = 0;
                for (int y = 0; y < image.height(); ++y) {
                    for (int x = 0; x < image.width(); ++x) {
                        const auto alpha = qAlpha(image.pixel(x, y));
                        weight += alpha;
                        sum += x * alpha;
                    }
                }
                const double center = frame.alignedPosition(scale).x() * scale + sum / weight;
                if (!i)
                    start = center;
                QVERIFY(std::abs(center - start - i / 8.) < .045);
            }
        }
    }

    void playground()
    {
        for (int index = 1; index <= int(Demo::Rest); ++index) {
            Example demo;
            const auto action = Demo(index);
            double peak = 0;
            for (int t = 0; t < 6000; t += 16) {
                auto f = demo.frame(action, t, {0, 0, 550, 270}, {});
                const auto &pose = f.pose;
                double weight = 0;
                switch (action) {
                case Demo::Walk:
                    weight = pose.gait;
                    break;
                case Demo::Run:
                    weight = pose.run;
                    break;
                case Demo::Paws:
                    weight = std::min(pose.left, pose.right);
                    break;
                case Demo::Meow:
                    weight = pose.meow;
                    break;
                case Demo::Purr:
                    weight = pose.purr;
                    break;
                case Demo::Roll:
                    weight = pose.roll / 360;
                    break;
                case Demo::Tumble:
                    weight = pose.fall;
                    break;
                case Demo::Stretch:
                    weight = pose.stretch;
                    break;
                case Demo::Busy:
                    weight = pose.loading;
                    break;
                case Demo::Yarn:
                    weight = pose.yarn;
                    break;
                case Demo::Rest:
                    weight = pose.sleep;
                    break;
                default:
                    break;
                }
                peak = std::max(peak, weight);
            }
            QVERIFY2(peak > .50, qPrintable(QString("Missing reaction in demo %1 (%2)").arg(index).arg(peak)));
        }
    }

    void holdsAndGestures()
    {
        Cat cat;
        const QPointF point(100, 100);
        auto step = [&](int t, int x = 100, bool busy = false) {
            return cat.step(t, {double(x), 100}, {0, 0, 800, 600}, {}, busy).pose;
        };
        step(0);
        cat.button(Qt::LeftButton, true, point, 20);
        for (int t = 20; t < 800; t += 20)
            step(t);
        QVERIFY(step(800).purr > .9);
        for (int t = 820; t < 1200; t += 20)
            step(t, 140);
        const auto drag = step(1200, 140);
        QVERIFY(drag.purr < .1 && drag.yarn > .9);
        cat.button(Qt::LeftButton, false, {140, 100}, 1220);
        for (int t = 1220; t < 1800; t += 20)
            step(t, 140, true);
        const auto busy = step(1800, 140, true);
        QVERIFY(busy.yarn < .1 && busy.loading > .9);
        cat.button(Qt::MiddleButton, true, point, 2000);
        const auto both = step(2100);
        QCOMPARE(both.left, 1);
        QCOMPARE(both.right, 1);
        cat.button(Qt::LeftButton, true, point, 2300);
        cat.button(Qt::LeftButton, false, point, 2350);
        cat.button(Qt::LeftButton, true, point, 2450);
        QVERIFY(step(2600).meow > .85);
    }

    void yarnMotion_data()
    {
        QTest::addColumn<int>("coat");
        QTest::newRow("midnight") << int(Midnight);
        QTest::newRow("fox") << int(RedFox);
    }

    void yarnMotion()
    {
        QFETCH(int, coat);
        for (int hz : {30, 60, 144, 240}) {
            Cat cat;
            const QPointF start(200, 200);
            const Settings settings{.coat = coat, .size = 100};
            const auto frame = [&](int tick, QPointF offset) {
                return cat.step(qRound(tick * 1000. / hz), start + offset, {0, 0, 900, 600}, settings).pose;
            };
            frame(0, {});
            cat.button(Qt::LeftButton, true, start, 0);
            // Both drags cover one radius, the second in half the time.
            for (int i = 1; i <= hz; ++i) {
                auto p = frame(i, {14. * i / hz, 0});
                if (i == hz)
                    QVERIFY(std::abs(p.yarnAngle - 1.) < 1e-6);
            }
            for (int i = 1; i <= hz / 2; ++i) {
                const auto p = frame(hz + i, {14. + 28. * i / hz, 0});
                QVERIFY(std::abs(p.yarnAngle - (1. + 2. * i / hz)) < 1e-6);
            }
            Pose paused;
            for (int i = hz * 3 / 2 + 1; i <= hz * 3; ++i)
                paused = frame(i, {28, 0});
            QCOMPARE(paused.yarn, 1.);
            QCOMPARE(paused.gait, 0.);
            QVERIFY(std::abs(paused.yarnAngle - 2.) < 1e-6);
            QVERIFY(std::abs(frame(hz * 3 + 1, {14, 0}).yarnAngle - 1.) < 1e-6);
            QVERIFY(std::abs(frame(hz * 3 + 2, {14, -14}).yarnAngle) < 1e-6);
            cat.button(Qt::LeftButton, false, start, 3100);
            QVERIFY(std::abs(frame(hz * 4, {90, 0}).yarnAngle) < 1e-6);
        }
    }

    void yarnArtwork()
    {
        // In profile the back paws occupy the lower left, clear of the tail
        // and ball. Check the actual silhouette at opposite stride phases.
        const double side = std::numbers::pi / 2;
        Pose p{.gait = 1, .heading = side, .headHeading = side, .tailHeading = side, .yarn = 1};
        const auto paws = QRect(5, 72, 38, 17);
        for (auto coat : {Midnight, RedFox}) {
            p.phase = 0;
            const auto first = drawCat(p, coat, 100).copy(paws);
            p.phase = std::numbers::pi;
            QVERIFY(first != drawCat(p, coat, 100).copy(paws));
        }
        p.gait = 0;
        for (int coat = 0; coat < CoatCount; ++coat) {
            const QRect ball = usesMidnightRig(coat) ? QRect(73, 62, 12, 12) : QRect(15, 72, 12, 12);
            p.time = p.yarnAngle = 0;
            const auto still = drawCat(p, coat, 100).copy(ball);
            p.time = .42;
            QCOMPARE(drawCat(p, coat, 100).copy(ball), still);
            p.yarnAngle = .8;
            QVERIFY(drawCat(p, coat, 100).copy(ball) != still);
        }
    }

    void yarnGrip()
    {
        // Sample the rendered paws, including the layers where they cross
        // the yarn. The ball must still be visible between them.
        for (auto coat : {Midnight, RedFox}) {
            for (int direction : {-1, 0, 1}) {
                const double yaw = direction * std::numbers::pi / 2;
                Pose p{.gait = 1, .heading = yaw, .headHeading = yaw, .tailHeading = yaw, .yarn = 1};
                // At 100 px with 8 px of room on each side, the ball
                // projects below the face or 34 px to either side.
                const QPoint ball(58 + direction * 34, direction ? 67 : 82);
                for (int i = 0; i < 16; ++i) {
                    p.phase = i * std::numbers::pi / 8;
                    p.tail = std::cos(p.phase);
                    p.yarnAngle = 2 * p.phase;
                    const Frame frame{{0, 0, 100, 100}, p, 0, {8, 0, 8, 0}};
                    const auto image = frame.render(coat, 1);
                    const auto pawAt = [&](int dx, int dy) {
                        int fur = 0;
                        for (int y = dy - 2; y <= dy + 2; ++y) {
                            for (int x = dx - 2; x <= dx + 2; ++x) {
                                const auto pixel = image.pixel(ball + QPoint(x, y));
                                if (qAlpha(pixel) > 125 && qRed(pixel) < 105 && qGreen(pixel) < 75)
                                    ++fur;
                            }
                        }
                        return fur >= 10;
                    };
                    if (direction) {
                        QVERIFY(pawAt(-direction * 8, -7)); // In front of the yarn
                        QVERIFY(pawAt(-direction * 5, -16)); // Over the top
                    } else {
                        QVERIFY(pawAt(-9, -7));
                        QVERIFY(pawAt(9, -7));
                    }
                    const auto center = image.pixel(ball);
                    QVERIFY(qRed(center) > 150 && qGreen(center) > 100 && qBlue(center) < 130);
                }
            }
        }
    }

    void shake()
    {
        for (int amplitude : {3, 18, 65}) {
            Cat cat;
            auto sample = [&](int t, int dx) { return cat.step(t, {350. + dx, 200}, {0, 0, 800, 600}, {}); };
            sample(0, 0);
            for (int i = 1; i <= 5; i++)
                sample(i * 80, i % 2 ? amplitude : -amplitude);
            const auto spin = sample(620, 0);
            const auto down = sample(1310, 0);
            QCOMPARE(spin.pose.purr > .5, amplitude == 18);
            QCOMPARE(spin.pose.roll > 0, amplitude == 65);
            QCOMPARE(down.pose.fall > .8, amplitude == 65);
        }
    }

    void settlesAtCorners()
    {
        const QRectF screen(0, 0, 900, 700);
        for (auto point : {QPointF(0, 0), QPointF(899, 0), QPointF(899, 699), QPointF(0, 699)}) {
            Cat cat;
            for (int t = 0; t < 10000; t += 32)
                cat.step(t, point, screen, {});
            const auto frame = cat.step(10000, point, screen, {});
            QVERIFY(frame.delayMs > 0);
            QVERIFY(screen.contains(frame.rect));
            QVERIFY(!frame.rect.contains(point));
        }
    }

    void artwork()
    {
        for (int coat = 0; coat < CoatCount; ++coat) {
            auto awake = drawCat({}, coat, 112);
            QVERIFY(!awake.isNull());
            QCOMPARE(qAlpha(awake.pixel(0, 0)), 0);
            QVERIFY(qAlpha(awake.pixel(50, 50)) > 250);
            QVERIFY(awake != drawCat({.sleep = 1}, coat, 112));
            QVERIFY(awake != drawCat({.left = 1}, coat, 112));
            QVERIFY(awake != drawCat({.right = 1}, coat, 112));
        }
    }

    void runningClicksFit()
    {
        for (double phase = 0; phase < 6.29; phase += 0.4) {
            for (double tilt : {-1., 1.}) {
                Pose pose{.phase = phase,
                    .gait = 1,
                    .tail = tilt,
                    .breath = -1,
                    .left = double(tilt < 0),
                    .right = double(tilt > 0)};
                const auto image = drawCat(pose, Calico, 112);
                for (int i = 0; i < 112; ++i) {
                    QVERIFY(qAlpha(image.pixel(i, 0)) < 64);
                    QVERIFY(qAlpha(image.pixel(i, 111)) < 64);
                    QVERIFY(qAlpha(image.pixel(0, i)) < 64);
                    QVERIFY(qAlpha(image.pixel(111, i)) < 64);
                }
            }
        }
    }

    void midnight()
    {
        auto goldPixels = [](double angle) {
            Pose p{.heading = angle, .headHeading = angle, .tailHeading = angle};
            const QImage image = drawCat(p, Midnight, 112);
            int total = 0;
            for (int y = 0; y < image.height(); ++y)
                for (int x = 0; x < image.width(); ++x) {
                    const auto pixel = image.pixel(x, y);
                    if (qRed(pixel) - qBlue(pixel) > 85)
                        ++total;
                }
            return total;
        };
        const auto front = goldPixels(0);
        const auto profile = goldPixels(std::numbers::pi / 2);
        QVERIFY(front > profile && profile > 0);
        QCOMPARE(goldPixels(std::numbers::pi), 0);
    }

    void foxArtwork()
    {
        const double right = std::numbers::pi / 2;
        Pose p{.heading = right, .headHeading = right, .tailHeading = right};
        const auto profile = drawCat(p, RedFox, 112);
        QVERIFY(profile != drawCat(p, Midnight, 112));
        const QRect brush(0, 10, 35, 54);
        int cream = 0, red = 0;
        for (int y = brush.top(); y <= brush.bottom(); ++y) {
            for (int x = brush.left(); x <= brush.right(); ++x) {
                const auto color = profile.pixelColor(x, y);
                if (color.alpha() < 250)
                    continue;
                if (color.red() > 245 && color.green() > 220 && color.blue() < 225)
                    ++cream;
                if (color.red() > 185 && color.green() < 135 && color.blue() < 80)
                    ++red;
            }
        }
        QVERIFY(cream > 20);
        QVERIFY(red > 80);
        p.tail = 1;
        QVERIFY(drawCat(p, RedFox, 112).copy(brush) != profile.copy(brush));
    }

    void foxMuzzle()
    {
        // The underside should taper continuously from the jaw to the nose,
        // even with the mouth open. Allow one pixel of antialiasing.
        for (int side : {-1, 1}) {
            const double yaw = side * std::numbers::pi / 2;
            for (double yip : {0., 1.}) {
                Pose p{.heading = yaw, .headHeading = yaw, .tailHeading = yaw, .meow = yip};
                const auto image = drawCat(p, RedFox, 500);
                int bottom = image.height();
                for (int i = image.width() * 4 / 5; i < image.width(); ++i) {
                    const int x = side > 0 ? i : image.width() - 1 - i;
                    int y = image.height() - 1;
                    while (y >= 0 && qAlpha(image.pixel(x, y)) < 128)
                        --y;
                    QVERIFY(y <= bottom + 1);
                    bottom = std::min(bottom, y);
                }
            }
        }
    }

    void foxEarPerspective()
    {
        // On rear diagonals the only dark fur in the top third is the ears.
        // The larger share should be on the side the fox is turning towards.
        for (int angle : {122, 135, 150, -122, -135, -150}) {
            const double yaw = angle * std::numbers::pi / 180;
            Pose p{.gait = 1, .heading = yaw, .headHeading = yaw, .tailHeading = yaw};
            for (int i = 0; i < 4; ++i) {
                p.phase = i * std::numbers::pi / 2;
                const auto image = drawCat(p, RedFox, 160);
                QList<int> columns;
                for (int y = 0; y < image.height() / 3; ++y) {
                    for (int x = 0; x < image.width(); ++x) {
                        const auto pixel = image.pixel(x, y);
                        if (qAlpha(pixel) > 225 && qRed(pixel) < 100)
                            columns.append(x);
                    }
                }
                QVERIFY(!columns.isEmpty());
                const auto [left, right] = std::ranges::minmax(columns);
                const auto near = std::ranges::count_if(columns, [&](int x) {
                    return angle > 0 ? 2 * x > left + right : 2 * x < left + right;
                });
                QVERIFY(near * 2 > columns.size());
            }
        }
    }

    void foxHindLegs()
    {
        // Looking diagonally away, the far sock must stay hidden behind
        // the orange flank throughout the stride. Mirror the sample area.
        for (int angle : {122, 135, -122, -135}) {
            const double yaw = angle * std::numbers::pi / 180;
            Pose p{.gait = 1, .heading = yaw, .headHeading = yaw, .tailHeading = yaw};
            const QRect flank(angle > 0 ? 35 : 52, 58, 13, 10);
            for (int i = 0; i < 32; ++i) {
                p.phase = i * std::numbers::pi / 16;
                const auto image = drawCat(p, RedFox, 100);
                for (int y = flank.top(); y <= flank.bottom(); ++y)
                    for (int x = flank.left(); x <= flank.right(); ++x)
                        QVERIFY(qRed(image.pixel(x, y)) > 140);
            }
        }
    }

    void combinedGesturesFit()
    {
        // Drag during a roll, then land a two-paw tap. The ball and tap
        // marks stay on the ground even while the body rotates or shifts.
        for (auto coat : {Midnight, RedFox}) {
            for (int size : {32, 72, 112}) {
                Cat cat;
                const Settings settings{.coat = coat, .size = size};
                for (int i = 0; i < 80; ++i) {
                    const int t = i * 16;
                    const QPointF pointer(300.25 + std::min(i, 35) * 4, 240.6 + std::min(i, 35) * 2);
                    if (i == 1)
                        cat.scroll(120, t);
                    if (i == 3 || i == 36)
                        cat.button(Qt::LeftButton, i == 3, pointer, t);
                    if (i == 51)
                        cat.play(Trick::Both, t);
                    const auto f = cat.step(t, pointer, {0, 0, 800, 600}, settings);
                    const auto image = f.render(coat, i % 2 ? 1.25 : 1.);
                    for (int x = 0; x < image.width(); ++x) {
                        QVERIFY(qAlpha(image.pixel(x, 0)) < 64);
                        QVERIFY(qAlpha(image.pixel(x, image.height() - 1)) < 64);
                    }
                    for (int y = 0; y < image.height(); ++y) {
                        QVERIFY(qAlpha(image.pixel(0, y)) < 64);
                        QVERIFY(qAlpha(image.pixel(image.width() - 1, y)) < 64);
                    }
                }
            }
        }
    }

    void turnsFit_data()
    {
        QTest::addColumn<int>("coat");
        QTest::newRow("midnight") << int(Midnight);
        QTest::newRow("fox") << int(RedFox);
    }

    void turnsFit()
    {
        QFETCH(int, coat);
        for (int i = 0; i < 32; ++i) {
            const double yaw = i * std::numbers::pi / 16;
            for (int action = 0; action < 4; ++action) {
                Pose p{.phase = 5 * yaw, .gait = 1, .run = double(action == 1),
                    .tail = std::cos(yaw * 3), .heading = yaw, .headHeading = yaw, .tailHeading = yaw};
                if (action == 2)
                    p.yarn = 1;
                if (action == 3) {
                    p.roll = i * 360. / 32;
                    p.tuck = std::min(1., std::min(i, 32 - i) / 5.);
                }
                const auto image = drawCat(p, coat, 112);
                for (int j = 0; j < 112; ++j) {
                    QVERIFY(qAlpha(image.pixel(j, 0)) < 64);
                    QVERIFY(qAlpha(image.pixel(j, 111)) < 64);
                    QVERIFY(qAlpha(image.pixel(0, j)) < 64);
                    QVERIFY(qAlpha(image.pixel(111, j)) < 64);
                }
            }
        }
    }

    void sceneItem()
    {
        KWin::Item parent;
        Overlay item(&parent);
        item.hide();
        QVERIFY(!item.isVisible());
        const QRectF screen(0, 0, 1920, 1080);
        item.advance(1, {200, 300}, screen, 1.25, {});
        QVERIFY(item.isVisible());
        QCOMPARE(item.size(), QSizeF(72, 72));
        QCOMPARE(item.image().size(), QSize(90, 90));
        const auto old = item.image();
        item.cat.button(Qt::LeftButton, true, {200, 300}, 5);
        item.advance(130, {200, 300}, screen, 1.25, {});
        QVERIFY(old != item.image());
        item.hide();
        QVERIFY(!item.isVisible());
        item.advance(200, {-300, 10}, {-1920, 0, 1920, 1080}, 2, {});
        QVERIFY(item.position().x() < 0);
        QCOMPARE(item.image().size(), QSize(144, 144));
        for (int i = 1; i < 30; ++i)
            item.advance(200 + i * 16, {-300. - i * 10, 10}, {-1920, 0, 1920, 1080}, 1.25, {});
        QVERIFY(item.size().width() > 90);
        QCOMPARE(item.size().height(), 72.);
        QCOMPARE(item.image().size(), QSize(qCeil(item.size().width() * 1.25), 90));
    }

    void effectPlugin()
    {
        auto meta = KPluginMetaData::findPluginById("kwin/effects/plugins", "pipcat");
        QVERIFY(meta.isValid());
        QCOMPARE(meta.name(), "Pip the Cat");
        QPluginLoader loader(meta.fileName());
        QCOMPARE(loader.metaData().value("IID").toString(), EffectPluginFactory_iid);
        auto factory = qobject_cast<KWin::EffectPluginFactory *>(loader.instance());
        QVERIFY2(factory, qPrintable(loader.errorString()));
        QVERIFY(factory->isSupported());
    }

    void settingsPlugin()
    {
        auto meta = KPluginMetaData::findPluginById(
            "kwin/effects/configs", "kwin_pipcat_config", KPluginMetaData::AllowEmptyMetaData);
        QVERIFY(meta.isValid());
        QWidget parent;
        auto instance = KPluginFactory::instantiatePlugin<KCModule>(meta, &parent);
        QVERIFY2(instance, qPrintable(instance.errorString));
        auto module = instance.plugin;
        module->defaults();
        module->save();
        auto widget = module->widget();
        auto coat = widget->findChild<QComboBox *>("coat");
        auto size = widget->findChild<QSlider *>();
        QVERIFY(coat && size);
        QCOMPARE(coat->count(), int(CoatCount));
        QCOMPARE(coat->currentIndex(), int(Midnight));
        coat->setCurrentIndex(Lilac);
        size->setValue(84);
        QVERIFY(module->needsSave());
        module->save();
        QVERIFY(!module->needsSave());
        QCOMPARE(Settings::read().coat, int(Lilac));
        QCOMPARE(Settings::read().size, 84);
        coat->setCurrentIndex(RedFox);
        QVERIFY(module->needsSave());
        module->save();
        QCOMPARE(Settings::read().coat, int(RedFox));
        module->load();
        QCOMPARE(coat->currentIndex(), int(RedFox));
        module->defaults();
        QCOMPARE(coat->currentIndex(), int(Midnight));
        QCOMPARE(size->value(), 72);
        module->save();
        QCOMPARE(Settings::read(), Settings{});
    }

    void preview()
    {
        Panel panel;
        panel.resize(460, 412);
        panel.show();
        QVERIFY(QTest::qWaitForWindowExposed(&panel));
        auto play = panel.childAt(10, 10);
        QVERIFY(play);
        QTest::mouseMove(play, {20, 35});
        QTest::mouseClick(play, Qt::LeftButton, {}, {20, 35});
        QTest::qWait(140);
        QVERIFY(!panel.grab().isNull());
        auto actions = panel.findChild<QComboBox *>();
        QVERIFY(actions && actions->count() == 12);
        auto coat = panel.findChild<QComboBox *>("coat");
        QVERIFY(coat);
        coat->setCurrentIndex(RedFox);
        QCOMPARE(panel.settings().coat, int(RedFox));
        QCOMPARE(actions->itemText(int(Demo::Purr)), QStringLiteral("Hearts"));
        QCOMPARE(actions->itemText(int(Demo::Meow)), QStringLiteral("Yip"));
        for (int i = 0; i < actions->count(); ++i) {
            actions->setCurrentIndex(i);
            QVERIFY(!panel.grab().isNull());
        }
        coat->setCurrentIndex(Midnight);
        QCOMPARE(actions->itemText(int(Demo::Purr)), QStringLiteral("Purr"));
        QCOMPARE(actions->itemText(int(Demo::Meow)), QStringLiteral("Meow"));
    }
};
int main(int argc, char **argv)
{
    QTemporaryDir tmp;
    if (!tmp.isValid())
        return 1;
    qputenv("XDG_CONFIG_HOME", tmp.path().toUtf8());
    qputenv("DBUS_SESSION_BUS_ADDRESS", "disabled:");
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    QCoreApplication::addLibraryPath(QCoreApplication::applicationDirPath());
    PipTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "tests.moc"
