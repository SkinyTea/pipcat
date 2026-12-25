#include "panel.h"
#include "playground.h"
#include <QScreen>
#include <QPushButton>

#include <QCheckBox>
#include <QComboBox>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QElapsedTimer>
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

namespace Pip
{
class Playground final : public QWidget
{
public:
    Settings options;
    int slowdown = 1;
    explicit Playground(QWidget *parent)
        : QWidget(parent)
    {
        setMouseTracking(true);
        setMinimumSize(390, 195);
        timer.setTimerType(Qt::PreciseTimer);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        clock.start();
        timer.setSingleShot(true);
        connect(&timer, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    }

    void replay(int index)
    {
        demo = Demo(index);
        cat = {};
        example = {};
        clock.restart();
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        drawMeadow(p, rect());
        const QPointF target = inside
            ? pointer
            : QPointF((width() - options.size) / 2. - 22, height() * .78 - options.size * .74 - 8);
        const auto now = clock.elapsed();
        const auto frame = demo == Demo::Pointer ? cat.step(now, target, rect(), options)
                                                 : example.frame(demo, now / slowdown, rect(), options);
        const qreal scale = devicePixelRatioF();
        p.drawImage(QRectF(frame.alignedPosition(scale), frame.paintRect().size()), frame.render(options.coat, scale));
        if (demo != Demo::Pointer) {
            p.setRenderHint(QPainter::Antialiasing);
            p.translate(example.pointer);
            p.setPen(QPen(Qt::white, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(QColor("#302d40"));
            p.drawPolygon(QPolygonF{{0, 0}, {0, 19}, {5, 14}, {9, 23}, {13, 21}, {9, 13}, {16, 13}});
        }
        // Preview widgets don't get KWin's prepareFrame callback.
        const int interval = qBound(4, qRound(1000. / std::max(60., screen()->refreshRate())), 16);
        timer.start(demo == Demo::Pointer && frame.delayMs ? frame.delayMs : interval);
    }
    void hideEvent(QHideEvent *) override { timer.stop(); }
    void mouseMoveEvent(QMouseEvent *e) override { mouseMoveAt(e->position()); }
    void mouseMoveAt(QPointF pos)
    {
        pointer = pos;
        inside = true;
        update();
    }
    void leaveEvent(QEvent *) override
    {
        inside = false;
        update();
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        cat.button(e->button(), true, e->position(), clock.elapsed());
        mouseMoveEvent(e);
    }

    void mouseReleaseEvent(QMouseEvent *e) override
    {
        cat.button(e->button(), false, e->position(), clock.elapsed());
        update();
    }
    void mouseDoubleClickEvent(QMouseEvent *e) override { mousePressEvent(e); }
    void wheelEvent(QWheelEvent *e) override
    {
        const auto delta = e->pixelDelta().y() ? e->pixelDelta().y() : e->angleDelta().y();
        if (demo == Demo::Pointer && delta) {
            cat.scroll(-delta, clock.elapsed());
            mouseMoveAt(e->position());
            e->accept();
        } else {
            e->ignore();
        }
    }

private:
    Demo demo = Demo::Pointer;
    Example example;
    QPointF pointer;
    bool inside = false;
    Cat cat;
    QElapsedTimer clock;
    QTimer timer;
};

Panel::Panel(QWidget *parent)
    : QWidget(parent)
{
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);
    playground = new Playground(this);
    layout->addWidget(playground, 1);
    auto actions = new QHBoxLayout;
    auto demos = new QComboBox(this);
    demos->setAccessibleName(tr("Animation preview"));
    demos->addItems({tr("Follow my pointer"), tr("Walk"), tr("Run"), tr("Paw taps"), tr("Purr"), tr("Drag yarn"),
        tr("Loading"), tr("Meow"), tr("Roll"), tr("Spin and fall"), tr("Stretch"), tr("Rest and wake up")});
    auto speed = new QComboBox(this);
    speed->setAccessibleName(tr("Playback speed"));
    speed->addItems({tr("1×"), tr("0.5×"), tr("0.25×")});
    speed->setEnabled(false);
    connect(speed, &QComboBox::currentIndexChanged, this, [this, demos](int i) {
        playground->slowdown = i == 2 ? 4 : i == 1 ? 2 : 1;
        playground->replay(demos->currentIndex());
    });
    auto replay = new QPushButton(tr("Replay"), this);
    replay->setEnabled(false);
    replay->setAutoDefault(false);
    actions->addWidget(demos, 1);
    actions->addWidget(speed);
    actions->addWidget(replay);
    layout->addLayout(actions);
    auto hint = new QLabel(this);
    const QStringList hints{tr("Move, click, hold, drag, scroll or shake the pointer over the hills."),
        tr("Move slowly to walk."), tr("Move quickly to run."), tr("Try left, right and middle clicks."),
        tr("Shake gently or hold the left button still."),
        tr("Drag slowly, pause, then drag faster with the left button down."),
        tr("Pip reacts to named wait and progress cursors."), tr("Double-click or use a two-finger pinch."),
        tr("Scroll up or down."), tr("Shake quickly with wider movements."),
        tr("Wake Pip with a single tap."), tr("This preview uses a shorter nap delay.")};
    hint->setText(hints.front());
    connect(demos, &QComboBox::currentIndexChanged, this, [this, replay, speed, hint, hints](int i) {
        if (i < 0 || i >= hints.size())
            return;
        hint->setText(hints.at(i));
        replay->setEnabled(i != 0);
        speed->setEnabled(i != 0);
        playground->replay(i);
    });
    connect(replay, &QPushButton::clicked, this, [this, demos] { playground->replay(demos->currentIndex()); });
    hint->setAlignment(Qt::AlignCenter);
    hint->setWordWrap(true);
    layout->addWidget(hint);
    auto form = new QFormLayout;
    form->setVerticalSpacing(10);
    layout->addLayout(form);

    coat = new QComboBox(this);
    coat->setObjectName("coat");
    coat->addItems({tr("Calico"), tr("Marmalade"), tr("Tuxedo"), tr("Lilac"), tr("Midnight"), tr("Red Fox")});
    coat->setIconSize({28, 28});
    for (int i = 0; i < CoatCount; ++i)
        coat->setItemIcon(i, QIcon(QPixmap::fromImage(drawCat({}, i, 56))));
    connect(coat, &QComboBox::currentIndexChanged, this, [this, demos](int index) {
        demos->setItemText(int(Demo::Purr), index == RedFox ? tr("Hearts") : tr("Purr"));
        demos->setItemText(int(Demo::Meow), index == RedFox ? tr("Yip") : tr("Meow"));
    });
    form->addRow(tr("&Coat"), coat);

    sizeSlider = new QSlider(Qt::Horizontal, this);
    sizeSlider->setRange(32, 112);
    auto sizeLabel = new QLabel(this);
    auto sizeRow = new QHBoxLayout;
    sizeRow->addWidget(sizeSlider);
    sizeRow->addWidget(sizeLabel);
    sizeSlider->setAccessibleName(tr("Companion size"));
    form->addRow(tr("Size"), sizeRow);
    nap = new QSpinBox(this);
    nap->setRange(2, 60);
    nap->setSuffix(tr(" seconds"));
    form->addRow(tr("&Nap after"), nap);
    fullscreen = new QCheckBox(tr("Hide over fullscreen apps"), this);
    form->addRow(QString(), fullscreen);

    auto sync = [this, sizeLabel] {
        playground->options = settings();
        playground->update();
        sizeLabel->setText(tr("%1 px").arg(sizeSlider->value()));
        Q_EMIT changed();
    };
    connect(coat, &QComboBox::currentIndexChanged, this, sync);
    connect(sizeSlider, &QSlider::valueChanged, this, sync);
    connect(nap, &QSpinBox::valueChanged, this, sync);
    connect(fullscreen, &QCheckBox::toggled, this, sync);
    setSettings({});
}

Settings Panel::settings() const
{
    return {coat->currentIndex(), sizeSlider->value(), nap->value(), fullscreen->isChecked()};
}

void Panel::setSettings(const Settings &s)
{
    coat->setCurrentIndex(s.coat);
    sizeSlider->setValue(s.size);
    nap->setValue(s.napAfter);
    fullscreen->setChecked(s.hideFullscreen);
}

bool Panel::save()
{
    if (!settings().save()) {
        QMessageBox::warning(this, tr("Pip the Cat"), tr("Could not save your settings to pipcatrc."));
        return false;
    }
    auto request = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"), QStringLiteral("/Effects"),
        QStringLiteral("org.kde.kwin.Effects"), QStringLiteral("reconfigureEffect"));
    request << QStringLiteral("pipcat");
    QDBusConnection::sessionBus().send(request);
    return true;
}
} // namespace Pip
