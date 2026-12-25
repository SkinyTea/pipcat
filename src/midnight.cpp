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
constexpr double yarnRadius = 14, yarnOutline = 2.5;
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

// One foot travels backwards on the ground, then folds on the shorter
// return stroke. Offsetting diagonal pairs keeps two paws planted.
struct Step {
    double swing, lift;
};

Step walkingStep(double beat)
{
    constexpr double stance = .56;
    const double cycle = beat / (2 * pi) - std::floor(beat / (2 * pi));
    const bool planted = cycle < stance;
    const double u = planted ? cycle / stance : (cycle - stance) / (1 - stance);
    // Keep velocity nearly constant on the ground. Match it on either
    // side of the return with a cubic so the toes roll off the ground.
    const double flex = 4 * u * (1 - u);
    const double swing = planted ? 1 - 2 * u : 2 * u - 1 + 2 * u * (1 - u) * (2 * u - 1) / stance;
    return { 14.5 * swing, planted ? 0. : 13 * flex * flex };
}

// The front pair lands after extension. The back pair sweeps under the
// belly, plants, then pushes off. Each pair has a small lead foot.
Step boundingStep(double phase, double side, double end)
{
    const double beat = phase + side * .31 + (end > 0 ? -.06 : .26);
    const double lift = std::max(0., .58 - end * std::sin(beat));
    return { end * (19 + 24 * std::cos(beat) + 2.5 * side), 10 * lift };
}

// Project the spine and four feet onto the desktop. Coordinates are in
// hundredths of the selected companion height, including during a leap.
struct Skeleton {
    double yaw, face, trail, run, stride, flight, rest, tilt;
    Point along, across, hip, chest, head, ball;
    struct Leg {
        Point root, foot, bend;
        double depth, toe;
        bool front;
    };
    std::array<Leg, 4> legs;

    explicit Skeleton(const Pose &p)
    {
        const double spin = p.tuck > 0 ? 0 : p.roll * pi / 180;
        const double fold = std::max(p.fall, p.tuck);
        const double walk = p.gait * (1 - fold);
        // Keep the hind paws trotting while the front paws push the ball.
        run = p.run * (1 - std::max(fold, p.yarn));
        stride = std::cos(p.phase);
        flight = run * (.5 + .5 * stride);
        const double tap = std::max(p.left, p.right) * (1 - p.yarn);
        const double hit = std::max(p.leftImpact, p.rightImpact) * (1 - p.yarn);
        const double reach = std::max(p.leftReach, p.rightReach) * (1 - p.yarn);
        rest = std::max(p.lie, p.sit * (1 - std::max({walk, tap, reach, fold, p.yarn, p.dizzy})));
        const double nuzzle = p.purr * (.52 * std::sin(p.time * 6));
        const double sway = p.dizzy * (1 - p.fall) * std::sin(p.time * 13);
        const double open = tap * (1 - reach) * (1 - walk);
        yaw = p.heading + spin + nuzzle - .86 * open * std::sin(p.heading);
        face = p.headHeading + spin + nuzzle + .28 * sway - .57 * open * std::sin(p.headHeading);
        trail = p.tailHeading + spin + nuzzle;
        along = project(yaw);
        across = project(yaw + pi / 2);

        // Weight travels from the forequarters to the haunches during a
        // bound. Let the head follow with a smaller, slightly delayed bob.
        const double trot = walk * (1 - run);
        const double pitch = 4.5 * run * std::sin(p.phase);
        const double bob = (1 - std::cos(2 * p.phase)) * 2.1 * trot;
        const double nod = p.breath * .85 + 2.8 * hit - 4.5 * tap + 1.6 * p.loading;
        const double lean = (p.leftReach - p.rightReach) * (1 - p.yarn);
        const Point center = Point(50 + .9 * p.purr * std::sin(p.time * 77),
            56 - bob - 8.5 * flight - 3 * tap) - along * (13 * p.yarn);
        const double spine = std::lerp(13.5, 16 + 4.8 * stride, run) - 2 * rest;
        hip = center - spine * along
            + Point(0, 10.5 * rest + 1.6 * trot * std::sin(p.phase) - pitch - 6 * p.stretch);
        chest = center + (spine - 4.5 * p.yarn + 4 * reach) * along + 3 * lean * across
            + Point(0, nod + pitch - 3 * rest + 6 * p.yarn + 6 * p.stretch + 3 * reach);
        head = center + (spine + 3 + 3 * run - 5 * p.yarn + 5 * reach) * along + project(face) * 4
            + (3 * lean + 4 * sway) * across
            + Point(0, -22 + nod + 4 * run + .65 * pitch + .28 * bob - 2 * rest
                + 9 * p.stretch + 4 * p.yarn + 6.5 * reach);
        ball = Point(50, 68) + along * 35;
        tilt = 3.6 * trot * std::sin(p.phase) + 1.6 * along.x() * pitch
            + 5 * (p.right - p.left) + 8 * lean + 13 * sway + 4 * p.purr * std::sin(p.time * 6);

        placeFeet(p, spine, walk);
        if (p.lie > 0)
            curlUp(p);
        if (fold > 0)
            foldLegs(p);
    }

