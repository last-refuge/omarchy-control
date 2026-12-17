#include "featureprovider.h"

#include "changecoordinator.h"
#include "commandrunner.h"
#include "compat.h"
#include "fileops.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <utility>
#include <sys/stat.h>

namespace {
const QHash<QString, QStringList> reads{
    {"models", {"omarchy-models", "status", "--json"}},
    {"accounts", {"omarchy-agent-account-state", "list"}},
    {"camera", {"omarchy-camera", "status", "--json"}},
    {"mv7plus", {"omarchy-audio-mv7plus", "status", "--json"}},
    {"rollcall", {"omarchy-rollcall", "--json"}}
};

QVariantMap failure(const QString &text) {
    return {{"error", text}};
}

struct Control {
    QString key, label, command;
    double min, max, step = 1;
    QStringList options = {};
};

// The MV7+ helper accepts numeric enum indices. Options are display labels only.
// Missing HID replies are null, never an implicit zero or an invitation to set.
QList<Control> controls(const QString &section) {
    using T = FeatureProvider;
    if (section == "camera")
        return {
            {"brightness", T::tr("Brightness"), "brightness", -1, 1, .01},
            {"gamma", T::tr("Gamma"), "gamma", .5, 3, .01},
            {"contrast", T::tr("Contrast"), "contrast", 0, 2, .01},
            {"saturation", T::tr("Saturation"), "saturation", 0, 2, .01},
            {"warmth", T::tr("Warmth"), "warmth", -1, 1, .01},
            {"tint", T::tr("Tint"), "tint", -1, 1, .01}
        };
    if (section == "accounts")
        return {{"claude", "Claude", "claude", 50, 100}, {"codex", "Codex", "codex", 50, 100},
                {"grok", "Grok", "grok", 50, 100}};
    if (section != "mv7plus")
        return {};
    const QStringList toggle{T::tr("Off"), T::tr("On")};
    return {
        {"mute", T::tr("Hardware mute"), "mute", 0, 1, 1, toggle},
        {"auto_level", T::tr("Level"), "mode", 0, 1, 1, {T::tr("Manual"), T::tr("Automatic")}},
        {"gain_db", T::tr("Gain (dB)"), "gain", 0, 36, .5},
        {"tone_pct", T::tr("Tone"), "tone", -100, 100},
        {"hpf", T::tr("High-pass filter"), "hpf", 0, 2, 1, {T::tr("Off"), "75 Hz", "150 Hz"}},
        {"denoiser", T::tr("Denoiser"), "denoiser", 0, 1, 1, toggle},
        {"popper_stopper", T::tr("Popper Stopper"), "popper", 0, 1, 1, toggle},
        {"limiter", T::tr("Limiter"), "limiter", 0, 1, 1, toggle},
        {"compressor", T::tr("Compressor"), "compressor", 0, 3, 1,
            {T::tr("Off"), T::tr("Light"), T::tr("Medium"), T::tr("Heavy")}},
        {"reverb_output", T::tr("Reverb"), "reverb", 0, 1, 1, toggle},
        {"reverb_type", T::tr("Reverb type"), "reverb type", 0, 2, 1,
            {T::tr("Plate"), T::tr("Hall"), T::tr("Studio")}},
        {"reverb_intensity", T::tr("Reverb intensity"), "reverb intensity", 0, 100},
        {"reverb_monitor", T::tr("Monitor reverb"), "reverb monitor", 0, 1, 1, toggle},
        {"mic_level", T::tr("Monitor microphone"), "monitor mic", 0, 100},
        {"playback_level", T::tr("Monitor playback"), "monitor playback", 0, 100}
    };
}

bool enabled(const QString &key, const QVariantMap &values) {
    if (key == "gain_db" || key == "limiter" || key == "compressor")
        return values.contains("auto_level") && values.value("auto_level").toInt() == 0;
    if (key.startsWith("reverb_") && key != "reverb_output")
        return values.value("reverb_output").toInt() == 1;
    return true;
}

QVariantMap controlReport(const QString &section, const QJsonDocument &doc) {
    const auto root = doc.object();
    QString identity;
    QJsonObject state;
    if (section == "accounts") {
        for (const auto &row : doc.array()) {
            const auto account = row.toObject();
            // Keep only the percentages. No account details in the GUI or journal.
            state.insert(account.value("provider").toString(), account.value("threshold"));
        }
    } else if (section == "camera") {
        if (!root.value("installed").toBool())
            return failure(FeatureProvider::tr("Camera tuning is unavailable. Check the camera setup in Omarchy."));
        state = root.value("values").toObject();
        identity = root.value("label").toString() + "/" + root.value("tuning").toString();
    } else {
        identity = root.value("device").toString();
        if (!root.value("connected").toBool() || identity.isEmpty() || root.contains("error"))
            return failure(FeatureProvider::tr("Connect a Shure MV7+ and check device permissions."));
        state = root.value("state").toObject();
    }
    QVariantMap values;
    QVariantList rows;
    const auto specs = controls(section);
    for (const auto &c : specs) {
        const auto field = state.value(c.key);
        const double number = field.toDouble();
        if (!field.isDouble() || number < c.min || number > c.max)
            continue;
        if (section != "camera" && std::abs(number / c.step - std::round(number / c.step)) > 1e-6)
            continue;
        values.insert(c.key, number);
    }
    if (values.isEmpty())
        return failure(FeatureProvider::tr("No valid settings were returned."));
    for (const auto &c : specs) {
        if (!values.contains(c.key) || !enabled(c.key, values))
            continue;
        rows.append(QVariantMap{{"key", c.key}, {"label", c.label}, {"value", values.value(c.key)},
                                {"min", c.min}, {"max", c.max}, {"step", c.step}, {"options", c.options}});
    }
    return {{"values", values}, {"controls", rows}, {"identity", identity}, {"partial", values.size() != specs.size()}};
}

QVariantMap rollcall(const QJsonObject &report, int exitCode) {
    const QStringList known{"wifi", "bluetooth", "audio-output", "audio-input", "panel",
                            "backlight", "touchpad", "graphics", "battery", "services"};
    QVariantList checks;
    QSet<QString> seen;
    int passed = 0, failed = 0, skipped = 0;
    const auto invalid = failure(FeatureProvider::tr("The hardware report was incomplete. Run Rollcall again."));
    if (report.value("version").toInt() != 1)
        return invalid;
    for (const auto &entry : report.value("checks").toArray()) {
        const auto check = entry.toObject();
        const QString id = check.value("id").toString(), result = check.value("result").toString();
        if (!known.contains(id) || seen.contains(id) || !check.value("detail").isString())
            return invalid;
        seen.insert(id);
        if (result == "pass") ++passed;
        else if (result == "fail") ++failed;
        else if (result == "skip") ++skipped;
        else return invalid;
        checks.append(QVariantMap{{"id", id}, {"result", result},
                                 {"detail", ChangeCoordinator::redact(check.value("detail").toString().left(512))}});
    }
    // Rollcall uses exit 1 for a valid report containing failed hardware checks.
    if (seen.size() != known.size() || exitCode != (failed ? 1 : 0))
        return invalid;
    return {{"checks", checks}, {"passed", passed}, {"failed", failed}, {"skipped", skipped}};
}

QByteArray smallFile(const QString &path, qint64 limit) {
    QFile file(path);
    const QFileInfo info(file);
    if (!info.isFile() || info.isSymLink() || !file.open(QIODevice::ReadOnly))
        return {};
    auto bytes = file.read(limit + 1);
    return bytes.size() <= limit && file.error() == QFile::NoError ? bytes : QByteArray{};
}

QStringList availableAgents(const Env &env) {
    // Match omarchy-install-ai-cli --check. A dispatcher on its own says
    // nothing about the underlying executable. Do not start a harness to
    // inspect it, even for a version check.
    QStringList dirs;
    for (const auto &dir : env.process.value("PATH").split(':', Qt::SkipEmptyParts))
        if (dir.startsWith('/') && !dir.contains("/omarchy/agent-accounts/bin"))
            dirs.append(dir);
    QStringList found;
    if (dirs.isEmpty())
        return found;
    for (const QString name : {"agy", "amp", "claude", "codex", "copilot", "crush", "cursor-agent", "devin",
                               "dsh", "freebuff", "grok", "hermes", "kilo", "kimi", "mcode", "muse", "omp",
                               "openclaw", "opencode", "ori", "pi", "qwen"}) {
        const auto executable = QStandardPaths::findExecutable(name, dirs);
        if (!executable.isEmpty() && !QFileInfo(executable).canonicalFilePath().contains("/omarchy/agent-accounts/bin/"))
            found.append(name);
    }
    return found;
}

QVariantMap modelReport(const Env &env, const QJsonObject &status, const QJsonDocument &catalog) {
    static const QRegularExpression recipe(R"(\A[a-z0-9]+(?:[.-][a-z0-9]+)*\z)");
    static const QRegularExpression host(R"(\A[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?\z)");
    const auto local = status.value("models").toObject();
    // Read Omarchy's cached paired models. Running 'models network' would scan the tailnet.
    const QString path = env.stateHome + "/omarchy/agent-local/network.json";
    const auto cached = QJsonDocument::fromJson(smallFile(path, 2 * 1024 * 1024)).object();
    const auto peers = cached.value("models").toObject();
    bool partial = !catalog.isArray() || !status.value("models").isObject()
                   || (QFileInfo::exists(path) && !cached.value("models").isObject());
    QVariantList rows;
    QStringList selectable;
    QSet<QString> seen;
    auto append = [&](const QString &id, const QJsonObject &model, bool installed, bool remote) {
        const auto rid = model.value(installed ? "recipe" : "id").toString();
        const auto peer = model.value("host").toString();
        if (remote && !model.value("paired").toBool())
            return;
        if (id.size() > 192 || !recipe.match(rid).hasMatch()
            || (remote ? !host.match(peer).hasMatch() || id != peer + "/" + rid : id != rid)) {
            partial = true;
            return;
        }
        if (seen.contains(id))
            return;
        seen.insert(id);
        const auto fit = model.value(installed ? "fits" : "available");
        const QString unit = model.value("unit").toString();
        const QString kind = model.value("kind").toString("text");
        const bool offline = !model.value("offline").toString().isEmpty();
        const bool canSelect = installed && kind == "text" && !offline && fit.toBool()
                               && (unit == "active" || unit == "inactive");
        if (canSelect)
            selectable.append(id);
        rows.append(QVariantMap{{"id", id}, {"name", model.value("name").toString(id).left(128)},
                                {"unit", unit.left(32)}, {"kind", kind.left(24)}, {"installed", installed},
                                {"paired", remote}, {"offline", offline}, {"selectable", canSelect},
                                {"fit", fit.isBool() ? (fit.toBool() ? "yes" : "no") : "unknown"},
                                {"reason", model.value(installed ? "fit_reason" : "reason").toString().left(256)}});
    };
    for (auto it = local.begin(); it != local.end(); ++it)
        append(it.key(), it.value().toObject(), true, false);
    for (auto it = peers.begin(); it != peers.end(); ++it)
        append(it.key(), it.value().toObject(), true, true);
    for (const auto &value : catalog.array())
        append(value.toObject().value("id").toString(), value.toObject(), false, false);
    if (!catalog.isArray() && !status.value("models").isObject() && rows.isEmpty())
        return failure(FeatureProvider::tr("The model runtime did not return a model inventory."));
    const QString dir = env.configHome + "/omarchy/defaults/";
    const QString agent = QString::fromUtf8(smallFile(dir + "agent", 128)).trimmed();
    const QString pin = QString::fromUtf8(smallFile(dir + "local-model", 256)).trimmed();
    return {{"rows", rows}, {"selectable", selectable}, {"partial", partial}, {"agentCommands", availableAgents(env)},
            {"agent", agent}, {"pin", pin}, {"best", status.value("best").toString()}};
}

QJsonDocument json(const CommandResult &result) {
    return result.ok() && !result.truncated ? QJsonDocument::fromJson(result.out) : QJsonDocument{};
}

QVariantMap presetValues(bool factory) {
    QVariantMap expected{{"auto_level", factory ? 1 : 0}, {"mute", 0}, {"hpf", 0}, {"limiter", 0},
                         {"compressor", 0}, {"denoiser", 0}, {"popper_stopper", 0}, {"tone_pct", 0},
                         {"reverb_output", 0}, {"reverb_monitor", 0}};
    if (factory) {
        expected.insert("reverb_type", 0);
        expected.insert("reverb_intensity", 0);
        expected.insert("mic_level", 100);
        expected.insert("playback_level", 100);
    }
    return expected;
}
} // namespace

