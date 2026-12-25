#include "overlay.h"
#include <core/inputdevice.h>
#include <cursor.h>
#include <cursorsource.h>
#include <effect/effect.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <input.h>
#include <input_event.h>
#include <input_event_spy.h>
#include <scene/workspacescene.h>

#include <QElapsedTimer>
#include <QTimer>

namespace KWin
{
class PipEffect final : public Effect, public InputEventSpy
{
    Q_OBJECT
public:
    PipEffect()
        : item(effects->scene()->overlayItem())
    {
        item.hide();
        clock.start();
        timer.setSingleShot(true);
        timer.setTimerType(Qt::PreciseTimer);
        connect(&timer, &QTimer::timeout, this, [this] {
            if (pending)
                advance(); // The old output may have disappeared before its next frame.
            else
                wake();
        });
        item.frameReady = [this] {
            if (pending)
                advance();
        };
        auto cursors = Cursors::self();
        connect(cursors, &Cursors::positionChanged, this, &PipEffect::wake);
        connect(cursors, &Cursors::currentCursorChanged, this, &PipEffect::refresh);
        connect(cursors, &Cursors::hiddenChanged, this, &PipEffect::refresh);
        connect(cursors->mouse(), &Cursor::cursorChanged, this, &PipEffect::refresh);
        connect(effects, &EffectsHandler::screenLockingChanged, this, &PipEffect::refresh);
        connect(effects, &EffectsHandler::colorPickerActiveChanged, this, &PipEffect::refresh);
        connect(effects, &EffectsHandler::virtualScreenGeometryChanged, this, &PipEffect::wake);
        connect(effects, &EffectsHandler::screenAdded, this, &PipEffect::wake);
        connect(effects, &EffectsHandler::screenRemoved, this, &PipEffect::wake);
        connect(effects, &EffectsHandler::windowActivated, this, &PipEffect::watchWindow);
        watchWindow(effects->activeWindow());
        input()->installInputEventSpy(this);
        reconfigure(ReconfigureAll);
    }

    bool isActive() const override { return item.isVisible(); }

    void reconfigure(ReconfigureFlags) override
    {
        settings = Pip::Settings::read();
        refresh();
    }

private:
    void watchWindow(EffectWindow *window)
    {
        disconnect(fullscreenChange);
        if (window)
            fullscreenChange = connect(window, &EffectWindow::windowFullScreenChanged, this, &PipEffect::refresh);
        wake();
    }

    void pointerButton(PointerButtonEvent *event) override
    {
        if (!item.isVisible())
            return;
        item.cat.button(
            event->button, event->state == PointerButtonState::Pressed, event->position, clock.elapsed());
        wake();
    }

    void pointerAxis(PointerAxisEvent *event) override
    {
        if (item.isVisible() && event->orientation == Qt::Vertical && event->delta) {
            item.cat.scroll(event->delta, clock.elapsed());
            wake();
        }
    }

    void swipeGestureBegin(PointerSwipeGestureBeginEvent *event) override
    {
        if (item.isVisible() && event->fingerCount == 3) {
            item.cat.play(Pip::Trick::Both, clock.elapsed());
            wake();
        }
    }

    void pinchGestureBegin(PointerPinchGestureBeginEvent *event) override
    {
        if (item.isVisible() && event->fingerCount == 2) {
            item.cat.play(Pip::Trick::Meow, clock.elapsed());
            wake();
        }
    }

    // One animation update per output frame, regardless of the mouse report rate.
    void wake()
    {
        if (pending)
            return;
        pending = true;
        if (item.isVisible()) {
            timer.start(50);
            item.scheduleFrame();
        } else {
            timer.start(0);
        }
    }

    bool canShow() const
    {
        auto cursors = Cursors::self();
        auto mouse = cursors->mouse();
        return !effects->isScreenLocked() && !effects->isColorPickerActive() && !cursors->isCursorHidden()
            && cursors->currentCursor() == mouse && mouse && mouse->source() && !mouse->source()->isBlank();
    }

    void hide()
    {
        pending = false;
        timer.stop();
        item.hide();
    }

    void refresh()
    {
        if (canShow())
            wake();
        else
            hide();
    }

    void advance()
    {
        pending = false;
        if (!canShow() || effects->screens().isEmpty()) {
            hide();
            return;
        }
        const QPointF pos = effects->cursorPos();
        auto output = effects->screenAt({qFloor(pos.x()), qFloor(pos.y())});
        auto window = effects->activeWindow();
        if (!output || output->geometry().isEmpty()
            || (settings.hideFullscreen && window && window->isFullScreen() && window->screen() == output)) {
            hide();
            return;
        }

        // Some applications supply their own cursor image instead of a named shape.
        auto shape = qobject_cast<ShapeCursorSource *>(Cursors::self()->mouse()->source());
        const auto name = shape ? shape->shape() : QByteArray();
        const bool busy = name == "wait" || name == "watch" || name == "progress" || name == "left_ptr_watch";
        // A zero timer requests the next frame after the current paint has completed.
        timer.start(
            item.advance(clock.elapsed(), pos, QRect(output->geometry()), output->scale(), settings, busy));
    }

    bool pending = false;
    Pip::Overlay item;
    Pip::Settings settings;
    QMetaObject::Connection fullscreenChange;
    QElapsedTimer clock;
    QTimer timer;
};

KWIN_EFFECT_FACTORY(PipEffect, "metadata.json")
} // namespace KWin
#include "effect.moc"
