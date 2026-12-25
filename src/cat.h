#pragma once

#include <QImage>
#include <QRectF>

namespace Pip
{
// Coat numbers are saved in pipcatrc.
enum Coat { Calico, Marmalade, Tuxedo, Lilac, Midnight, RedFox, CoatCount };

constexpr bool usesMidnightRig(int coat)
{
    return coat == Midnight || coat == RedFox;
}

struct Settings {
    int coat = Midnight;
    int size = 72;
    int napAfter = 8;
    bool hideFullscreen = true;
    bool operator==(const Settings &) const = default;
    static Settings read();
    bool save() const;
};

enum class Trick { None, Meow, Roll, Tumble, Stretch, Purr, Both };

// Blend weights drive the same joints for the desktop and the playground.
struct Pose {
    double time = 0, phase = 0, gait = 0, run = 0;
    double tail = 0, breath = 0, blink = 0;
    double lookX = 0, lookY = 0;
    // Radians on the ground plane. Zero points towards the viewer.
    double heading = 0, headHeading = 0, tailHeading = 0;
    double sit = 0, lie = 0, sleep = 0, stretch = 0;
    double left = 0, right = 0, meow = 0, purr = 0;
    double leftReach = 0, rightReach = 0;
    double leftImpact = 0, rightImpact = 0;
    double yarn = 0, yarnAngle = 0, loading = 0;
    double roll = 0, tuck = 0, fall = 0, dizzy = 0;
    double side = 0;
};

struct Frame {
    // The tracker uses a fixed square so a change of gait never feeds
    // back into the measured pointer velocity.
    QRectF rect;
    Pose pose;
    // Zero requests the next display frame. Idle animations can run more slowly.
    int delayMs;
    QMarginsF padding;
    QRectF paintRect() const { return rect.marginsAdded(padding); }
    QPointF alignedPosition(qreal scale) const;
    QImage render(int coat, qreal scale) const;
};

class Cat
{
public:
    void button(Qt::MouseButton button, bool pressed, QPointF pos, qint64 now);
    void scroll(double delta, qint64 now);
    void play(Trick trick, qint64 now);
    Frame step(qint64 now, QPointF pointer, QRectF screen, const Settings &settings, bool busy = false);

private:
    void detectShake(QPointF pointer, qint64 now);
    void follow(QPointF pointer, QRectF screen, double size, double dt, bool reset);
    QPointF lastPointer, position, spring, velocity, pressPosition;
    QRectF lastScreen;
    qint64 lastTick = -1, activeAt = 0;
    qint64 leftAt = -1000, rightAt = -1000, heldAt = -1, wakeAt = -2000;
    qint64 trickAt = -2000;
    int rollDirection = 1;
    qint64 rollDuration = 600;
    Trick trick = Trick::None;
    bool dragging = false, onLeft = false;
    bool yarnVertical = false;
    double yarnAngle = 0;
    double turn = 0, arc = 1;
    QPointF bearingVelocity;
    double heading = 0, headHeading = 0, tailHeading = 0, targetHeading = 0;
    double phase = 0, gait = 0, run = 0, sit = 0, lie = 0, sleep = 0;
    double purr = 0, yarn = 0, loading = 0, lookX = 0, lookY = 0;
    // Reversal detection uses the extrema, not the number of input reports.
    QPointF extreme;
    qint64 shakeStart = -1000, lastShake = -2000;
    int direction = 0, reversals = 0;
    double distanceShaken = 0;
};

QImage drawCat(const Pose &pose, int coat, int pixels);
} // namespace Pip