FeatureProvider::FeatureProvider(CommandRunner *runner, ChangeCoordinator *coordinator, Compat *compat, QObject *parent)
    : QObject(parent), m_runner(runner), m_coordinator(coordinator), m_compat(compat) {
    for (auto it = reads.begin(); it != reads.end(); ++it)
        if (!m_runner->env().findExecutable(it.value().first()).isEmpty())
            publish(it.key(), {});
}

void FeatureProvider::publish(const QString &section, QVariantMap report) {
    m_reports.insert(section, report);
    emit reportsChanged();
}

void FeatureProvider::read(const QString &section, Done done) {
    CommandOptions options;
    options.timeoutMs = section == "rollcall" ? 60000 : 15000;
    m_runner->run(reads.value(section), options, this, [this, section, options, done](const CommandResult &result) {
        if (section == "models") {
            const auto status = json(result).object();
            m_runner->run({"omarchy-models", "list", "--json"}, options, this, [this, status, done](const CommandResult &list) {
                done(modelReport(m_runner->env(), status, json(list)));
            });
            return;
        }
        if (section == "rollcall" && result.failure == CommandResult::None && !result.truncated) {
            done(rollcall(QJsonDocument::fromJson(result.out).object(), result.exitCode));
            return;
        }
        if (!result.ok() || result.truncated) {
            done(failure(section == "mv7plus" ? tr("Could not read the MV7+. Check its connection and device permissions.")
                                             : tr("Could not read these settings. Check the Omarchy helper and try again.")));
            return;
        }
        done(controlReport(section, json(result)));
    });
}

