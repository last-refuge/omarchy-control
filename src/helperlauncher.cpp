#include "helperlauncher.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>

#include "compat.h"
#include "fileops.h"
#include "settingsengine.h"
#include <QJsonArray>
#include <QRegularExpression>

HelperLauncher::HelperLauncher(CommandRunner *runner, Capabilities *capabilities, QObject *parent)
    : QObject(parent), m_runner(runner), m_capabilities(capabilities) {}

QStringList HelperLauncher::resolve(const QJsonObject &launch, const Env &env, bool hasUwsm) {
    const QString kind = launch.value("kind").toString();
    QStringList argv;
    if (kind == QLatin1String("terminal")) {
        // This wrapper interprets its argument as a command line, so only the
        // static strings in the reviewed catalog ever reach it.
        argv << "omarchy-launch-floating-terminal-with-presentation" << launch.value("command").toString();
    } else if (kind == QLatin1String("shell")) {
        argv << "bash" << "-c" << launch.value("command").toString();
    } else if (kind == QLatin1String("exec")) {
        for (const auto &part : launch.value("argv").toArray())
            argv << env.expand(part.toString());
    } else if (kind == QLatin1String("app")) {
        if (hasUwsm)
            argv << "uwsm-app" << "--";
        for (const auto &part : launch.value("argv").toArray())
            argv << part.toString();
    } else if (kind == QLatin1String("panel")) {
        argv << "omarchy" << "shell" << "shell" << launch.value("verb").toString("toggle") << launch.value("target").toString();
        if (launch.contains("arg"))
            argv << launch.value("arg").toString();
    } else if (kind == QLatin1String("config")) {
        // The dedicated config launcher was removed in 4.6. Keep the path
        // as one argument, including spaces in user configuration directories.
        const QString file = env.expand(launch.value("file").toString());
        if (env.findExecutable("omarchy-launch-config-editor").isEmpty() && !env.findExecutable("omarchy-launch-editor").isEmpty())
            argv << "omarchy-launch-editor" << file;
        else
            argv << "omarchy" << "launch" << "config" << "editor" << file;
    } else if (kind == QLatin1String("url")) {
        argv << "omarchy" << "launch" << "webapp" << launch.value("url").toString();
    }
    return argv;
}

QString HelperLauncher::dockResetPreview(const Env &env, QString *error) {
    const QString stock = env.omarchyPath + "/config/omarchy/shell.json";
    const QString local = env.configHome + "/omarchy/shell.json";
    auto read = [](const QString &path) {
        QFile file(path);
        if (!QFileInfo(path).isFile() || !file.open(QIODevice::ReadOnly) || file.size() > 1024 * 1024)
            return QJsonObject{};
        return QJsonDocument::fromJson(file.readAll()).object();
    };
    const auto defaults = read(stock).value("dock").toObject();
    const auto config = QFileInfo::exists(local) ? read(local) : read(stock);
    if (config.isEmpty() || QFileInfo(local).isSymLink() || QFileInfo(env.configHome + "/omarchy").isSymLink()
        || !defaults.value("pinned").isArray() || (config.contains("dock") && !config.value("dock").isObject())) {
        *error = tr("The current dock or its defaults could not be read safely. Review shell.json before resetting.");
        return {};
    }
    if (env.enforceCompat) {
        QByteArray source;
        if (!FileOps::readFile(env.findExecutable("omarchy-refresh-dock"), &source)
            || !Compat(env).reviewedSource("omarchy-refresh-dock", source)) {
            *error = tr("The dock reset helper has changed since review.");
            return {};
        }
    }
    const auto edge = defaults.value("position").toString("bottom");
    if (edge == config.value("bar").toObject().value("position").toString("top")
        && !QFileInfo::exists(env.stateHome + "/omarchy/toggles/bar-off")) {
        *error = tr("Move the bar away from the default dock edge before resetting.");
        return {};
    }
    const auto current = config.value("dock").toObject();
    QStringList pins;
    for (const auto &pin : defaults.value("pinned").toArray())
        pins << pin.toString();
    return tr("Replace the dock at %1 and its %2 pins? The new dock uses %3, visibility %4 and background %5. Default pins include %6. Omarchy backs up shell.json.")
        .arg(current.value("position").toString("bottom"))
        .arg(current.value("pinned").toArray(defaults.value("pinned").toArray()).size())
        .arg(edge, defaults.value("visibility").toString("first-app"), defaults.value("background").toString("auto"),
             pins.join(", ").left(220));
}

