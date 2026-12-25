#include "fox.h"
#include <QTransform>
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace Pip::Fox
{
namespace
{
using Point = QPointF;

Point mix(Point from, Point to, double weight)
{
    return from + (to - from) * weight;
}

QColor blend(QColor a, QColor b, double weight)
{
    return QColor::fromRgbF(std::lerp(a.redF(), b.redF(), weight), std::lerp(a.greenF(), b.greenF(), weight),
        std::lerp(a.blueF(), b.blueF(), weight));
}
} // namespace

QBrush leg(Point root, Point foot, bool near)
{
    // Attach the socks to each paw so they follow the leg even when it's raised.
    QLinearGradient fur(root, foot);
    fur.setColorAt(.16, near ? coat : QColor("#bd421d"));
    fur.setColorAt(.55, near ? QColor("#db491e") : QColor("#a53524"));
    fur.setColorAt(.62, near ? QColor("#552535") : QColor("#351e2b"));
    fur.setColorAt(1, near ? dark : QColor("#291c2c"));
    return fur;
}

void head(FurParts &parts, const Pose &p, const QTransform &transform, double face, double run)
{
    const double x = std::sin(face), z = std::cos(face);
    const double front = std::clamp((z + .46) / .46, 0., 1.);
    const double profile = x * x;
    const auto add = [&](const QPainterPath &path, QColor color) {
        parts.push_back({transform.map(path), color});
    };

    // Paint the far ear first. As the muzzle turns away, centre the ears
    // over the crown so the head doesn't hide the larger, nearer ear.
    const double far = std::copysign(1., x);
    for (double side : {far, -far}) {
        const double depth = -side * x;
        const double scale = 1 + .14 * depth;
        const double flick = std::pow(std::max(0., std::sin(p.time * 2.3 + side * .14)), 26);
        const double base = 10.2 * side * z - 6.4 * front * x;
        const double height = 29 + 2.5 * z - 4 * run - 5 * p.tuck - 3 * p.lie - 3 * flick + 2.5 * depth;
        const double tip = base + (6 + 2 * flick) * side * z - (3 + 5 * run) * x;
        QPainterPath ear({base - 9 * scale, -6});
        ear.cubicTo(base - 10 * scale, -14, tip - 3 * scale, -height, tip, -height);
        ear.cubicTo(tip + 3 * scale, -height, base + 10 * scale, -14, base + 9 * scale, -6);
        ear.closeSubpath();
        add(ear, dark);

        QPainterPath inner({base - 6 * scale, -8});
        inner.quadTo(tip - 2 * scale, -height + 5, tip, -height + 5);
        inner.quadTo(tip + 2 * scale, -height + 5, base + 6 * scale, -8);
        inner.closeSubpath();
        add(inner, blend(dark, QColor("#ffac80"), std::clamp(z * .8 + .35, 0., 1.)));
    }

    // Broad cheek tufts narrow into a projecting muzzle. As the head turns,
    // the nose travels farther than the eyes and disappears around the side.
    const double width = 21.5 - 4.5 * profile;
    const double nose = x * (14 + 11 * front);
    const double chin = (9 - 2 * profile) * front;
    QPainterPath mask({0, -17});
    for (double side : {1., -1.}) {
        const double w = width * side;
        QPainterPath half({0, -17});
        half.cubicTo(.72 * w, -17, .82 * w, -7, w, -1);
        half.lineTo(.89 * w, -1.5);
        half.quadTo(.98 * w, 2, 1.07 * w, 3.2);
        half.quadTo(.88 * w, 10, 0, 15.5);
        mask.connectPath(side > 0 ? half : half.toReversed());
    }
    mask.closeSubpath();
    add(mask, QColor("#ff792d"));

    if (front > 0) {
        QPainterPath bridge({nose * .46, -10});
        bridge.quadTo(nose * .74, chin - 2, nose, chin);
        bridge.lineTo(nose * .52, chin + 5);
        bridge.lineTo(0, 0);
        bridge.closeSubpath();
        add(bridge, QColor("#ff792d"));
        const auto cheek = blend(QColor("#ff792d"), cream, front);
        // Foreshorten the cheek on the far side of the muzzle.
        const auto corner = [&](double side) {
            return mix({width * 1.07 * side, 3.2}, {nose, chin},
                std::clamp((x * side - .55) / .35, 0., 1.));
        };
        const Point left = corner(-1), right = corner(1), center(nose, chin);
        QPainterPath muzzle(left);
        muzzle.quadTo(mix(left, center, .3) - Point(0, .28 * (nose - left.x())), center);
        muzzle.quadTo(mix(right, center, .3) - Point(0, .28 * (right.x() - nose)), right);
        // The cheek itself meets the nose. Flatten the tangent at the jaw
        // in profile so the two curves form one smooth lower edge.
        const double turn = std::clamp((std::abs(x) - .35) / .55, 0., 1.);
        const Point jaw(nose * (.63 - .28 * turn), chin + 7);
        const double controlY = std::lerp(11., jaw.y(), turn);
        muzzle.quadTo({right.x() * .87, controlY}, jaw);
        muzzle.quadTo({left.x() * .87, controlY}, left);
        add(muzzle, cheek);
        QPainterPath button;
        button.addEllipse(Point(nose, chin), 3.35 * front, 2.45 * front);
        add(button, dark);
        if (p.meow > 0) {
            QPainterPath mouth;
            mouth.addEllipse(Point(nose * .52, chin + 3.7), 2 * front, 2.3 * p.meow * front);
            add(mouth, dark);
        }
    }
}

void tail(FurParts &parts, const Pose &p, Point hip, double yaw, double trail, double run, double rest)
{
    const double x = -std::sin(trail), z = std::cos(trail);
    const double wag = p.tail * 4 + p.gait * std::sin(p.phase - 1.) * 3;
    const double reach = (33 + 7 * run) * x + (36 - 29 * std::abs(x)) * z + 6 * std::sin(yaw - trail);
    const Point base = hip + Point(-6 * std::sin(yaw), -3 * std::cos(yaw));
    const double wave = 6 * std::sin(p.phase - .8);
    Point end = base + Point(reach + wag, std::lerp(-32. - 6 * z + wag, -13 - 10 * z + wave, run));
    Point control = base + Point(reach * (.65 + .22 * z * z), std::lerp(2 - 7 * z, -5 - 8 * z, run));

    // Lay the brush beside the seated fox and tuck it under the chin to sleep.
    const double flank = std::clamp(2 * x + .85, -1., 1.);
    end = mix(end, {50 + 45 * flank, 70 + wag}, rest);
    control = mix(control, {50 + 30 * flank, 84}, rest);
    const double curl = 1 - 2 * p.side;
    end = mix(end, {50 - 24 * curl, 74}, p.lie);
    control = mix(control, {50 + 27 * curl, 90}, p.lie);
    end = mix(end, {32, 68}, p.tuck * p.tuck);
    control = mix(control, {73, 84}, p.tuck);
    end = mix(end, {98, 50 + wag}, p.fall * p.fall);
    control = mix(control, {88, 75}, p.fall);

    // Offset a curved centre line along its normal. The cream tip shares the
    // same edges as the red fur so the markings stay in place during a wag.
    constexpr int steps = 20;
    std::array<Point, steps + 1> left, right;
    for (int i = 0; i <= steps; ++i) {
        const double u = double(i) / steps;
        const auto a = mix(base, control, u), b = mix(control, end, u);
        const Point c = mix(a, b, u), d = b - a;
        const double width = (5 + 9 * std::sin(std::numbers::pi * u)) * (1 - u * u);
        const auto n = Point(-d.y(), d.x()) * (width / std::max(6., std::hypot(d.x(), d.y())));
        left[i] = c + n;
        right[i] = c - n;
    }
    auto brush = [&](int start) {
        QPainterPath path(left[start]);
        path.setFillRule(Qt::WindingFill);
        for (int i = start + 1; i <= steps; ++i)
            path.lineTo(left[i]);
        for (int i = steps - 1; i >= start; --i)
            path.lineTo(right[i]);
        if (start > 0) {
            path.lineTo(mix(right[start - 2], left[start - 2], .32));
            path.lineTo(mix(right[start + 1], left[start + 1], .57));
            path.lineTo(mix(right[start - 1], left[start - 1], .79));
        }
        path.closeSubpath();
        return path;
    };
    QLinearGradient fur(base, end);
    fur.setColorAt(0, QColor("#bf3e21"));
    fur.setColorAt(.55, QColor("#f46422"));
    parts.push_back({brush(0), fur});
    parts.push_back({brush(13), cream});
}
} // namespace Pip::Fox