void FeatureProvider::refresh(const QString &section) {
    if (!m_reports.contains(section) || m_reports.value(section).toMap().value("busy").toBool())
        return;
    publish(section, {{"busy", true}});
    read(section, [this, section](QVariantMap report) { publish(section, report); });
}

namespace {
// The external helpers own these files. Do not let a helper truncate a custom
// link, shared file or special file. Keep account identities out of backups.
bool ordinaryPath(const QString &path) {
    if (!path.startsWith('/'))
        return false;
    QString current;
    for (const QString &part : path.split('/', Qt::SkipEmptyParts)) {
        if (part == "." || part == "..")
            return false;
        current += "/" + part;
        struct stat st{};
        if (::lstat(QFile::encodeName(current).constData(), &st) != 0)
            return errno == ENOENT;
        if (current == path)
            return S_ISREG(st.st_mode) && st.st_nlink == 1 && st.st_size <= 1024 * 1024;
        if (!S_ISDIR(st.st_mode))
            return false;
    }
    return false;
}

bool safeTargets(const Env &env, const QString &section, const QString &key, QStringList *backups) {
    if (section == "accounts") {
        const auto base = env.process.value("XDG_STATE_HOME");
        const auto dir = (base.isEmpty() ? env.stateHome : base) + "/omarchy/agents/accounts/";
        const QString path = dir + key + ".json";
        if (!ordinaryPath(path) || !ordinaryPath(dir + "." + key + ".lock"))
            return false;
        // Upstream treats malformed JSON as a fresh registry and rewrites it.
        if (QFileInfo::exists(path)) {
            const auto registry = QJsonDocument::fromJson(smallFile(path, 1024 * 1024)).object();
            if (!registry.value("accounts").isArray())
                return false;
        }
    } else if (section == "models") {
        const auto dir = env.configHome + "/omarchy/defaults/";
        *backups = {dir + "agent", dir + "local-model"};
        // The local branch skips account dispatch. It may create the shared
        // instructions header and install a launcher if one ships.
        if (!ordinaryPath(env.home + "/.agents/AGENTS.md"))
            return false;
        if (QFileInfo::exists(env.omarchyPath + "/default/applications/omarchy-agent-local.desktop"))
            backups->append(env.home + "/.local/share/applications/omarchy-agent-local.desktop");
    } else if (section == "camera") {
        for (const auto *name : {"OMARCHY_CAMERA_TUNING_BIN", "OMARCHY_CAMERA_RELAY_ENV", "OMARCHY_CAMERA_RELAY_SOCKET"})
            if (!env.process.value(name).isEmpty())
                return false;
        const auto config = env.process.value("XDG_CONFIG_HOME");
        const auto dir = config.isEmpty() ? env.configHome : config;
        *backups = {dir + "/omarchy/camera.conf", dir + "/omarchy/camera-relay.env",
                    dir + "/systemd/user/omarchy-camera-relay.service", dir + "/systemd/user/omarchy-camera-guard.service"};
        if (env.enforceCompat) {
            const QFileInfo camera(env.findExecutable("omarchy-camera"));
            const QFileInfo tuning(env.findExecutable("omarchy-camera-tuning"));
            if (camera.canonicalPath() + "/omarchy-camera-tuning" != tuning.canonicalFilePath())
                return false;
        }
    }
    return std::all_of(backups->cbegin(), backups->cend(), ordinaryPath);
}
} // namespace