void HelperLauncher::launch(const CatalogEntry &entry, Callback callback) {
    Outcome outcome;
    const auto tr = [](const char *text) { return QCoreApplication::translate("HelperLauncher", text); };
    const auto availability = m_capabilities->availability(entry);
    if (!availability.available) {
        outcome.message = availability.reason;
        callback(outcome);
        return;
    }
    const bool iconWriter = entry.id == "appearance.icons.picker" || entry.id == "install.style.icons"
                         || entry.id == "remove.icons" || entry.id == "update.icons";
    if (iconWriter || entry.id == "setup.region.picker") {
        const auto &env = m_runner->env();
        const QString setting = iconWriter ? "appearance.omarchy_icons" : "system.formats";
        outcome.message = SettingsEngine::ownedPreferenceError(env, setting);
        if (outcome.message.isEmpty()) {
            const auto changed = Compat(env).changedForKey(setting);
            if (!changed.isEmpty())
                outcome.message = tr("%1 has not been reviewed for this change.").arg(changed);
        }
        if (!outcome.message.isEmpty()) {
            callback(outcome);
            return;
        }
    }
    if (entry.id == "update.config.dock") {
        dockResetPreview(m_runner->env(), &outcome.message);
        if (!outcome.message.isEmpty()) {
            callback(outcome);
            return;
        }
    }
    const QString kind = entry.launch.value("kind").toString();
    const QString label = QCoreApplication::translate("catalog", entry.label.toUtf8().constData());
    if (kind == QLatin1String("page")) {
        outcome.opened = true;
        outcome.navigatePage = entry.launch.value("page").toString();
        outcome.navigateFocus = entry.launch.value("focus").toString();
        callback(outcome);
        return;
    }
    // Package operations cannot overlap, and pacman's own error arrives too late, in a
    // terminal, after someone has already started something.
    const QString text = entry.launch.value("command").toString() + " " + entry.launch.value("argv").toVariant().toStringList().join(' ');
    static const QRegularExpression packageWork(R"(omarchy-(install|remove|update|pkg|reinstall|tui-(install|remove)|webapp-(install|remove))|omarchy (install|remove|update|pkg))");
    if (packageWork.match(text).hasMatch() && QFileInfo::exists(m_runner->env().sys("/var/lib/pacman/db.lck"))) {
        outcome.message = tr("Another package operation is running. Try again when it finishes.");
        callback(outcome);
        return;
    }
    const QStringList argv = resolve(entry.launch, m_runner->env(), m_capabilities->hasCommand("uwsm-app"));
    if (argv.isEmpty()) {
        outcome.message = tr("%1 has no way to open on this version of Omarchy.").arg(label);
        callback(outcome);
        return;
    }
    if (kind == QLatin1String("panel")) {
        // IPC answers right away, so a stopped shell can be reported directly.
        const bool summon = entry.launch.value("verb") == QLatin1String("summon");
        m_runner->run(argv, CommandOptions{4000}, this, [callback, label, tr, summon](const CommandResult &result) {
            Outcome out;
            out.opened = result.ok() && (!summon || result.outText() == "ok");
            if (summon && result.ok() && !out.opened) {
                out.message = tr("%1 is unavailable. Check whether the bar widget is enabled and its device is connected.").arg(label);
                callback(out);
                return;
            }
            out.message = out.opened ? tr("Opened %1").arg(label)
                                      : tr("%1 could not open because the Omarchy shell did not answer.").arg(label);
            callback(out);
        });
        return;
    }
    QString error;
    outcome.opened = m_runner->launchDetached(argv, &error);
    outcome.message = outcome.opened ? tr("Opened %1").arg(label) : error;
    callback(outcome);
}
