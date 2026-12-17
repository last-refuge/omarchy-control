#include "featurecli.h"

#include "appcore.h"
#include "featureprovider.h"

#include <QEventLoop>
#include <QJsonDocument>
#include <QTextStream>

namespace {
QJsonObject error(const QString &code, const QString &message, const QJsonObject &data = {}) {
    return {{"ok", false}, {"verified", false}, {"error", QJsonObject{{"code", code}, {"message", message}}}, {"data", data}};
}

// All helper processes are bounded by CommandRunner. This loop is CLI-only.
QVariantMap wait(FeatureProvider &provider, const QString &section) {
    auto report = [&] { return provider.reports().value(section).toMap(); };
    QEventLoop loop;
    QObject::connect(&provider, &FeatureProvider::reportsChanged, &loop, &QEventLoop::quit);
    while (report().value("busy").toBool())
        loop.exec();
    return report();
}
}

QJsonObject FeatureCli::execute(AppCore &core, QStringList args, bool yes) {
    const auto dry = args.removeAll("--dry-run");
    const auto section = args.value(1);
    const bool write = args.size() == 5 && args.at(2) == "set" && section != "rollcall";
    if (args.value(0) != "features" || dry > 1 || (!write && (args.size() != 2 || dry || yes)))
        return error("usage", "Expected features <models|accounts|camera|mv7plus|rollcall> [set <key> <value> [--dry-run] [--yes]].");

    FeatureProvider provider(&core.runner, &core.coordinator, &core.compat);
    if (!provider.reports().contains(section))
        return error("unavailable", "Unknown section or missing Omarchy helper.");
    provider.refresh(section);
    const auto report = wait(provider, section);
    if (report.contains("error"))
        return error("read_unavailable", report.value("error").toString());
    if (!write)
        return {{"ok", true}, {"outcome", "read"}, {"data", QJsonObject::fromVariantMap(report)}};

    const auto plan = QJsonObject::fromVariantMap(provider.plan(section, args.at(3), args.at(4)));
    if (plan.contains("error"))
        return error("refused", plan.value("error").toString());
    if (dry || plan.value("unchanged").toBool())
        return {{"ok", true}, {"verified", false}, {"outcome", dry ? "planned" : "unchanged"}, {"data", plan}};
    if (plan.value("requiresConfirmation").toBool() && !yes)
        return error("confirmation_required", plan.value("consequence").toString() + " Review the plan and pass --yes to proceed.", plan);
    provider.change(section, args.at(3), args.at(4));
    const auto current = wait(provider, section);
    const auto data = QJsonObject::fromVariantMap(current);
    if (current.value("phase") != "committed")
        return error(current.value("phase").toString() == "partial" ? "partial" : "failed",
                     current.value("error", "Could not verify this change.").toString(), data);
    return {{"ok", true}, {"verified", true}, {"outcome", "committed"}, {"data", data}};
}

int FeatureCli::run(AppCore &core, const QStringList &args, bool yes, bool json) {
    const auto result = execute(core, args, yes);
    const bool ok = result.value("ok").toBool();
    if (json || ok)
        QTextStream(stdout) << QJsonDocument(result).toJson(QJsonDocument::Indented);
    else
        QTextStream(stderr) << result.value("error").toObject().value("message").toString() << '\n';
    return ok ? 0 : 1;
}
