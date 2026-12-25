#include "cat.h"
#include "fox.h"
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace Pip
{
namespace
{
constexpr double pi = std::numbers::pi;
const QColor ink("#050506"), gold("#ffca4b"), rim("#fffcf6");
using Point = QPointF;

Point mix(Point a, Point b, double amount)
{
    return a + (b - a) * amount;
}

Point project(double angle)
{
    return { std::sin(angle), .45 * std::cos(angle) };
}

QPen pen(QColor color, double width)
{
    return QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
}

// A rounded, tapered limb with an optional bend at the elbow or hock.
QPainterPath limb(Point a, Point b, double start, double end, Point bend = { })
{
    const auto d = b - a;
    const auto length = std::hypot(d.x(), d.y());
    QPainterPath path;
    if (length < std::abs(start - end) + .1) {
        path.addEllipse(a, start, start);
        return path;
    }
    const Point tangent = d / length, normal(-tangent.y(), tangent.x());
    const Point control = (a + b) * .5 + bend;
    const Point mid = normal * ((start + end) * .5);
    path.moveTo(a + normal * start);
    path.quadTo(control + mid, b + normal * end);
    path.cubicTo(b + (normal + 1.33 * tangent) * end, b - (normal - 1.33 * tangent) * end, b - normal * end);
    path.quadTo(control - mid, a - normal * start);
    path.cubicTo(
        a - (normal + 1.33 * tangent) * start, a + (normal - 1.33 * tangent) * start, a + normal * start);
    return path;
}

// Project the spine and four feet onto the desktop. Walking alternates
// diagonal pairs. A gallop brings the hind feet under the chest between leaps.
struct Skeleton {
    double yaw, face, trail, run, stride, flight, rest, tap, hit, tilt;
    Point along, across, hip, chest, head, ball;
    struct Leg {
        Point root, foot, bend;
        double depth;
        bool front;
    };
    std::array<Leg, 4> legs;

    explicit Skeleton(const Pose &p)
    {
        const double spin = p.tuck > 0 ? 0 : p.roll * pi / 180;
        tap = std::max(p.left, p.right);
        hit = std::max(p.leftImpact, p.rightImpact);
        // Keep the hind paws trotting while the front paws push the ball.
        // Only a free run should stretch the whole body into a leap.
        const double walk = p.gait * (1 - std::max(p.fall, p.tuck));
        run = p.run * (1 - std::max({ p.fall, p.tuck, p.yarn }));
        stride = std::cos(p.phase);
        flight = run * (.5 + .5 * stride);
        rest = p.sit * (1 - std::max({ walk, tap, hit, p.tuck, p.fall, p.yarn }));
        const double nod = p.breath * .85 + 2.8 * hit - 3.2 * tap + 1.6 * p.loading;
        const double hop = walk * (1 - run) * (1 - std::cos(2 * p.phase)) * 1.4 + 8.5 * flight;
        const double nuzzle = p.purr * (.52 * std::sin(p.time * 6));
        yaw = p.heading + spin + nuzzle;
        face = p.headHeading + spin + nuzzle;
        trail = p.tailHeading + spin + nuzzle;
        along = project(yaw);
        across = project(yaw + pi / 2);
        // The yarn leads the front paws. Leave space behind it for the body.
        const Point center =
            Point(50 + .9 * p.purr * std::sin(p.time * 77), 57 - hop) - along * (10 * p.yarn);
        const double spine = 12.5 + 8.5 * flight - 3 * run - 2 * rest + 3 * p.lie;
        hip = center - spine * along
            + Point(0, 11 * rest + 1.3 * walk * std::sin(p.phase) - 6 * p.stretch + p.lie);
        chest = center + (spine - 4 * p.yarn) * along + Point(0, nod - 3 * rest + 13 * p.lie + 7 * p.stretch);
        head = center + (spine + 3 - 6 * p.yarn) * along + project(face) * 4
            + Point(0, -21 + nod + 6 * run - 3 * rest + 25 * p.lie + 13 * p.stretch + 4 * p.yarn);
        ball = Point(50, 68) + along * 32;
        tilt = 4 * walk * std::sin(p.phase) + 5 * (p.right - p.left) + 7 * p.lie * std::sin(face)
            + 4 * p.purr * std::sin(p.time * 6);
        for (int i = 0; i < 4; ++i) {
            const bool front = i < 2;
            const double side = i % 2 ? 1 : -1;
            const double end = front ? 1 : -1;
            const double beat = p.phase + (side < 0 ? pi : 0) + (front ? 0 : pi * .85);
            const double gallop = p.phase + side * .28 + (front ? 0 : .35);
            const double swing =
                std::lerp(11 * std::cos(beat) * walk, end * (4 + 17 * std::cos(gallop)), run);
            // A planted foot travels backwards relative to the spine. Lift it
            // on the forward swing, with opposite beats at each end of a leap.
            const double lift = std::lerp(10 * walk * std::max(0., -std::sin(beat)),
                6 + 2.8 * (1 + std::cos(gallop)) - end * 7 * std::sin(gallop), run);
            const Point offset = across * (side * (front ? 8.3 : 8.8));
            Point root = (front ? chest : hip) + offset;
            Point foot = Point(50, 76 - lift) + offset + along * (end * spine + swing);
            Point bend = along * (-end * (4 + .44 * lift) * (1 - flight));
            foot = mix(foot, Point(50, 76) + offset + along * (front ? 12 : -3), rest);
            foot = mix(foot, Point(50, 75) + offset + along * (front ? 24 : -4), p.lie);
            if (front) {
                foot += along * (10 * p.stretch);
                // Raise the paw outwards, then bring it down below the shoulder.
                const double up = side > 0 ? p.left : p.right;
                foot = mix(foot, chest + 29 * side * across + 6 * along + Point(0, -14), up);
                foot = mix(foot, ball - 9 * along + side * 4 * across - Point(0, 6), p.yarn);
                bend *= 1 - p.yarn;
            } else {
                foot -= 12 * p.yarn * along;
            }
            const double depth = end * std::cos(yaw) - side * .6 * std::sin(yaw);
            legs[i] = { root, foot, bend, depth, front };
        }
        // Pull the four legs and muzzle in before rolling. The shadow stays on
        // the ground. A hard shake has a separate, belly-up landing.
        for (int i = 0; i < 4; ++i) {
            auto &leg = legs[i];
            const Point tucked(leg.front ? 42. : 59., 66);
            const double x = leg.front ? 42 : 67;
            const double near = i % 2;
            if (p.fall > .5)
                leg.depth = near ? 1 : -1;
            leg.root = mix(mix(leg.root, tucked, p.tuck), { x, 65 }, p.fall);
            leg.foot = mix(mix(leg.foot, tucked + Point(0, 5), p.tuck),
                { x + (leg.front ? -1 : 1) * (5 - 8 * near), 37 + 24 * near }, p.fall);
            leg.bend *= 1 - std::max(p.tuck, p.fall);
        }
        hip = mix(mix(hip, { 54, 60 }, p.tuck), { 66, 65 }, p.fall);
        chest = mix(mix(chest, { 47, 60 }, p.tuck), { 40, 65 }, p.fall);
        head = mix(mix(head, { 46, 52 }, p.tuck), { 26, 62 }, p.fall);
        face += std::remainder(-.89 - face, 2 * pi) * p.tuck;
        face += std::remainder(.07 - face, 2 * pi) * p.fall;
        tilt += 21 * p.tuck - 121 * p.fall;
    }
};

QPainterPath tail(const Pose &p, const Skeleton &s)
{
    const double sideways = std::sin(s.trail);
    const double depth = std::cos(s.trail);
    const double lag = std::sin(s.yaw - s.trail);
    const double sweep = .58 * p.tail + .42 * std::sin(p.phase - 1.) * p.gait;
    const Point base = s.hip - 7 * s.along;
    const double low = s.run * (.88 + .12 * s.stride);
    Point a = base + Point(-19 * sideways + 8 * depth, -7 - 7 * depth);
    Point b = base + Point(-25 * sideways + 13 * depth + lag * 10 + 5 * sweep, -26 - 10 * depth);
    Point tip =
        base + Point(-17 * sideways + 17 * depth + lag * 14 + 10 * sweep, -45 - 4 * depth + 2 * sweep);
    const Point chase = base + Point(-34 * sideways + depth * 6, -20 * depth - 5 + 8 * sweep);
    a = mix(a, mix(base, chase, .4), low);
    b = mix(b, mix(base, chase, .75) + Point(0, 4 * sweep), low);
    tip = mix(tip, chase, low);
    const double fold = std::max(p.tuck, p.fall);
    const double curl = std::max(s.rest, fold);
    const double side = std::clamp(.92 - 2 * sideways, -1., 1.);
    Point end = mix({ 50 + 41 * side, 76 + 4 * sweep }, { 61, 64 }, p.tuck);
    end = mix(end, { 94, 60 + 2 * sweep }, p.fall);
    a = mix(a, { base.x(), 77 }, curl);
    b = mix(b, { (base.x() + end.x()) * .5, 80 - 12 * fold }, curl);
    tip = mix(tip, end, curl);
    tip.setX(std::clamp(tip.x(), -2., 102.));
    tip.setY(std::max(tip.y(), 5.));
    // Sample a tapered ribbon along a cubic. Its tip can turn independently
    // of the rear legs without exposing any joins.
    QPolygonF edge;
    constexpr int steps = 18;
    edge.resize(2 * (steps + 1));
    for (int i = 0; i <= steps; ++i) {
        double u = double(i) / steps;
        const Point left = mix(mix(base, a, u), mix(a, b, u), u);
        const Point right = mix(mix(a, b, u), mix(b, tip, u), u);
        const Point c = mix(left, right, u), d = right - left;
        const Point n = Point(-d.y(), d.x()) * ((5.5 - 4.1 * u) / std::max(.01, std::hypot(d.x(), d.y())));
        edge[i] = c + n;
        edge[edge.size() - 1 - i] = c - n;
    }
    QPainterPath path;
    std::reverse(edge.begin(), edge.end());
    path.addPolygon(edge);
    path.closeSubpath();
    path.addEllipse(tip, 1.45, 1.45);
    path.setFillRule(Qt::WindingFill);
    return path;
}

QPainterPath headShape(const Pose &p, const Skeleton &s)
{
    const double x = std::sin(s.face), z = std::cos(s.face);
    QPainterPath head;
    head.addEllipse(Point(), 18.5 - 2 * x * x, 16.8);
    for (double side : { -1., 1. }) {
        const double twitch = std::pow(std::max(0., std::sin(p.time * 2.3 + side * .14)), 26);
        const double base = 8.7 * side * z - 4.7 * x;
        const double height = 28 + 4 * z - 3 * s.run - 6 * p.tuck - 2 * p.lie - 3 * twitch + 2.4 * side * x;
        const double tip = base + (3 * side * z - (1 + 6 * s.run) * x) + side * 2 * twitch;
        QPainterPath ear({ base - 8, -3 });
        ear.cubicTo(base - 10, -14, tip - 3.5, -height, tip, -height);
        ear.cubicTo(tip + 3.5, -height, base + 10, -14, base + 8, -3);
        ear.quadTo(base, 0, base - 8, -3);
        head.addPath(ear);
    }
    head.setFillRule(Qt::WindingFill);
    return head;
}

void eyes(QPainter &painter, const Pose &p, const Skeleton &s, bool fox)
{
    const double closed = std::max({ p.blink, p.purr, p.sleep, p.stretch });
    const double happy = std::max(p.purr, p.stretch);
    const double z = std::cos(s.face);
    painter.setBrush(Qt::NoBrush);
    for (double side : { -1., 1. }) {
        const double a = s.face + side * .49;
        const double visibility = std::cos(a);
        if (visibility <= .06)
            continue;
        painter.save();
        painter.setOpacity(std::min(1., (visibility - .06) * 4));
        const double eyeX = fox ? 17.4 * std::sin(a) - 4.5 * std::pow(std::sin(s.face), 3) : 14.8 * std::sin(a);
        painter.translate(eyeX, (fox ? -2.35 : 1.2) + 2.8 * visibility);
        painter.rotate(-12 * std::sin(a));
        const double width = 3.9 * std::min(1., visibility + .14);
        if (p.fall > .36) {
            QPainterPath spiral;
            for (int i = 0; i <= 42; ++i) {
                double angle = .33 * i + p.time * 5, r = .11 * i;
                Point point(r * std::cos(angle), r * std::sin(angle));
                if (i == 0)
                    spiral.moveTo(point);
                else
                    spiral.lineTo(point);
            }
            painter.strokePath(spiral, pen(fox ? Fox::dark : gold, 1.15));
        } else {
            // Close each ring into an arc without popping between drawings.
            QPainterPath eye({ -width, 0 });
            double opening = 5 * (1 - closed), curve = closed * (2.8 - 5.6 * happy);
            eye.cubicTo(-width, curve - opening, width, curve - opening, width, 0);
            eye.cubicTo(width, curve + opening, -width, curve + opening, -width, 0);
            if (fox) {
                painter.fillPath(eye, Fox::dark);
                painter.strokePath(eye, pen(Fox::dark, .8 + 1.2 * closed));
                const double gleam = 1.35 * (1 - closed);
                painter.setBrush(rim);
                painter.setPen(Qt::NoPen);
                painter.drawEllipse(Point(-.28 * width, -gleam), gleam, gleam);
            } else {
                painter.strokePath(eye, pen(gold, 1.4 + .25 * closed));
            }
        }
        painter.restore();
    }
    if (!fox && p.meow > 0 && z > .15) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(gold);
        painter.drawEllipse({ 14 * std::sin(s.face), 10 }, 2.1 * z, 3 * p.meow);
    }
}

void drawYarn(QPainter &painter, Point ball, const Pose &p)
{
    painter.save();
    painter.translate(ball);
    painter.scale(p.yarn, p.yarn);
    const double direction = std::clamp((50 - ball.x()) / 10., -1., 1.);
    QPainterPath thread;
    thread.cubicTo(direction * 15, 20, direction * 13, 8, direction * 21, 14);
    thread.quadTo(direction * 27, 16, direction * 32, 13);
    painter.strokePath(thread, pen(rim, 3.8));
    painter.strokePath(thread, pen(gold, 1.6));
    painter.rotate(p.yarnAngle * 180 / pi);
    painter.setPen(pen(rim, 2.5));
    painter.setBrush(gold);
    painter.drawEllipse(Point(), 14, 14);
    const auto fiber = pen("#be861d", 1.1);
    for (int i = -2; i <= 2; ++i) {
        double x = 3.2 * i;
        double h = std::sqrt(144 - x * x);
        QPainterPath loop({ x, -h });
        loop.quadTo(x + 4, 0, x, h);
        painter.strokePath(loop, fiber);
    }
    for (int i : { -1, 1 }) {
        painter.scale(i, i);
        for (int j = 0; j < 3; ++j) {
            QPainterPath loop({ 2. - 3 * j, 11. - j });
            loop.quadTo(9 - j, 8 - 3 * j, 12 - j, 2 - 3 * j);
            painter.strokePath(loop, pen(gold, 3.9));
            painter.strokePath(loop, fiber);
        }
    }
    painter.restore();
}

void details(QPainter &painter, const Pose &p, const Skeleton &s)
{
    if (p.purr > 0) {
        painter.save();
        painter.setOpacity(p.purr);
        for (int side : { -1, 1 }) {
            for (int i = 0; i < 2; ++i) {
                double x = 50 + side * (31 + i * 3);
                QPainterPath wave({ x, 43 });
                wave.quadTo(x + side * 3, 52, x, 61);
                painter.strokePath(wave, pen(QColor(132, 130, 130, 196), .95));
            }
        }
        QPainterPath heart;
        heart.cubicTo(-7, -6, -7, -10, 0, -7);
        heart.cubicTo(7, -10, 7, -6, 0, 0);
        for (int i = 0; i < 3; ++i) {
            double u = std::fmod(1.6 * p.time + i / 3., 1.);
            painter.save();
            painter.translate(i == 1 ? 24 : 77 + 4 * std::cos(5 * u), 33 - 23 * u);
            double k = std::sin(pi * u);
            painter.scale(k, k);
            painter.strokePath(heart, pen(rim, 1.8));
            painter.fillPath(heart, gold);
            painter.restore();
        }
        painter.restore();
    }
    for (int i = 0; i < 2; ++i) {
        const double impact = i ? p.leftImpact : p.rightImpact;
        if (impact <= 0)
            continue;
        painter.save();
        painter.setOpacity(impact);
        const auto foot = s.legs[i].foot;
        painter.translate(std::clamp(foot.x(), 16., 84.), std::min(foot.y() + 5, 90.));
        for (int sign : { -1, 1 }) {
            for (int j = 0; j < 2; ++j) {
                Point d(sign * (9. - 2 * j), j ? 4 : -3);
                painter.setPen(pen("#857d71", 1.25));
                painter.drawLine(d * .84, d * 1.3);
            }
        }
        painter.restore();
    }
    if (p.fall > 0) {
        painter.save();
        painter.setOpacity(p.fall);
        painter.setPen(pen(rim, 1));
        painter.setBrush(gold);
        for (int i = 0; i < 5; ++i) {
            const double a = p.time * 4 + 2 * pi * i / 5;
            const Point center(27 + 17 * std::sin(a), 32 + 6 * std::cos(a));
            QPolygonF star;
            for (int j = 0; j < 10; ++j) {
                const double t = j * pi / 5 + a;
                star << center + (j % 2 ? 1.65 : 3.65) * Point(std::cos(t), std::sin(t));
            }
            painter.drawPolygon(star);
        }
        painter.restore();
    }
    if (p.loading > 0) {
        painter.save();
        painter.setOpacity(p.loading);
        painter.setPen(pen(rim, 1.6));
        painter.setBrush(gold);
        for (int i = 0; i < 3; ++i) {
            const double a = p.time * 6 + i * 2 * pi / 3;
            painter.drawEllipse({ 50 + 21 * std::cos(a), 14 + 6 * std::sin(a) }, 3.2, 3.2);
        }
        painter.restore();
    }
    if (p.sleep > 0) {
        painter.save();
        painter.setOpacity(p.sleep);
        painter.translate(68, 23 + p.breath * 2);
        painter.rotate(9);
        QPainterPath z({ -5, -6 });
        z.lineTo(5, -6);
        z.lineTo(-5, 6);
        z.lineTo(5, 6);
        painter.strokePath(z, pen(rim, 5));
        painter.strokePath(z, pen("#dea326", 2.5));
        painter.restore();
    }
}

void shadow(QPainter &painter, const Skeleton &s)
{
    painter.save();
    painter.translate(52, 83);
    painter.rotate(9 * std::sin(2 * s.yaw));
    painter.scale(25 + 15 * std::abs(s.along.x()) + 6 * s.flight, 7 + 4 * std::abs(std::cos(s.yaw)));
    QRadialGradient shade(Point(), 1);
    shade.setColorAt(0, QColor(22, 14, 33, int(62 - s.flight * 28)));
    shade.setColorAt(1, QColor(22, 14, 33, 0));
    painter.setPen(Qt::NoPen);
    painter.setBrush(shade);
    painter.drawEllipse(Point(), 1, 1);
    painter.restore();
}
} // namespace

