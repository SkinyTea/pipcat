#include "panel.h"
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QVBoxLayout>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QDialog window;
    window.setWindowTitle(QObject::tr("Pip the Cat"));
    window.setWindowIcon(QIcon(QPixmap::fromImage(Pip::drawCat({}, Pip::Midnight, 96))));
    auto layout = new QVBoxLayout(&window);
    layout->setContentsMargins(18, 18, 18, 16);
    layout->setSpacing(18);
    auto panel = new Pip::Panel(&window);
    panel->setSettings(Pip::Settings::read());
    layout->addWidget(panel);
    auto buttons = new QDialogButtonBox(
        QDialogButtonBox::RestoreDefaults | QDialogButtonBox::Save | QDialogButtonBox::Cancel, &window);
    layout->addWidget(buttons);
    QObject::connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, panel,
        [panel] { panel->setSettings({}); });
    QObject::connect(buttons, &QDialogButtonBox::accepted, &window, [panel, &window] {
        if (panel->save())
            window.accept();
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &window, &QDialog::reject);
    window.resize(540, 550);
    window.show();
    return app.exec();
}
