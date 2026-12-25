#include "cat.h"
#include <KConfig>
#include <KConfigGroup>

namespace Pip
{
Settings Settings::read()
{
    KConfig file(QStringLiteral("pipcatrc"), KConfig::SimpleConfig);
    KConfigGroup group(&file, QStringLiteral("Cat"));
    Settings s;
    s.coat = qBound(0, group.readEntry("Coat", s.coat), int(CoatCount) - 1);
    s.size = qBound(32, group.readEntry("Size", s.size), 112);
    s.napAfter = qBound(2, group.readEntry("NapAfter", s.napAfter), 60);
    s.hideFullscreen = group.readEntry("HideFullscreen", s.hideFullscreen);
    return s;
}

bool Settings::save() const
{
    KConfig file(QStringLiteral("pipcatrc"), KConfig::SimpleConfig);
    KConfigGroup group(&file, QStringLiteral("Cat"));
    group.writeEntry("Coat", coat);
    group.writeEntry("Size", size);
    group.writeEntry("NapAfter", napAfter);
    group.writeEntry("HideFullscreen", hideFullscreen);
    return file.syncNow();
}
} // namespace Pip