QImage drawMidnight(const Pose &p, int coat, int pixels, QPointF offset)
{
    if (pixels <= 0)
        return { };
    const Skeleton s(p);
    const bool fox = coat == RedFox;
    // Keep fine details like eye rings antialiased at small pointer sizes.
    const int size = pixels < 128 ? pixels * 2 : pixels;
    QImage image(size, size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(offset * (size / pixels));
    painter.scale(size / 100., size / 100.);
    shadow(painter, s);

    QTransform head;
    head.translate(s.head.x(), s.head.y());
    head.rotate(s.tilt);
    head.scale(1 - .12 * p.tuck, 1 - .1 * p.tuck);
    const bool rear = std::cos(s.yaw) < (fox ? -.45 : 0) && p.fall < .5 && p.tuck < .5;
    const bool tailInFront = rear || (fox && p.lie > .5);
    const bool yarnBehind = std::cos(s.yaw) < -.15;
    FurParts parts;
    const auto addTail = [&] {
        if (fox)
            Fox::tail(parts, p, s.hip, s.yaw, s.trail, s.run, s.rest);
        else
            parts.push_back({tail(p, s), ink, rear ? .8 : 0.});
    };
    auto legs = [&](bool near) {
        for (const auto &leg : s.legs) {
            // Both hind legs can be closer than the body centre. The far
            // leg still swings behind the hip, which covers its dark sock.
            const bool farHind = fox && rear && !leg.front && leg.root.y() <= s.hip.y();
            if ((leg.depth >= 0 && !farHind) != near)
                continue;
            const double radius = leg.front ? 7.3 : 8.6;
            const QBrush fur = fox ? Fox::leg(leg.root, leg.foot, near) : QBrush(ink);
            parts.push_back({ limb(leg.root, leg.foot, radius, 5.25, leg.bend), fur, near && !fox ? .38 : 0. });
        }
    };
    if (!tailInFront)
        addTail();
    legs(false);
    const QColor body = fox ? Fox::coat : ink;
    const double hipRadius = 15.8 - 3 * s.flight + 2.3 * p.tuck;
    parts.push_back({ limb(s.chest, s.head, 13, 12), body });
    parts.push_back({ limb(s.hip, s.chest, hipRadius,
        14.7 - 2 * s.flight + 3 * p.tuck, { 0, 3 * s.flight }), body });
    legs(true);
    if (fox) {
        // From a rear diagonal to straight away, gradually cover the near
        // thigh too, so the socks don't pop when the legs swap sides.
        const double cover = rear ? hipRadius * std::cos(2 * s.yaw) : 0.;
        if (cover > 0) {
            QPainterPath rump;
            rump.addEllipse(s.hip, cover, cover);
            parts.push_back({rump, body});
        }
        const auto bib = s.chest + s.along * 7;
        const double fluff = std::clamp(std::cos(s.yaw) + .55, 0., 1.) * (1 - p.lie);
        if (fluff > 0)
            parts.push_back({limb(mix(s.head, bib, .58), bib + Point(0, 4), 10 * fluff, 4 * fluff), Fox::cream});
        Fox::head(parts, p, head, s.face, s.run);
    } else {
        parts.push_back({ head.map(headShape(p, s)), ink });
    }
    if (tailInFront)
        addTail();

    // Keep the outside rim continuous across intersecting joints and leave
    // enough room for both the extended stride and a raised tail.
    QTransform roll;
    if (p.tuck > 0) {
        roll.translate(50, 56);
        roll.rotate(p.roll);
        roll.translate(-50, -56);
    }
    QRectF bounds;
    for (const auto &part : parts)
        bounds |= roll.map(part.shape).boundingRect();
    if (p.yarn > 0) {
        const double radius = 14 * p.yarn;
        bounds |= QRectF(s.ball - Point(radius, radius), QSizeF(radius * 2, radius * 2 + 2 * p.yarn));
    }
    const double scale = std::min({ .96 - .095 * s.run, 91 / bounds.width(), 91 / bounds.height() });
    const auto shift = [scale](double lo, double hi) {
        return std::clamp(50 * (1 - scale), 4.4 - scale * lo, 95.6 - scale * hi);
    };
    painter.translate(shift(bounds.left(), bounds.right()), shift(bounds.top(), bounds.bottom()));
    painter.scale(scale, scale);
    painter.setTransform(roll, true);
    if (p.yarn > 0 && yarnBehind)
        drawYarn(painter, s.ball, p);

    const auto border = pen(QColor(255, 254, 250, 214), 5.4);
    for (const auto &part : parts)
        painter.strokePath(part.shape, border);
    if (fox) {
        const auto edge = pen("#873524", 1.85);
        for (const auto &part : parts)
            painter.strokePath(part.shape, edge);
    }
    for (const auto &part : parts) {
        if (part.seam > 0)
            painter.strokePath(part.shape, pen("#323234", 2 * part.seam));
        painter.fillPath(part.shape, part.fill);
    }
    painter.save();
    painter.setTransform(head, true);
    eyes(painter, p, s, fox);
    painter.restore();
    if (p.yarn > 0 && !yarnBehind)
        drawYarn(painter, s.ball, p);
    details(painter, p, s);
    painter.end();
    return size == pixels ? image
                          : image.scaled(pixels, pixels, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}
} // namespace Pip