    void placeFeet(const Pose &p, double spine, double walk)
    {
        for (int i = 0; i < 4; ++i) {
            const bool front = i < 2;
            const double side = i % 2 ? 1 : -1;
            const double end = front ? 1 : -1;
            const Step step = walkingStep(p.phase + (side < 0 ? pi : 0) + (front ? 0 : pi * .85));
            const Step bound = boundingStep(p.phase, side, end);
            const double travel = std::lerp(end * spine + step.swing * walk, bound.swing, run);
            const double lift = std::lerp(step.lift * walk, bound.lift, run);
            const Point offset = across * (side * (front ? 9.5 : 10.));
            const Point root = (front ? chest : hip) + offset;
            Point foot = Point(50, 77 - lift) + offset + along * travel;
            Point bend = along * (-end * (5 + .72 * lift) * (1 - flight));
            foot = mix(foot, Point(50, 76) + offset + along * (front ? 12 : -3), rest);
            if (front) {
                foot += along * (10 * p.stretch);
                // Open the paw, then reach forward and land before pulling
                // the shoulder back. Both paws converge for a two-paw tap.
                const double up = side > 0 ? p.left : p.right;
                const double plant = side > 0 ? p.leftReach : p.rightReach;
                const double spread = 13 - 6 * std::min(p.leftReach, p.rightReach);
                foot = mix(foot, Point(50, 75) + 34 * along + side * spread * across, plant);
                foot = mix(foot, chest + 37 * side * across + 6 * along + Point(0, -10), up * (1 - plant));
                if (p.yarn > 0) {
                    foot = mix(foot, yarnGrip(side, side * walk * std::sin(p.phase)), p.yarn);
                    bend = mix(bend, {0, 9}, p.yarn);
                }
            } else {
                foot -= 13 * p.yarn * along;
            }
            const double depth = end * std::cos(yaw) - side * .6 * std::sin(yaw);
            const double extend = walk * (1 - p.yarn) * (1 - p.lie) * (front ? 1 : 1 - run);
            legs[i] = { root, foot, bend, depth, extend * (3.3 - .23 * lift), front };
        }
    }

    Point yarnGrip(double side, double push) const
    {
        // Straddle the ball. In profile the far paw reaches over
        // the crown while the closer one cups the visible side.
        const double far = side * along.x();
        const double front = std::max(0., std::cos(yaw));
        const double span = 11 - 3 * far * far;
        const double reach = 7.5 - 1.5 * far - 1.6 * push;
        // Lift the far paw over the rim before it passes behind the ball.
        const double over = std::max(0., 2 * far * front);
        const double height = 11.5 - 6 * front * front + 3.8 * over * over + push;
        return ball + side * span * across - reach * along - Point(0, height);
    }

    void curlUp(const Pose &p)
    {
        // Nest the chin on the paws, facing in towards the pointer.
        const double flank = 1 - 2 * p.side;
        hip = mix(hip, {50 + 15 * flank, 62}, p.lie);
        chest = mix(chest, {50 - 5 * flank, 65}, p.lie);
        head = mix(head, {50 - 17 * flank, 60 + .55 * p.breath}, p.lie);
        face += std::remainder(-.48 * flank - face, 2 * pi) * p.lie;
        tilt = std::lerp(tilt, -8 * flank, p.lie);
        for (auto &leg : legs) {
            const double x = 50 + (leg.front ? -17 : 10) * flank;
            leg.root = mix(leg.root, {x, 65}, p.lie);
            leg.foot = mix(leg.foot, {x - 3 * flank, 74}, p.lie);
            leg.bend *= 1 - p.lie;
        }
    }

