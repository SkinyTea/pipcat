#pragma once

#include "cat.h"
#include <QPainter>

namespace Pip
{
enum class Demo { Pointer, Walk, Run, Paws, Purr, Yarn, Busy, Meow, Roll, Tumble, Stretch, Rest };

void drawMeadow(QPainter &p, const QRectF &bounds);

// Uses the desktop's real inputs and motion model. Timings are local to the preview.
class Example
{
public:
    Frame frame(Demo action, qint64 now, QRectF bounds, Settings options);
    QPointF pointer;

private:
    Cat cat;
    qint64 last = -1;
};
} // namespace Pip
