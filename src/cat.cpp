#include "cat.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace Pip
{
namespace
{
constexpr double pi = std::numbers::pi;
// The arrow extends to the right of its hotspot.
constexpr double gapOnRight = 14, gapOnLeft = 8, arrowWidth = 22;

double smooth(double start, double end, double x)
{
    const double u = std::clamp((x - start) / (end - start), 0., 1.);
    return u * u * (3 - 2 * u);
}

double pulse(double age, double rise, double hold, double end)
{
    return smooth(0, rise, age) * (1 - smooth(hold, end, age));
}

double ease(double from, double to, double rate, double dt)
{
    const double value = to + (from - to) * std::exp(-rate * dt);
    return std::abs(value - to) < .001 ? to : value;
}

double length(QPointF p)
{
    return std::hypot(p.x(), p.y());
}

double angleTo(double from, double to)
{
    return std::remainder(to - from, 2 * pi);
}

// Give the tail and outstretched paws room on either side of the tracker.
// Spend any space lost to the cursor on the opposite side. Near a corner
// the renderer can still fit the pose into the original square.
QMarginsF stridePadding(const QRectF &rect, const Pose &pose, QPointF pointer, const QRectF &screen)
{
    const double extent = std::lerp(.36 * pose.run, .16, pose.yarn) * (1 - std::max(pose.tuck, pose.fall));
    const double extra = rect.width() * extent;
    if (extra <= 0)
        return {};
    double left = rect.left() - screen.left();
    double right = screen.right() - rect.right();
    // Release the extra space gradually while arcing above or below the
    // pointer. Switching margins at the edge would jump half a stride.
    const double gap = std::max(rect.top() - pointer.y(), pointer.y() - rect.bottom());
    const double clear = smooth(8, 8 + extra, gap) * extra;
    if (pointer.x() < rect.center().x())
        left = std::min(left, std::max(clear, rect.left() - pointer.x() - arrowWidth));
    else
        right = std::min(right, std::max(clear, pointer.x() - rect.right() - gapOnLeft));
    const double before = std::min(left, std::max(extra * .5, extra - right));
    return {before, 0, std::min(right, extra - before), 0};
}
} // namespace

void Cat::button(Qt::MouseButton button, bool pressed, QPointF pos, qint64 now)
{
    if (!pressed) {
        if (button == Qt::LeftButton) {
            heldAt = -1;
            dragging = false;
        }
        activeAt = now;
        return;
    }
    activeAt = now;
    if (button == Qt::LeftButton) {
        if (now - leftAt < 310 && length(pos - pressPosition) < 10)
            play(Trick::Meow, now);
        pressPosition = pos;
        heldAt = leftAt = now;
        dragging = false;
        yarnVertical = false;
    } else if (button == Qt::RightButton) {
        rightAt = now;
    } else if (button == Qt::MiddleButton) {
        play(Trick::Both, now);
    }
}

void Cat::play(Trick action, qint64 now)
{
    if (action == Trick::Both)
        leftAt = rightAt = now;
    if (action == Trick::Roll) {
        rollDuration = 600;
        rollDirection = 1;
    }
    trick = action;
    trickAt = activeAt = now;
}

void Cat::scroll(double delta, qint64 now)
{
    if (!delta || dragging)
        return;
    activeAt = now;
    // Keep an ongoing somersault continuous across high-rate touchpad reports.
    // Finish the current turn even when the last input was a partial tick.
    const auto remaining = trickAt + rollDuration - now;
    if (trick == Trick::Roll && remaining > 0) {
        if (delta * rollDirection < 0 && now - trickAt >= 120) {
            // Reflect the phase about the end of the roll. Skip completed
            // rotations so a long scroll never has to unwind at the end.
            const auto phase = remaining < 120 ? remaining : 120 + (remaining - 120) % 480;
            trickAt = now - phase;
            rollDuration = phase < 270 ? 600 : 1080;
            rollDirection = -rollDirection;
        } else if (remaining < 330) {
            rollDuration += 480;
        }
        return;
    }
    play(Trick::Roll, now);
    rollDirection = delta > 0 ? 1 : -1;
}

void Cat::detectShake(QPointF pointer, qint64 now)
{
    if (now - shakeStart > 670 || heldAt >= 0 || now - lastShake < 1300) {
        shakeStart = now;
        extreme = pointer;
        direction = reversals = 0;
        distanceShaken = 0;
        return;
    }
    const auto delta = pointer - extreme;
    if (length(delta) < 2)
        return;
    const int axis
        = std::abs(delta.x()) > std::abs(delta.y()) ? (delta.x() > 0 ? 1 : -1) : (delta.y() > 0 ? 2 : -2);
    if (!direction && length(delta) >= 12) {
        direction = axis;
        shakeStart = now;
    }
    if (axis == -direction && length(delta) >= 14) {
        ++reversals;
        direction = axis;
    } else if (axis != direction) {
        return;
    }
    distanceShaken += length(delta);
    extreme = pointer;
    if (reversals >= 3 && distanceShaken >= 76) {
        play(distanceShaken >= 245 ? Trick::Tumble : Trick::Purr, now);
        lastShake = now;
    }
}

void Cat::follow(QPointF pointer, QRectF screen, double size, double dt, bool reset)
{
    // Round the pointer in an arc on the way to the other side. Hysteresis
    // keeps small adjustments at the right edge from repeatedly turning Pip.
    const double room = screen.right() - pointer.x();
    if (reset || room > size * 1.85 + 24)
        onLeft = false;
    if (room < size + 22 && pointer.x() > screen.center().x())
        onLeft = true;
    if (reset || turn == 0 || turn == 1)
        arc = pointer.y() < screen.center().y() ? 1 : -1;
    turn = reset ? double(onLeft) : std::clamp(turn + (onLeft ? 1 : -1) * dt * 4.5, 0., 1.);
    const double theta = pi * smooth(0, 1, turn);
    const double above = arc < 0 ? 1.22 * size + 17 : .62 * size + 10;
    QPointF target = pointer
        + QPointF((size * .5 + 22) * std::cos(theta) - size * .5, 8 - size * .18 + arc * above * std::sin(theta));
    target.setX(qBound(screen.left(), target.x(), screen.right() - size));
    target.setY(qBound(screen.top(), target.y(), screen.bottom() - size));
    if (reset) {
        spring = target;
        velocity = {};
    }

    // Closed-form critically damped spring. Each tick integrates elapsed time,
    // including the fractional stride left over from the previous display frame.
    constexpr double omega = 34;
    const double decay = std::exp(-omega * dt);
    const QPointF delta = spring - target;
    const QPointF impulse = velocity + delta * omega;
    spring = target + (delta + impulse * dt) * decay;
    velocity = (velocity - impulse * (omega * dt)) * decay;
    const double lag = length(spring - target);
    if (lag > size * 1.65) {
        spring = target + (spring - target) * (size * 1.65 / lag);
        velocity = {};
    } else if (lag < .04 && length(velocity) < 2) {
        spring = target;
        velocity = {};
    }
    // Project the visible sprite away from the hotspot without altering the
    // spring's velocity. Resetting that velocity produces stutter at 144 Hz.
    const double minX = screen.left(), maxX = screen.right() - size;
    const double minY = screen.top(), maxY = screen.bottom() - size;
    position = {qBound(minX, spring.x(), maxX), qBound(minY, spring.y(), maxY)};
    if (turn == 0 && pointer.x() + gapOnRight <= maxX) {
        position.setX(std::max(position.x(), pointer.x() + gapOnRight));
    } else if (turn == 1 && pointer.x() - size - gapOnLeft >= minX) {
        position.setX(std::min(position.x(), pointer.x() - size - gapOnLeft));
    } else {
        const double separation = std::abs(position.x() + size * .5 - pointer.x()) - size * .5;
        const double lift = 1 - smooth(5, 21, separation);
        const double below = pointer.y() + 8;
        const double aboveTip = pointer.y() - size - 8;
        const bool goBelow = (arc > 0 && below <= maxY) || aboveTip < minY;
        const double safe = goBelow ? std::max(below, position.y()) : std::min(aboveTip, position.y());
        position.setY(qBound(minY, std::lerp(position.y(), safe, lift), maxY));
    }
}

Frame Cat::step(qint64 now, QPointF pointer, QRectF screen, const Settings &s, bool busy)
{
    const bool reset = lastTick < 0 || screen != lastScreen;
    const double dt = reset ? 0 : qBound(0., (now - lastTick) / 1000., 0.10);
    const double size = std::min({double(s.size), screen.width(), screen.height()});
    const QPointF travel = reset ? QPointF() : pointer - lastPointer;
    if (reset) {
        shakeStart = now - 1000;
        gait = run = 0;
        bearingVelocity = {};
    }
    if (heldAt >= 0 && !reset && size > 0 && (dragging || length(pointer - pressPosition) > 7)) {
        const QPointF delta = dragging ? travel : pointer - pressPosition;
        dragging = true;
        // Roll by the distance dragged, including the first few pixels before
        // the drag threshold. Keep the rolling direction stable on diagonals.
        if (std::abs(delta.y()) > 1.5 * std::abs(delta.x()))
            yarnVertical = true;
        else if (std::abs(delta.x()) > 1.5 * std::abs(delta.y()))
            yarnVertical = false;
        const double distance = std::copysign(length(delta), yarnVertical ? delta.y() : delta.x());
        const double radius = size * (usesMidnightRig(s.coat) ? .14 : .12);
        yarnAngle = std::remainder(yarnAngle + distance / radius, 2 * pi);
    }
    if (reset || !travel.isNull() || heldAt >= 0 || busy)
        activeAt = now;
    detectShake(pointer, now);
    const QPointF previous = position;
    follow(pointer, screen, size, dt, reset);
    const QPointF motion = reset || dt <= 0 ? QPointF() : (position - previous) / dt;
    // Average Cartesian motion before measuring direction. In particular, a
    // one-pixel step in a diagonal should not swing the head through 90 degrees.
    bearingVelocity += (motion - bearingVelocity) * (1 - std::exp(-38 * dt));
    const double speed = length(bearingVelocity);
    const bool projected = usesMidnightRig(s.coat);
    const bool nuzzling = !dragging && ((trick == Trick::Purr && now - trickAt < 740) || purr > .1);
    const bool settling = now - activeAt > 620 && speed <= 12;
    if (nuzzling)
        targetHeading = 0;
    else if (speed > 12)
        targetHeading = std::atan2(bearingVelocity.x(), bearingVelocity.y());
    else if (settling)
        targetHeading = onLeft ? 1.03 : -1.03;
    else if (now - std::max(leftAt, rightAt) < 510)
        targetHeading = onLeft ? .71 : -.71;
    const auto steer = [dt](double from, double to, double rate) {
        return from + ease(0, angleTo(from, to), rate, dt);
    };
    heading = steer(heading, targetHeading, settling ? 6 : 21);
    // Limit neck and tail twist even across an abrupt reversal.
    headHeading = steer(headHeading, settling ? targetHeading * .48 : targetHeading, settling ? 9 : 36);
    headHeading = heading + std::clamp(angleTo(heading, headHeading), -.52, .52);
    tailHeading = steer(tailHeading, heading, 14);
    tailHeading = heading + std::clamp(angleTo(heading, tailHeading), -.93, .93);

    const double moving = smooth(3, 54, speed);
    gait = ease(gait, moving, moving > gait ? 29 : 16, dt);
    run = ease(run, projected ? smooth(190, 380, speed) : smooth(230, 690, speed), 16, dt);
    // Lengthen the stride first. Once the cat is bounding, faster motion
    // comes from cadence. Keep the same phase through both transitions.
    const double frequency = projected
        ? 1.3 + 1.4 * smooth(0, 190, speed) + 2.2 * smooth(300, 875, speed)
        : 1.4 + 1.5 * smooth(0, 310, speed) + run * 1.3;
    phase = std::fmod(phase + 2 * pi * frequency * dt, 2 * pi);
    lookX = ease(lookX, std::clamp(motion.x() / 360., -1., 1.), 14, dt);
    lookY = ease(lookY, std::clamp(motion.y() / 420., -1., 1.), 14, dt);
    lastPointer = pointer;
    lastScreen = screen;
    lastTick = now;

    const double idle = (now - activeAt) / 1000.;
    const double age = (now - trickAt) / 1000.;
    const bool holding = heldAt >= 0 && now - heldAt >= 410 && !dragging;
    if (sleep > .45 && idle < .1 && now - wakeAt > 1000)
        wakeAt = now;
    const double wake = (now - wakeAt) / 1000.;
    sit = ease(sit, smooth(.66, 1.35, idle), 16, dt);
    // On a stationary wake, let the eyes open before the body uncurls.
    if (wake >= .07 || moving > 0)
        lie = ease(lie, smooth(s.napAfter - 1., s.napAfter - .25, idle), 13, dt);
    sleep = ease(sleep, smooth(s.napAfter - .28, s.napAfter + .22, idle), idle < .1 ? 28 : 12, dt);
    purr = ease(purr, double(holding || (trick == Trick::Purr && age < .70)), 15, dt);
    yarn = ease(yarn, double(dragging), 17, dt);
    loading = ease(loading, double(busy), 13, dt);

    Pose pose;
    pose.time = now / 1000.;
    pose.phase = phase;
    pose.gait = gait;
    pose.run = run;
    pose.sit = sit;
    pose.lie = lie;
    pose.sleep = sleep;
    pose.purr = purr;
    pose.yarn = yarn;
    pose.yarnAngle = yarnAngle;
    pose.loading = loading;
    pose.lookX = lookX;
    pose.lookY = lookY;
    pose.heading = heading;
    pose.headHeading = headHeading;
    pose.tailHeading = tailHeading;
    pose.breath = std::sin(pose.time * 2.65);
    pose.tail = std::sin(pose.time * 3.8) * (1 - sleep);
    pose.blink = pulse(std::fmod(pose.time, 3.7) - 2.68, .081, .11, .23);
    // A click that wakes Pip first opens her eyes. Give a two-paw jump
    // a longer airborne beat before sending both paws towards the target.
    const auto pawAge = [&](qint64 pressed) {
        const bool waking = projected && pressed <= wakeAt && wakeAt - pressed < 100;
        return (now - pressed) / 1000. - (waking ? .12 : 0.);
    };
    const double leftAge = pawAge(leftAt), rightAge = pawAge(rightAt);
    const double hang = projected && leftAt == rightAt ? .075 : 0.;
    pose.left = pulse(leftAge, .09, .148 + hang, .235 + hang);
    pose.right = pulse(rightAge, .09, .148 + hang, .235 + hang);
    pose.leftReach = pulse(leftAge - hang - .08, .125, .20, .36);
    pose.rightReach = pulse(rightAge - hang - .08, .125, .20, .36);
    pose.leftImpact = pulse(leftAge - hang - .19, .035, .075, .21);
    pose.rightImpact = pulse(rightAge - hang - .19, .035, .075, .21);
    pose.side = smooth(0, 1, turn);
    pose.stretch = pulse(wake, .23, .32, .70) * (1 - gait);
    if (trick == Trick::Stretch)
        pose.stretch = std::max(pose.stretch, pulse(age, .32, .60, 1.04));
    if (trick == Trick::Meow)
        pose.meow = pulse(age, .13, .32, .65);
    if (trick == Trick::Roll && now - trickAt < rollDuration) {
        const double duration = rollDuration / 1000.;
        pose.tuck = pulse(age, .12, duration - .12, duration);
        // The two 120 ms ramps together cover the distance of 60 + 60 ms.
        const auto ramp = [](double t) { return t < .12 ? t * t / .24 : t - .06; };
        const double elapsed = age < duration - .12 ? ramp(age) : duration - .12 - ramp(duration - age);
        pose.roll = rollDirection * 360 * elapsed / .48;
    } else if (trick == Trick::Tumble && age < 2.42) {
        pose.roll = 720 * smooth(0, .78, age);
        pose.dizzy = pulse(age - .42, .18, 1.62, 2.);
        pose.fall = pulse(age - .73, .26, 1.22, 1.66);
    }
    const bool animated = gait > 0 || length(velocity) > 1 || (turn > 0 && turn < 1)
        || (age < 1.78 && trick != Trick::None) || pose.dizzy > 0 || pose.tuck > 0 || wake < .75 || pose.blink > 0
        || std::min(leftAge, rightAge) < .45 + hang || heldAt >= 0 || purr > 0 || yarn > 0 || loading > 0
        || (lie > 0 && lie < 1) || (sit > 0 && sit < 1) || (sleep > 0 && sleep < 1);
    Frame frame{QRectF(position, QSizeF(size, size)), pose, animated ? 0 : sleep == 1 ? 66 : 33, {}};
    if (projected) {
        // A trailing tail can reach the right edge of the arrow during
        // a chase. Restore the full resting gap as the stride opens,
        // without feeding that displacement into the spring or heading.
        const double gap = position.x() - pointer.x();
        const double longStride = std::max(pose.run, pose.yarn) * smooth(0, gapOnRight, gap);
        const double advance = std::max(0., arrowWidth - gap) * longStride;
        frame.rect.moveLeft(std::min(position.x() + advance, screen.right() - size));
        frame.padding = stridePadding(frame.rect, pose, pointer, screen);
    }
    return frame;
}
} // namespace Pip