    void foldLegs(const Pose &p)
    {
        // Pull the four legs and muzzle in before rolling. The shadow stays on
        // the ground. A hard shake has a separate, belly-up landing.
        const double chin = p.tuck * (2 - p.tuck);
        for (int i = 0; i < 4; ++i) {
            auto &leg = legs[i];
            const Point tucked(leg.front ? 39. : 60., 62);
            const double x = leg.front ? 42 : 67;
            const bool near = i % 2;
            const double kick = std::sin(p.time * 6 + i * 1.7);
            if (p.fall > .5)
                leg.depth = near ? 1 : -1;
            leg.root = mix(mix(leg.root, tucked, p.tuck), { x, 65 }, p.fall);
            const Point up(x + (leg.front ? -1 : 1) * (near ? -5 : 6) + 2.5 * kick,
                (near ? 50 : 36) + 2 * kick);
            leg.foot = mix(mix(leg.foot, tucked + Point(leg.front ? 4 : -5, 9), p.tuck),
                up, p.fall);
            leg.bend *= 1 - std::max(p.tuck, p.fall);
        }
        hip = mix(mix(hip, { 59, 57 }, p.tuck), { 66, 65 }, p.fall);
        chest = mix(mix(chest, { 44, 58 }, p.tuck), { 40, 65 }, p.fall);
        head = mix(mix(head, { 39, 51 }, chin), { 26, 62 }, p.fall);
        face += std::remainder(-.89 - face, 2 * pi) * chin;
        face += std::remainder(.07 - face, 2 * pi) * p.fall;
        tilt += -26 * chin - 121 * p.fall;
    }
};

