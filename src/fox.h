#pragma once

#include "cat.h"
#include <QBrush>
#include <QPainterPath>
#include <QVarLengthArray>

namespace Pip
{
// Parts share a single outline, drawn before any of the coloured fills.
struct FurPart {
    QPainterPath shape;
    QBrush fill;
    double seam = 0;
};
using FurParts = QVarLengthArray<FurPart, 24>;

namespace Fox
{
inline const QColor coat("#ef6928"), cream("#fff1d2"), dark("#362134");

void head(FurParts &parts, const Pose &pose, const QTransform &transform, double face, double run);
void tail(FurParts &parts, const Pose &pose, QPointF hip, double yaw, double trail, double run, double rest);
QBrush leg(QPointF root, QPointF foot, bool near);
}
} // namespace Pip
