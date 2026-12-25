#pragma once

#include "cat.h"
#include <QWidget>

class QCheckBox;
class QComboBox;
class QSlider;
class QSpinBox;

namespace Pip
{
class Playground;

class Panel : public QWidget
{
    Q_OBJECT
public:
    explicit Panel(QWidget *parent = nullptr);
    Settings settings() const;
    void setSettings(const Settings &settings);
    bool save();

Q_SIGNALS:
    void changed();

private:
    Playground *playground;
    QComboBox *coat;
    QSlider *sizeSlider;
    QSpinBox *nap;
    QCheckBox *fullscreen;
};
} // namespace Pip