QVariantMap FeatureProvider::plan(const QString &section, const QString &key, const QString &value) {
    return prepare(section, key, value, false);
}

void FeatureProvider::change(const QString &section, const QString &key, const QString &value) {
    if (m_reports.value(section).toMap().value("busy").toBool())
        return;
    const auto result = prepare(section, key, value, true);
    if (result.contains("error") && m_reports.contains(section))
        publish(section, result);
}

QVariantMap FeatureProvider::prepare(const QString &section, const QString &key, const QString &value, bool execute) {
    const auto report = m_reports.value(section).toMap();
    if (report.isEmpty() || report.value("busy").toBool() || report.contains("error"))
        return failure(tr("Refresh before changing this setting."));
    const auto values = report.value("values").toMap();
    const bool models = section == "models";
    const bool preset = section == "mv7plus" && key == "preset";
    QStringList command;
    QVariantMap expected;
    ChangeCoordinator::Request request;
    request.settingId = "omarchy." + section + "." + key;
    request.restoreFilesOnFailure = false;
    if (models && key == "default" && report.value("selectable").toStringList().contains(value)) {
        // --select with a subscription harness may start an installer. Only the
        // local branch is guaranteed never to install, pair, or launch a model.
        command = {"omarchy-default-agent", "--select", "local", value};
        request.before = report.value("agent") == "local" ? report.value("pin").toString() : report.value("agent").toString();
        request.after = value;
        request.label = tr("Default agent model");
    } else if (preset && !report.value("partial").toBool() && (value == "neutral" || value == "factory")) {
        command = {"omarchy-audio-mv7plus", "preset", value};
        expected = presetValues(value == "factory");
        request.after = value;
        request.label = tr("MV7+ preset");
    } else if (values.contains(key) && enabled(key, values)) {
        bool ok = false;
        const double n = value.toDouble(&ok);
        for (const auto &c : controls(section)) {
            if (c.key != key || !ok || !std::isfinite(n) || n < c.min || n > c.max
                || std::abs(n / c.step - std::round(n / c.step)) > 1e-6)
                continue;
            request.before = values.value(key).toString();
            request.after = QString::number(n, 'g', 8);
            request.label = section == "accounts" ? tr("%1 account threshold").arg(c.label)
                          : section == "camera" ? tr("Camera · %1").arg(c.label) : tr("MV7+ · %1").arg(c.label);
            command = {section == "accounts" ? QString("omarchy-agent-account-threshold") : reads.value(section).first()};
            command << c.command.split(' ') << request.after;
            expected.insert(key, n);
        }
    }
    if (command.isEmpty())
        return failure(tr("This selection is unavailable. Refresh to see current choices."));

    const Env &env = m_runner->env();
    if (!safeTargets(env, section, key, &request.files))
        return failure(tr("Custom or unreadable configuration. Review it in Omarchy before changing this setting."));

    auto checkHelpers = [this, section, command]() -> QString {
        const auto &env = m_runner->env();
        QStringList helpers{command.first()};
        if (section == "camera") helpers << "omarchy-camera-tuning";
        if (section == "accounts") helpers << "omarchy-agent-account-state";
        if (section == "models") helpers << "omarchy-agent-launcher" << "omarchy-agent-account-dispatch" << "omarchy-agent-instructions";
        if (env.enforceCompat) {
            for (const auto &name : helpers) {
                QByteArray bytes;
                if (!m_compat || !FileOps::readFile(env.findExecutable(name), &bytes)
                    || !m_compat->reviewedSource(name, bytes))
                    return tr("%1 has not been reviewed for this change.").arg(name);
            }
        }
        return {};
    };
    const auto blocked = checkHelpers();
    if (!blocked.isEmpty())
        return failure(blocked);

    QString consequence;
    if (models)
        consequence = tr("Select the default local agent and model. Omarchy checks its launcher, account dispatcher and shared instructions. It can create an instructions file. No model is downloaded or started.");
    else if (preset)
        consequence = tr("This preset changes several microphone settings and unmutes the microphone.");
    else if (section == "mv7plus" && key == "mute" && request.after == "0")
        consequence = tr("Apps using the microphone may hear you immediately.");
    else if (section == "camera")
        consequence = tr("Saving the setting may restart the camera relay and interrupt video calls.");
    const bool unchanged = !preset && request.before == request.after && (!models || report.value("agent") == "local");
    if (!execute || unchanged)
        return {{"section", section}, {"key", key}, {"label", request.label}, {"before", request.before},
                {"after", request.after}, {"unchanged", unchanged}, {"undo", false},
                {"requiresConfirmation", !unchanged && !consequence.isEmpty()}, {"consequence", consequence}};

    for (const auto &path : std::as_const(request.files))
        request.expectedFingerprints.insert(path, FileOps::fingerprint(path));
    request.preflight = [this, section, key, values, report, value, models, checkHelpers](ChangeCoordinator::Done done) {
        read(section, [this, section, key, values, report, value, models, checkHelpers, done](const QVariantMap &fresh) {
            const auto &env = m_runner->env();
            QStringList targets;
            if (!safeTargets(env, section, key, &targets)) {
                done(false, tr("The configuration path changed. Refresh before continuing."));
                return;
            }
            const auto blocked = checkHelpers();
            if (!blocked.isEmpty()) {
                done(false, blocked);
                return;
            }
            const bool same = models ? fresh.value("selectable").toStringList().contains(value)
                                       && fresh.value("pin") == report.value("pin")
                                       && fresh.value("agent") == report.value("agent")
                                     : fresh.value("identity") == report.value("identity")
                                       && fresh.value("values").toMap() == values;
            done(!fresh.contains("error") && same, tr("The device or setting changed. Review it before trying again."));
        });
    };
    request.apply = [this, command](ChangeCoordinator::Done done) {
        CommandOptions options;
        options.mutation = true;
        options.timeoutMs = 30000;
        m_runner->run(command, options, this, [done](const CommandResult &result) {
            done(result.ok() && !result.truncated, tr("The Omarchy helper did not complete the change."));
        });
    };
    auto readback = std::make_shared<QVariantMap>();
    request.verify = [this, section, models, expected, value, report, readback](ChangeCoordinator::Done done) {
        read(section, [models, expected, value, report, readback, done](QVariantMap current) {
            *readback = current;
            bool verified = !current.contains("error") && current.value("identity") == report.value("identity");
            if (models)
                verified = verified && current.value("agent") == "local" && current.value("pin") == value;
            const auto values = current.value("values").toMap();
            for (auto it = expected.begin(); it != expected.end(); ++it)
                verified &= values.contains(it.key()) && std::abs(values.value(it.key()).toDouble() - it.value().toDouble()) < 1e-6;
            done(verified, tr("Could not confirm the requested value."));
        });
    };
    publish(section, {{"busy", true}});
    m_coordinator->submit(std::move(request), [this, section, readback](const Transaction &tx) {
        readback->insert("transactionId", tx.id);
        readback->insert("phase", tx.phase);
        if (tx.phase != "committed") {
            readback->insert("error", tx.message);
            readback->remove("controls");
            readback->remove("selectable");
            readback->remove("rows");
            publish(section, *readback);
            return;
        }
        readback->insert("message", section == "camera" ? tr("Saved the camera setting. Check the image in your camera app.")
                                                       : tr("Confirmed by reading the setting back."));
        publish(section, *readback);
    });
    return {};
}
