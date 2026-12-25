#include "panel.h"
#include <KCModule>
#include <KPluginFactory>
#include <QVBoxLayout>

class PipConfig final : public KCModule
{
    Q_OBJECT
public:
    PipConfig(QObject *parent, const KPluginMetaData &data)
        : KCModule(qobject_cast<QWidget *>(parent), data)
    {
        auto layout = new QVBoxLayout(widget());
        panel = new Pip::Panel(widget());
        layout->addWidget(panel);
        connect(panel, &Pip::Panel::changed, this, &PipConfig::updateStatus);
        load();
    }
    void load() override
    {
        saved = Pip::Settings::read();
        panel->setSettings(saved);
        updateStatus();
    }
    void defaults() override { panel->setSettings({}); }
    void save() override
    {
        if (panel->save())
            load();
    }

private:
    void updateStatus()
    {
        setNeedsSave(panel->settings() != saved);
        setRepresentsDefaults(panel->settings() == Pip::Settings{});
    }
    Pip::Panel *panel;
    Pip::Settings saved;
};
K_PLUGIN_CLASS(PipConfig)
#include "kcm.moc"
