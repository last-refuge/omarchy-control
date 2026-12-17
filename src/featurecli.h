#pragma once

#include <QJsonObject>
#include <QStringList>

struct AppCore;

namespace FeatureCli {
QJsonObject execute(AppCore &core, QStringList args, bool yes);
int run(AppCore &core, const QStringList &args, bool yes, bool json);
}
