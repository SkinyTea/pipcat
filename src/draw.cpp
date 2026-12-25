#include "cat.h"
#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <cmath>

namespace Pip
{
namespace
{
struct Fur {
    QColor left, right, back, tip;
};
const Fur coats[] = {
    {"#535067", "#ffae58", "#ffb363", "#514b62"},
    {"#ffa654", "#ffac5c", "#ffb961", "#dc7540"},
    {"#49465e", "#49465e", "#49465e", "#fff7eb"},
    {"#a29ae6", "#c7b3ff", "#baa3f8", "#7767b6"},
};

const QColor ink("#352c40"), cream("#fff9ee"), blush("#ff9597");
const QPen outline(ink, 3.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);

void stroke(QPainter &p, const QPainterPath &path, QColor color, double width)
{
    p.strokePath(path, QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
}

void tail(QPainter &p, const Fur &fur, const Pose &pose, double facing, double hip)
{
    // The base follows the spine and the tip follows a little later.
    const double bend = -facing;
    const double wave = pose.tail * (1 - pose.run) + pose.run * std::sin(pose.phase - 1.2);
    const double height = 37 + 13 * pose.gait + 21 * pose.lie + 6 * wave;
    QPainterPath curl({50 + bend * 12, hip + 8});
    curl.cubicTo(50 + bend * 34, hip + 16, 50 + bend * 39, height + 18, 50 + bend * 37, height + 7);
    curl.cubicTo(
        50 + bend * 35, height, 50 + bend * (26 + wave * 4), height + 1, 50 + bend * (29 + wave * 6), height - 8);
    stroke(p, curl, ink, 15);
    stroke(p, curl, fur.back, 8);
    QPainterPath tip(curl.pointAtPercent(.71));
    tip.lineTo(curl.pointAtPercent(.85));
    tip.lineTo(curl.currentPosition());
    stroke(p, tip, fur.tip, 8);
}

void face(QPainter &p, const Fur &fur, const Pose &pose, double facing)
{
    const double happy = std::max({pose.left, pose.right, pose.purr, pose.stretch, pose.meow});
    const double twitch = std::pow(std::max(0., std::sin(pose.time * 2.4)), 20) * (1 - pose.sleep);
    const double ear = 4 * pose.run + 3 * twitch + 4 * pose.lie;
    QPainterPath head({14, 38});
    head.cubicTo(14, 29, 13 - ear, 14 + ear, 17 - ear, 13 + ear);
    head.cubicTo(21 - ear, 11 + ear, 33, 22, 35, 23);
    head.quadTo(43, 21, 51, 23);
    head.cubicTo(55, 20, 66 + ear, 10 + ear, 70 + ear, 13 + ear);
    head.cubicTo(73 + ear, 15 + ear, 73, 31, 72, 38);
    head.cubicTo(84, 65, 63, 70, 43, 70);
    head.cubicTo(21, 70, 2, 64, 14, 38);
    head.closeSubpath();
    p.fillPath(head, cream);
    p.save();
    p.setClipPath(head);
    QPainterPath mask({5, 49});
    mask.cubicTo(25, 45, 37, 38, 40, 20);
    mask.lineTo(42, 6);
    mask.lineTo(3, 5);
    mask.closeSubpath();
    p.fillPath(mask, fur.left);
    mask = QPainterPath({45, 18});
    mask.cubicTo(48, 34, 55, 44, 80, 46);
    mask.lineTo(80, 6);
    mask.lineTo(47, 6);
    mask.closeSubpath();
    p.fillPath(mask, fur.right);
    p.restore();
    p.strokePath(head, outline);

    for (int side : {-1, 1}) {
        p.save();
        if (side > 0) {
            p.translate(86, 0);
            p.scale(-1, 1);
        }
        QPainterPath inner({20 - ear * .65, 22 + ear * .65});
        inner.quadTo(21 - ear * .65, 20 + ear * .65, 29, 28);
        inner.quadTo(25, 29, 20, 34);
        inner.quadTo(19 - ear * .4, 28, 20 - ear * .65, 22 + ear * .65);
        p.fillPath(inner, QColor("#ffafaf"));
        p.setPen(Qt::NoPen);
        p.setBrush(blush);
        p.drawEllipse(QPointF(21, 55), 5, 2.8);
        p.setPen(QPen(ink, 2.6, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(5, 50, 14, 52);
        p.drawLine(6, 60, 14, 58);
        p.restore();

        const double x = 43 + facing * 3.2 + side * 13 + pose.lookX * 2;
        const double y = 48 + pose.lookY * 2.6 - pose.loading * 3;
        const double blink = std::max({pose.blink, pose.sleep, happy, pose.fall});
        const double open = 1 - blink;
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        p.drawEllipse(QPointF(x, y), 4.3, (5.6 + pose.run) * open);
        p.setBrush(Qt::white);
        p.drawEllipse(QPointF(x - 1.15, y - 1.7 * open), 1.45 * open, 1.5 * open);
        QPainterPath lid({x - 4.5 * blink, y});
        lid.quadTo(x, y + blink * (5 - happy * 11), x + 4.5 * blink, y);
        if (blink > .05)
            stroke(p, lid, ink, 3.5 * blink);
    }
    p.translate(3 + 3.2 * facing + pose.lookX * 2, pose.lookY * 1.8);
    QPainterPath smile({34, 56});
    smile.cubicTo(35, 59, 39, 58, 40, 55);
    smile.cubicTo(41, 58, 45, 59, 46, 56);
    if (happy > .05) {
        p.setPen(QPen(ink, 2));
        p.setBrush(blush);
        p.drawEllipse(QPointF(40, 56.5 + 2.5 * happy), 3.4 * happy + pose.meow, 3.5 * happy + 2.7 * pose.meow);
    }
    stroke(p, smile, ink, 2.45);
    p.setBrush(QColor("#b85a63"));
    p.setPen(Qt::NoPen);
    p.drawEllipse(QPointF(40, 53), 2.7, 1.95);
}

void paw(QPainter &p, QPointF pos, double amount)
{
    p.save();
    p.translate(pos);
    p.setPen(outline);
    p.setBrush(cream);
    p.drawEllipse(QPointF(0, 0), 8 + 2 * amount, 6.6 + 4.5 * amount);
    if (amount > .05) {
        p.scale(amount, amount);
        p.setPen(Qt::NoPen);
        p.setBrush(blush);
        p.drawEllipse(QPointF(0, 2.5), 4.4, 3.6);
        for (int i = -1; i <= 1; ++i)
            p.drawEllipse(QPointF(i * 4.6, -4 + std::abs(i) * 1.5), 1.8, 2.1);
    }
    p.restore();
}

void snooze(QPainter &p, double breath)
{
    p.save();
    p.translate(73, 19 - breath * 3);
    p.rotate(10);
    QPainterPath z({-6, -6});
    z.lineTo(5, -6);
    z.lineTo(-5, 6);
    z.lineTo(6, 6);
    stroke(p, z, cream, 7);
    stroke(p, z, "#664d9c", 3.9);
    p.restore();
}
void yarn(QPainter &p, const Pose &pose)
{
    const QPointF ball(21, 78);
    p.save();
    p.setOpacity(pose.yarn);
    QPainterPath string(ball);
    string.cubicTo(12, 57, 8, 84, 5, 65);
    stroke(p, string, ink, 3);
    p.translate(ball);
    p.scale(pose.yarn, pose.yarn);
    p.rotate(qRadiansToDegrees(pose.yarnAngle));
    p.setBrush(QColor("#fb739c"));
    p.setPen(outline);
    p.drawEllipse(QPointF(), 12, 12);
    p.setPen(QPen(QColor("#ffced6"), 2, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(-9, 0, 3, -9);
    p.drawLine(-8, 5, 8, -6);
    p.drawLine(-1, 9, 9, 2);
    p.restore();
}

void accents(QPainter &p, const Pose &pose)
{
    if (pose.sleep > .01) {
        p.save();
        p.setOpacity(pose.sleep);
        snooze(p, pose.breath);
        p.restore();
    }
    if (pose.meow > .01) {
        p.save();
        p.translate(82, 50);
        p.scale(pose.meow, pose.meow);
        for (int i : {-1, 0, 1}) {
            QPainterPath line({3., i * 4.});
            line.lineTo(12., i * 9.);
            stroke(p, line, cream, 6);
            stroke(p, line, ink, 3);
        }
        p.restore();
    }
    if (pose.purr > .01) {
        p.save();
        p.translate(80 + 4 * pose.breath, 19 - 4 * pose.tail);
        p.scale(pose.purr, pose.purr);
        QPainterPath heart({0, 10});
        heart.cubicTo(-22, -4, -7, -15, 0, -6);
        heart.cubicTo(7, -15, 22, -4, 0, 10);
        p.fillPath(heart, QColor("#ff6b92"));
        stroke(p, heart, cream, 2.7);
        p.restore();
    }
    const double dots = std::max(pose.loading, pose.fall);
    if (dots > .01) {
        p.save();
        p.setOpacity(dots);
        for (int i = 0; i < 3; i++) {
            const double a = pose.time * 6 + i * 2.0944;
            p.setPen(QPen(ink, 2.2));
            p.setBrush(QColor(i == 1 ? "#ff96b0" : "#ffd86b"));
            p.drawEllipse(QPointF(50 + 21 * std::cos(a), 13 + 6 * std::sin(a)), 4.5, 4.5);
        }
        p.restore();
    }
}

// Stagger hip and shoulder beats. Each foot stays low through its stance,
// then lifts through an arc with a bent elbow on its return.
enum class Layer { Hind, Front, Paws };
void legs(QPainter &p, const Pose &pose, const Fur &fur, double facing, double hip, Layer layer)
{
    const bool rear = layer == Layer::Hind;
    const double reach = 6 * pose.gait + 5 * pose.run;
    for (int side : {-1, 1}) {
        const double beat = pose.phase + (side < 0 ? 3.14159 : 0) + (rear ? 2.45 : 0);
        const double tap = side < 0 ? pose.left : pose.right;
        const double lift = std::max(0., std::sin(beat));
        const double x = 50 + side * (11 - 4 * pose.gait) + facing * (rear ? -17 : 11) * pose.gait;
        const double y = hip + (rear ? 1 : 5);
        const double extension = rear ? 0 : pose.stretch * 10;
        QPointF foot(x + facing * (reach * std::cos(beat) + extension) + side * tap * 8,
            84 - (8 * pose.gait + 6 * pose.run) * lift - 25 * tap - 5 * pose.run);
        if (rear) {
            foot.setX(std::clamp(foot.x(), 11., 89.));
            foot.setY(foot.y() + 1 + 25 * tap);
        }
        if (layer == Layer::Paws) {
            paw(p, foot, tap);
            continue;
        }
        if (rear && pose.gait < .01)
            continue;
        QPainterPath limb({x, y});
        limb.quadTo(x - facing * (rear ? -6 : 5), (y + foot.y()) * .5, foot.x(), foot.y());
        p.save();
        if (rear)
            p.setOpacity(pose.gait);
        stroke(p, limb, ink, 14);
        stroke(p, limb, rear ? fur.back : cream, 8);
        if (rear) {
            p.setPen(outline);
            p.setBrush(fur.back);
            p.drawEllipse(foot, 6.8, 5.9);
        }
        p.restore();
    }
}
} // namespace

QImage drawMidnight(const Pose &pose, int coat, QSize canvas, QPointF offset, qreal leftPad);

static QImage renderCat(const Pose &pose, int coat, QSize canvas, QPointF offset, qreal leftPad)
{
    if (usesMidnightRig(coat))
        return drawMidnight(pose, coat, canvas, offset, leftPad);
    const int pixels = canvas.height();
    QImage image(pixels, pixels, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(offset);
    p.scale(pixels / 100., pixels / 100.);
    const auto &fur = coats[coat];
    const double stride = pose.gait * std::sin(pose.phase);
    const double hop = std::max(pose.left, pose.right) * 4
        + (1 - std::cos(2 * pose.phase)) * (1.3 * pose.gait + 1.8 * pose.run);
    const double facing = std::clamp(
        pose.lookX * 1.7 + (pose.side * 1.66 - .83) * (1 - pose.gait) + pose.purr * std::sin(pose.time * 5), -1.,
        1.);
    const double lie = std::max(pose.lie, pose.fall);
    const double hip = 64 + 6 * pose.sit + 6 * lie - pose.stretch * 8 - hop;
    const double tuck = std::abs(std::sin(pose.roll * .0174533));
    p.save();
    p.translate(50, 50 + 10 * pose.fall - tuck * 4);
    p.rotate(pose.roll + pose.fall * 72);
    p.scale(.9 - .18 * tuck - .17 * pose.fall, .91 - .18 * tuck - .17 * pose.fall);
    p.translate(-50, -50);
    tail(p, fur, pose, facing, hip);
    legs(p, pose, fur, facing, hip, Layer::Hind);
    p.setPen(outline);
    p.setBrush(fur.back);
    p.drawEllipse(QPointF(50, hip), 25 + pose.gait * 6 + pose.lie * 6, 19 - 3 * pose.run - lie * 4);
    p.setPen(Qt::NoPen);
    p.setBrush(cream);
    p.drawEllipse(QPointF(50 + 4 * facing, hip + 3), 16, 13);
    legs(p, pose, fur, facing, hip, Layer::Front);
    p.save();
    p.translate(50 + facing * (5 + 10 * pose.gait + 3 * pose.stretch),
        42 + pose.sit * 5 + lie * 16 + pose.breath * 1.65 + pose.stretch * 11 + pose.run * 6 + pose.lookY * 3
            + pose.loading * 6 - hop);
    p.rotate(6 * (pose.left - pose.right) + 2.8 * stride + 7 * facing * lie + 5 * pose.purr * pose.tail);
    p.scale(1 - pose.gait * .21, 1 - pose.gait * .19 - lie * .16);
    p.translate(-43, -45);
    face(p, fur, pose, facing);
    p.restore();
    legs(p, pose, fur, facing, hip, Layer::Paws);
    p.restore();
    if (pose.yarn > .001)
        yarn(p, pose);
    accents(p, pose);
    p.end();

    // A thin warm rim keeps the ears, feet and whiskers legible on dark windows.
    QImage result(image.size(), image.format());
    result.fill(Qt::transparent);
    QPainter rim(&result);
    const int radius = std::max(1, qRound(pixels * .014));
    for (QPoint d : {QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1)})
        rim.drawImage(d * radius, image);
    rim.setCompositionMode(QPainter::CompositionMode_SourceIn);
    rim.fillRect(result.rect(), QColor(255, 247, 235, 215));
    rim.setCompositionMode(QPainter::CompositionMode_DestinationOver);
    rim.setRenderHint(QPainter::Antialiasing);
    rim.setPen(Qt::NoPen);
    rim.setBrush(QColor(39, 25, 58, 58));
    rim.drawEllipse(QPointF(pixels * .5, pixels * .90), pixels * (.33 - hop * .01), pixels * .04);
    rim.setCompositionMode(QPainter::CompositionMode_SourceOver);
    rim.drawImage(0, 0, image);
    rim.end();
    return result;
}

QImage drawCat(const Pose &pose, int coat, int pixels)
{
    return renderCat(pose, coat, {pixels, pixels}, {}, 0);
}

QPointF Frame::alignedPosition(qreal scale) const
{
    return QPointF((paintRect().topLeft() * scale).toPoint()) / scale;
}

QImage Frame::render(int coat, qreal scale) const
{
    // Keep the texture aligned with device pixels and paint the fractional
    // remainder into the artwork so slow travel doesn't step a pixel at a time.
    const QRectF bounds = paintRect();
    const QPointF offset = (bounds.topLeft() - alignedPosition(scale)) * scale;
    const QSize canvas(qCeil(bounds.width() * scale), qCeil(bounds.height() * scale));
    return renderCat(pose, coat, canvas, offset, padding.left() * scale);
}
} // namespace Pip
