#include "playground.h"
#include <QPainterPath>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace Pip
{
void drawMeadow(QPainter &p, const QRectF &bounds)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath clip;
    clip.addRoundedRect(bounds, 14, 14);
    p.setClipPath(clip);
    const auto w = bounds.width(), h = bounds.height();
    QLinearGradient dusk(0, 0, 0, h);
    dusk.setColorAt(0, QColor("#5e64aa"));
    dusk.setColorAt(.62, QColor("#edabc8"));
    dusk.setColorAt(1, QColor("#ffdda6"));
    p.fillRect(bounds, dusk);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#ffebb0"));
    QPainterPath moon, shadow;
    moon.addEllipse(QPointF(w * .85, h * .25), 18, 18);
    shadow.addEllipse(QPointF(w * .85 + 9, h * .25 - 6), 17, 17);
    p.drawPath(moon.subtracted(shadow));
    for (int i = 1; i < 38; ++i) {
        const double x = w * ((i * 73) % 97) / 97.;
        const double y = h * ((i * 31) % 73) / 110.;
        if (i % 7 == 0) {
            p.drawPolygon(QPolygonF{{x, y - 5}, {x + 1, y - 1}, {x + 4, y}, {x + 1, y + 1}, {x, y + 5},
                {x - 1, y + 1}, {x - 4, y}, {x - 1, y - 1}});
        } else {
            p.drawEllipse(QPointF(x, y), 1.1, 1.1);
        }
    }
    for (int i = 0; i < 2; ++i) {
        QPainterPath hill({0, h * (.76 + i * .2)});
        hill.cubicTo(.35 * w, h * (.52 + i * .54), .58 * w, h * (1.17 - i * .52), w, h * (.67 + i * .2));
        hill.lineTo(w, h);
        hill.lineTo(0, h);
        hill.closeSubpath();
        p.fillPath(hill, QColor(i == 0 ? "#866fa7" : "#4a477d"));
    }
    p.restore();
}
Frame Example::frame(Demo action, qint64 now, QRectF bounds, Settings options)
{
    const int duration = action == Demo::Rest ? 6000 : action == Demo::Yarn ? 4400 : 2800;
    const qint64 local = now % duration;
    if (local < last)
        last = -1;
    auto at = [&](int t) { return last < t && local >= t; };
    const double seconds = local / 1000.;
    const double angle = seconds * 2 * std::numbers::pi / 2.8;
    pointer = bounds.center() + QPointF(-22 - options.size * .5, -options.size * .27);
    const double span = std::min(pointer.x() - 20, 164.);
    switch (action) {
    case Demo::Run:
        pointer += QPointF(span * std::tanh(2.6 * std::sin(angle * 2)), 18 * std::sin(angle * 3));
        break;
    case Demo::Walk:
        pointer += QPointF(-std::min(span, 62.) * std::sin(angle), -36 * std::cos(angle));
        break;
    case Demo::Paws:
        if (at(230))
            cat.button(Qt::LeftButton, true, pointer, now);
        if (at(340))
            cat.button(Qt::LeftButton, false, pointer, now);
        if (at(940))
            cat.button(Qt::RightButton, true, pointer, now);
        if (at(1700))
            cat.play(Trick::Both, now);
        break;
    case Demo::Purr:
    case Demo::Yarn:
        if (action == Demo::Yarn) {
            // Push slowly, hold still, then cover the same distance quickly.
            const double out = std::clamp((local - 200) / 1900., 0., 1.);
            const double back = std::clamp((local - 2650) / 750., 0., 1.);
            pointer.rx() -= std::min(span, 104.) * std::cos(std::numbers::pi * (out - back));
        }
        if (at(200))
            cat.button(Qt::LeftButton, true, pointer, now);
        if (at(action == Demo::Yarn ? 3900 : 2240))
            cat.button(Qt::LeftButton, false, pointer, now);
        break;
    case Demo::Rest:
        options.napAfter = 3;
        if (at(4750))
            cat.play(Trick::None, now);
        break;
    case Demo::Roll:
    case Demo::Tumble:
    case Demo::Stretch:
    case Demo::Meow:
        if (at(410)) {
            const Trick trick = action == Demo::Roll ? Trick::Roll
                : action == Demo::Tumble             ? Trick::Tumble
                : action == Demo::Stretch            ? Trick::Stretch
                                                     : Trick::Meow;
            cat.play(trick, now);
        }
        break;
    default:
        break;
    }
    last = local;
    return cat.step(now, pointer, bounds, options, action == Demo::Busy && local < 2200);
}
} // namespace Pip