QPainterPath tail(const Pose &p, const Skeleton &s)
{
    const double sideways = std::sin(s.trail);
    const double depth = std::cos(s.trail);
    const double lag = std::sin(s.yaw - s.trail);
    const double sweep = .58 * p.tail + .42 * std::sin(p.phase - 1.) * p.gait;
    const Point base = s.hip - 7 * (1 - p.tuck) * s.along;
    // Swing out past the shoulder in the front view. Dip the tip behind
    // the crown as it crosses so it doesn't read as a third ear.
    const double forward = std::max(0., depth);
    Point a = base + Point(-19 * sideways + 8 * depth + 22 * forward, -7 - 7 * depth);
    Point b = base + Point(-25 * sideways + 13 * depth + 21 * forward + lag * 10 + 5 * sweep, -26 - 10 * depth);
    Point tip = base + Point(-20 * sideways + 27 * depth + 5 * forward + lag * 14 + 10 * sweep,
        -46 - 4 * depth + 2 * sweep);
    tip.ry() += forward * std::clamp(28 - std::abs(tip.x() - s.head.x()), 0., 18.);
    // Let the wave travel out to the tip a little after the hips rise.
    const Point chase = base + Point(-(48 - 4 * s.stride) * sideways + depth * 10 + 5 * lag,
        -21 * depth - 13 + 8 * std::sin(p.phase - 1.15) + 3 * p.tail);
    a = mix(a, mix(base, chase, .38) + Point(0, 7 * s.stride), s.run);
    b = mix(b, mix(base, chase, .75) + Point(0, 8 * std::sin(p.phase - .6)), s.run);
    tip = mix(tip, chase, s.run);
    const double fold = std::max(p.tuck * p.tuck, p.fall * p.fall);
    const double curl = std::max(s.rest, fold);
    const double side = std::clamp(.92 - 2 * sideways, -1., 1.);
    Point end = mix({ 50 + 43 * side, 76 + 4 * sweep }, { 29, 66 }, p.tuck);
    end = mix(end, { 98, 48 + 8 * sweep }, p.fall);
    a = mix(a, mix({base.x(), 77}, {89, 72}, p.tuck), curl);
    b = mix(b, mix({(base.x() + end.x()) * .5, 81 - 12 * p.fall}, {53, 89}, p.tuck), curl);
    tip = mix(tip, end, curl);
    if (p.lie > 0) {
        const double flank = 1 - 2 * p.side;
        const double wrap = p.lie * p.lie;
        a = mix(a, {50 + 50 * flank, 73}, p.lie);
        b = mix(b, {50 + 17 * flank, 89}, p.lie);
        tip = mix(tip, {50 - 31 * flank, 74 + p.breath}, wrap);
    }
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
    head.addEllipse(Point(), 21.5 - 3 * x * x, 18.5);
    for (double side : { -1., 1. }) {
        const double twitch = std::pow(std::max(0., std::sin(p.time * 2.3 + side * .14)), 26);
        const double base = 10.2 * side * z - 4.7 * x * std::clamp(1 + 2 * z, 0., 1.);
        const double height = 28 + 3 * z - 1.5 * s.run - 5 * p.tuck - 2 * p.lie - 3 * twitch - 2.4 * side * x;
        const double tip = base + (3 * side * z - (1 + 3 * s.run) * x) + side * 2 * twitch;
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
        const double eyeX = fox ? 17.4 * std::sin(a) - 4.5 * std::pow(std::sin(s.face), 3) : 16.8 * std::sin(a);
        painter.translate(eyeX, (fox ? -2.35 : 1.2) + 2.8 * visibility);
        painter.rotate(-12 * std::sin(a));
        const double width = (fox ? 3.9 : 4.3) * std::min(1., visibility + .10);
        if (std::max(p.dizzy, p.fall) > .36) {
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
    painter.setPen(pen(rim, yarnOutline));
    painter.setBrush(gold);
    painter.drawEllipse(Point(), yarnRadius, yarnRadius);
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

void details(QPainter &painter, const Pose &p)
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
        QPainterPath z({ -5, -6 });
        z.lineTo(5, -6);
        z.lineTo(-5, 6);
        z.lineTo(5, 6);
        for (int i = 0; i < 3; ++i) {
            painter.save();
            const double u = std::fmod(p.time * .5 + i / 3., 1.);
            painter.setOpacity(p.sleep * std::sin(pi * u));
            painter.translate(53 + (1 - 2 * p.side) * 16 * u, 38 - 26 * u + p.breath);
            painter.scale(.45 + .62 * u, .45 + .62 * u);
            painter.rotate(-8 + 14 * u);
            painter.strokePath(z, pen(rim, 5));
            painter.strokePath(z, pen("#dea326", 2.5));
            painter.restore();
        }
        painter.restore();
    }
}

void contact(QPainter &painter, const Pose &p, const Skeleton &s, const QTransform &fit)
{
    const double impact = std::max(p.leftImpact, p.rightImpact) * (1 - std::max({p.yarn, p.fall, p.tuck}));
    if (impact <= 0)
        return;
    const double balance = p.leftImpact / (p.leftImpact + p.rightImpact);
    const auto foot = fit.map(mix(s.legs[0].foot, s.legs[1].foot, balance));
    const double width = 13 + 7 * std::min(p.leftImpact, p.rightImpact);
    painter.save();
    painter.translate(std::clamp(foot.x(), width + 5, 95 - width), std::min(foot.y() + 4, 89.));
    painter.setOpacity(impact);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(pen(QColor(255, 254, 250, 215), 1.3));
    painter.drawEllipse(Point(), width, 5);
    painter.setPen(pen("#857d71", 1.35));
    for (int sign : {-1, 1}) {
        for (int j = 0; j < 2; ++j) {
            Point d(sign * (.75 * width - 2 * j), j ? 4 : -3);
            painter.drawLine(d * .84, d * 1.3);
        }
    }
    painter.restore();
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

QImage drawMidnight(const Pose &p, int coat, QSize canvas, QPointF offset, qreal leftPad)
{
    if (canvas.isEmpty())
        return { };
    const Skeleton s(p);
    const bool fox = coat == RedFox;
    // Keep fine details like eye rings antialiased at small pointer sizes.
    const int samples = canvas.height() < 128 ? 2 : 1;
    QImage image(canvas * samples, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(offset * samples);
    const double unit = image.height() / 100.;
    // Keep the body anchored to the tracker as the extra room shifts from
    // side to side. Only displace it if an extremity runs out of space.
    const double extra = (image.width() - image.height()) / unit;
    const double left = std::min(extra, leftPad * samples / unit);
    painter.scale(unit, unit);
    painter.translate(left, 0);
    shadow(painter, s);

    QTransform head;
    head.translate(s.head.x(), s.head.y());
    head.rotate(s.tilt);
    head.scale(1 - .05 * p.tuck, 1 - .04 * p.tuck);
    const bool rear = std::cos(s.yaw) < (fox ? -.45 : 0) && p.fall < .5 && p.tuck < .5;
    const bool tailInFront = rear || p.lie > .5;
    const bool yarnBehind = std::cos(s.yaw) < -.15;
    FurParts parts;
    const auto addTail = [&] {
        if (fox)
            Fox::tail(parts, p, s.hip, s.yaw, s.trail, s.run, s.rest);
        else
            parts.push_back({tail(p, s), ink});
    };
    auto legs = [&](bool near) {
        for (const auto &leg : s.legs) {
            // Both hind legs can be closer than the body centre. The far
            // leg still swings behind the hip, which covers its dark sock.
            const bool farHind = fox && rear && !leg.front && leg.root.y() <= s.hip.y();
            if ((leg.depth >= 0 && !farHind) != near)
                continue;
            const double radius = leg.front ? 8.6 : 9.8;
            const QBrush fur = fox ? Fox::leg(leg.root, leg.foot, near) : QBrush(near ? ink : QColor("#151419"));
            const double paw = fox ? 5.25 : 6.4;
            const double seam = near && !fox ? .31 * (1 - p.lie) * (1 - p.gait) : 0.;
            parts.push_back({limb(leg.root, leg.foot, radius, paw, leg.bend), fur, seam});
            if (leg.toe > 0) {
                QPainterPath toes;
                toes.addEllipse(leg.foot + .5 * leg.toe * s.along, paw + .5 * leg.toe * std::abs(s.along.x()), paw);
                parts.push_back({toes, fur});
            }
        }
    };
    if (!tailInFront)
        addTail();
    legs(false);
    const QColor body = fox ? Fox::coat : ink;
    const double roundness = fox ? 0. : 1.1 + 3.1 * std::abs(std::cos(s.yaw));
    const double hipRadius = 16.3 + roundness - 2 * s.flight + 3.5 * p.tuck;
    const double chestRadius = 15.7 + roundness - 1.8 * s.flight + 3.5 * p.tuck;
    parts.push_back({limb(s.chest, s.head, 14.5, 13), body});
    parts.push_back({limb(s.hip, s.chest, hipRadius, chestRadius, {0, 7 * s.flight - 4 * s.run}), body});
    const auto firstNear = parts.size();
    legs(true);
    const auto endNear = parts.size();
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
        const double radius = yarnRadius * p.yarn;
        bounds |= QRectF(s.ball - Point(radius, radius), QSizeF(radius * 2, radius * 2 + 2 * p.yarn));
    }
    // Reserve room for the outline and pixel alignment, even at 32 px.
    const double inset = std::max(4.4, 2.7 + 145. / canvas.height());
    const double span = 100 - 2 * inset - .2;
    const double scale = std::min({.96, (span + extra) / bounds.width(), span / bounds.height()});
    const auto shift = [scale, inset](double lo, double hi, double before, double after) {
        return std::clamp(50 * (1 - scale), inset - before - scale * lo, 100 - inset + after - scale * hi);
    };
    QTransform fit;
    fit.translate(shift(bounds.left(), bounds.right(), left, extra - left),
        shift(bounds.top(), bounds.bottom(), 0, 0));
    fit.scale(scale, scale);
    contact(painter, p, s, fit);
    painter.save();
    painter.setTransform(fit, true);
    if (p.yarn > 0 && yarnBehind)
        drawYarn(painter, s.ball, p);

    // Props and effects stay in world space during a somersault.
    const QTransform ground = painter.worldTransform();
    painter.setTransform(roll, true);
    const auto border = pen(QColor(255, 254, 250, 214), 5.4);
    for (const auto &part : parts)
        painter.strokePath(part.shape, border);
    if (fox) {
        const auto edge = pen("#873524", 1.85);
        for (const auto &part : parts)
            painter.strokePath(part.shape, edge);
    }
    const auto fill = [&](qsizetype begin, qsizetype end) {
        for (auto i = begin; i < end; ++i) {
            const auto &part = parts[i];
            if (part.seam > 0)
                painter.strokePath(part.shape, pen("#323234", 2 * part.seam));
            painter.fillPath(part.shape, part.fill);
        }
    };
    fill(0, firstNear);
    if (p.yarn > 0 && !yarnBehind) {
        // Slip the ball between the paws. Restore the light rim just
        // where a foreground paw crosses the surface of the yarn.
        painter.save();
        painter.setWorldTransform(ground);
        drawYarn(painter, s.ball, p);
        const double radius = (yarnRadius + yarnOutline * .5) * p.yarn;
        QPainterPath disk;
        disk.addEllipse(s.ball, radius, radius);
        painter.setClipPath(disk);
        painter.setTransform(roll, true);
        for (auto i = firstNear; i < endNear; ++i)
            painter.strokePath(parts[i].shape, pen(rim, 4));
        painter.restore();
    }
    fill(firstNear, parts.size());
    if (!fox && p.lie > .7) {
        const double flank = 1 - 2 * p.side;
        QPainterPath curl({50 - 19 * flank, 75});
        curl.quadTo({50 + 10 * flank, 80}, {50 + 24 * flank, 74});
        painter.strokePath(curl, pen(QColor(67, 63, 72, int(700 * (p.lie - .7))), .85));
    }
    painter.save();
    painter.setTransform(head, true);
    eyes(painter, p, s, fox);
    painter.restore();
    painter.restore();
    details(painter, p);
    painter.end();
    return samples == 1 ? image : image.scaled(canvas, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}
} // namespace Pip
