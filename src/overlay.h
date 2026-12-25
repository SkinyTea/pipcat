#pragma once

#include "cat.h"
#include <scene/imageitem.h>
#include <functional>

namespace Pip
{
// A scene item has no window or input region. KWin handles damage and scaling.
class Overlay final : public KWin::ImageItem
{
public:
    using ImageItem::ImageItem;
    Cat cat;
    std::function<void()> frameReady;

    void hide()
    {
        setVisible(false);
        cat = {};
    }

    int advance(qint64 now, QPointF pos, QRectF screen, qreal scale, const Settings &settings, bool busy = false)
    {
        const auto frame = cat.step(now, pos, screen, settings, busy);
        setPosition(frame.alignedPosition(scale));
        setSize(frame.paintRect().size());
        setImage(frame.render(settings.coat, scale));
        setVisible(true);
        return frame.delayMs;
    }

protected:
    void handlePrepareFrame(KWin::SceneView *, std::chrono::nanoseconds) override
    {
        if (frameReady)
            frameReady();
    }
};
} // namespace Pip
