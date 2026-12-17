#include "displaypreview.h"
#include "fileops.h"
#include "hypromodule.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>
#include <QCoreApplication>
#include <QMap>
#include <cerrno>
#include <cmath>
#include <sys/stat.h>
#include <unistd.h>

namespace {
QString directory(const Env &env) { return env.appStateDir + "/display-previews"; }
bool fail(QString *error, const QString &message) { if (error) *error = message; return false; }
bool safeDirectory(const QString &path, bool privateMode, QString *error) {
    for (QString p = path; p != QDir::rootPath(); p = QFileInfo(p).absolutePath()) {
        const QFileInfo info(p);
        if (info.isSymLink() || (info.exists() && !info.isDir())) return fail(error, "A display preview directory has a linked or invalid parent.");
    }
    struct stat st{};
    if (::lstat(QFile::encodeName(path).constData(), &st) == 0 && (st.st_uid != geteuid() || (privateMode && (st.st_mode & 0077)))) return fail(error, "The display preview directory is not owned and private.");
    return true;
}
bool safeFile(const QString &path, QString *error) {
    struct stat st{};
    if (::lstat(QFile::encodeName(path).constData(), &st)) return fail(error, "The display preview receipt is unavailable.");
    if (!S_ISREG(st.st_mode) || st.st_uid != geteuid() || st.st_nlink != 1 || (st.st_mode & 0077) || st.st_size > 1024 * 1024) return fail(error, "The display preview receipt is linked, excessive or not owned and private.");
    return true;
}
bool validRows(const QJsonValue &value) {
    if (!value.isArray() || value.toArray().isEmpty() || value.toArray().size() > 64) return false;
    QSet<QString> outputs; bool enabled = false;
    auto integer = [](const QJsonValue &v, int low, int high) { const double n = v.toDouble(qQNaN()); return v.isDouble() && std::isfinite(n) && n >= low && n <= high && n == std::floor(n); };
    for (const auto &v : value.toArray()) {
        const auto r = v.toObject(); const QString output = r.value("output").toString();
        if (!v.isObject() || !QRegularExpression("\\A[A-Za-z0-9._-]{1,128}\\z").match(output).hasMatch() || outputs.contains(output) || !r.value("enabled").isBool()
            || !integer(r.value("x"), -131072, 131072) || !integer(r.value("y"), -131072, 131072) || !integer(r.value("transform"), 0, 7)) return false;
        outputs.insert(output);
        if (r.value("enabled").toBool()) {
            enabled = true; const double scale = r.value("scale").toDouble(qQNaN());
            if (!std::isfinite(scale) || scale < .25 || scale > 8 || !QRegularExpression("\\A[1-9][0-9]{0,4}x[1-9][0-9]{0,4}@[0-9]{1,4}(?:\\.[0-9]{1,6})?\\z").match(r.value("mode").toString()).hasMatch()) return false;
        }
        const auto mirror = r.value("mirrorOf");
        if (!mirror.isUndefined() && (!mirror.isString() || (!mirror.toString().isEmpty() && !QRegularExpression("\\A[A-Za-z0-9._-]{1,128}\\z").match(mirror.toString()).hasMatch()))) return false;
        if (!r.value("vrr").isUndefined() && !r.value("vrr").isBool()) return false;
    }
    return enabled;
}
}
bool DisplayPreview::validToken(const QString &token) { return QRegularExpression("\\Adp-[a-f0-9]{32}\\z").match(token).hasMatch(); }
QString DisplayPreview::runtimeBase(const Env &env, const QString &token) { return validToken(token) ? env.runtimeDir + "/omarchy-control/display-" + token : QString(); }
bool DisplayPreview::prepare(const Env &env, QString *error) {
    for (const auto &path : {directory(env), env.runtimeDir + "/omarchy-control"}) {
        if (!safeDirectory(path, true, error)) return false;
        if (!QDir().mkpath(path) || ::chmod(QFile::encodeName(path).constData(), 0700)) return fail(error, "A private display preview directory could not be created.");
    }
    int retained = 0;
    const auto receipts = QDir(directory(env)).entryInfoList({"dp-*.json"}, QDir::Files | QDir::System | QDir::Hidden, QDir::Time);
    if (receipts.size() > 256) return fail(error, "There are too many display receipts to prune safely.");
    for (const auto &entry : receipts) {
        QString problem; const auto receipt = load(env, entry.completeBaseName(), &problem);
        if (receipt.isEmpty() || !terminal(receipt) || ++retained <= 100) continue;
        const QString base = runtimeBase(env, entry.completeBaseName());
        for (const auto &suffix : {".result", ".json", ".keep", ".revert"}) {
            const QString path = base + suffix;
            if (safeFile(path, nullptr)) QFile::remove(path);
        }
        for (const auto &suffix : {".before-module", ".before-import", ".before-settings"}) {
            const QString path = directory(env) + "/" + entry.completeBaseName() + suffix;
            if (safeFile(path, nullptr)) QFile::remove(path);
        }
        QFile::remove(entry.absoluteFilePath());
    }
    return true;
}
bool DisplayPreview::save(const Env &env, const QJsonObject &r, QString *error) {
    const QString token = r.value("token").toString();
    if (!validToken(token) || r.value("schema") != 1 || !safeDirectory(directory(env), true, error)) return fail(error, "The display preview receipt identity or directory is invalid.");
    const QString path = directory(env) + "/" + token + ".json";
    if ((QFileInfo(path).exists() || QFileInfo(path).isSymLink()) && !safeFile(path, error)) return false;
    const auto bytes = QJsonDocument(r).toJson();
    if (bytes.size() > 1024 * 1024) return fail(error, "The display receipt exceeds its size limit.");
    return FileOps::atomicWrite(path, bytes, error, 0600);
}
QJsonObject DisplayPreview::load(const Env &env, const QString &token, QString *error) {
    if (!validToken(token) || !safeDirectory(directory(env), true, error)) { fail(error, "Use a display preview token returned on this computer."); return {}; }
    const QString path = directory(env) + "/" + token + ".json";
    if (!safeFile(path, error)) return {};
    QByteArray bytes; if (!FileOps::readFile(path, &bytes, error)) return {};
    const auto r = QJsonDocument::fromJson(bytes).object();
    if (r.value("schema") != 1 || r.value("token") != token || !r.value("session").isString() || r.value("session").toString().isEmpty()
        || !QStringList{"arming", "applying", "preview", "keeping", "kept", "reverting", "reverted", "not_started", "restore_failed", "unknown"}.contains(r.value("phase").toString())
        || !validRows(r.value("original")) || !validRows(r.value("layout")) || !r.value("fingerprints").isObject()
        || !r.value("deadline").isDouble() || !std::isfinite(r.value("deadline").toDouble()) || r.value("deadline").toDouble() < 0 || r.value("deadline").toDouble() > 1e15) {
        fail(error, "The display preview receipt is malformed."); return {};
    }
    return r;
}
bool DisplayPreview::terminal(const QJsonObject &r) { return r.value("phase") == "kept" || r.value("phase") == "reverted" || r.value("phase") == "not_started"; }
bool DisplayPreview::sameSession(const Env &env, const QJsonObject &r) { return !env.process.value("HYPRLAND_INSTANCE_SIGNATURE").isEmpty() && r.value("session").toString() == env.process.value("HYPRLAND_INSTANCE_SIGNATURE"); }
QJsonObject DisplayPreview::current(const Env &env, QString *error) {
    if (!safeDirectory(directory(env), true, error)) return {};
    const auto entries = QDir(directory(env)).entryInfoList({"dp-*.json"}, QDir::Files | QDir::System | QDir::Hidden, QDir::Time);
    if (entries.size() > 256) { fail(error, "There are too many display receipts; inspect and archive old terminal records."); return {}; }
    QJsonObject last;
    for (const auto &entry : entries) {
        const auto r = load(env, entry.completeBaseName(), error);
        if (r.isEmpty()) return {};
        if (!sameSession(env, r)) continue;
        if (!terminal(r)) return r;
        if (last.isEmpty()) last = r;
    }
    return last;
}
QString DisplayPreview::pendingReason(const Env &env, const QString &exceptToken) {
    QString error;
    if (!safeDirectory(directory(env), true, &error)) return error;
    const auto entries = QDir(directory(env)).entryInfoList({"dp-*.json"}, QDir::Files | QDir::Hidden | QDir::System, QDir::Time);
    if (entries.size() > 256) return "There are too many display receipts; inspect and archive old terminal records.";
    for (const auto &entry : entries) {
        const auto r = load(env, entry.completeBaseName(), &error);
        if (!error.isEmpty()) return error;
        if (!sameSession(env, r) || terminal(r) || r.value("token") == exceptToken) continue;
        return "Display preview " + r.value("token").toString() + " is unresolved. Inspect display preview status and keep or revert it first.";
    }
    return {};
}

bool DisplayPreview::physicalStore(const Env &env) {
    return QFileInfo::exists(env.omarchyPath + "/default/hypr/monitor-settings.lua")
        || !env.findExecutable("omarchy-hyprland-monitor-persist").isEmpty();
}

static QString monitorDirectory(const Env &env) {
    const auto state = env.process.value("XDG_STATE_HOME");
    return (QDir::isAbsolutePath(state) ? QDir::cleanPath(state) : env.stateHome) + "/omarchy/monitors";
}

QString DisplayPreview::settingsPath(const Env &env) { return monitorDirectory(env) + "/settings"; }
QString DisplayPreview::workspacePath(const Env &env) { return monitorDirectory(env) + "/workspaces"; }

static bool readPanelFile(const QString &path, QByteArray *bytes, bool optional = false) {
    struct stat st{};
    if (::lstat(QFile::encodeName(path).constData(), &st)) return optional && errno == ENOENT;
    if (!S_ISREG(st.st_mode) || st.st_uid != geteuid() || st.st_nlink != 1 || st.st_size > 256 * 1024) return false;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return false;
    *bytes = file.read(256 * 1024 + 1);
    return file.error() == QFileDevice::NoError && bytes->size() <= 256 * 1024
        && !bytes->contains('\0') && !bytes->contains('\r') && QString::fromUtf8(*bytes).toUtf8() == *bytes;
}

QString DisplayPreview::planSettings(const Env &env, const QVariantList &original, const QVariantList &layout,
                                     QByteArray *planned, QByteArray *migratedModule) {
    // Omarchy 4.6 maps connectors to physical names in monitor-workspaces.lua.
    // These names can have a numbered suffix for identical panels. Never guess
    // from the port, write connector rules over them, or run a user's Lua here.
    const auto conflict = QCoreApplication::translate("DisplayProvider",
        "Control cannot confirm which physical displays own these settings. Use the Omarchy display panel.");
    HyprModule module(env);
    QByteArray legacy;
    if (!safeDirectory(QFileInfo(module.path()).absolutePath(), false, nullptr)
        || !readPanelFile(module.path(), &legacy, true) || !module.load()
        || (QFileInfo::exists(module.path()) && module.render() != legacy)
        || (migratedModule ? module.monitors().isEmpty() : !module.monitors().isEmpty()))
        return QCoreApplication::translate("DisplayProvider", "Review the existing Control display rules before switching to Omarchy’s per-monitor settings.");
    QByteArray settings, workspaces, config, hyprland;
    if (!QFileInfo(env.omarchyPath + "/default/hypr/monitor-settings.lua").isFile()
        || !safeDirectory(monitorDirectory(env), false, nullptr)
        || !readPanelFile(settingsPath(env), &settings, true)
        || !readPanelFile(workspacePath(env), &workspaces)
        || !readPanelFile(module.hyprlandPath(), &hyprland)
        || !readPanelFile(env.configHome + "/hypr/monitors.lua", &config, true)) return conflict;
    const auto uncommented = [](const QByteArray &line) {
        const auto comment = line.indexOf("--");
        return (comment < 0 ? line : line.left(comment)).trimmed();
    };
    bool loadsToggles = false, loadsControl = false;
    for (const auto &line : hyprland.split('\n')) {
        const auto code = uncommented(line);
        if (migratedModule && code == "require(\"hypr.omarchy-control\")") {
            if (loadsToggles || loadsControl) return conflict;
            loadsControl = true;
        }
        if (code == "require(\"default.hypr.toggles\")" || code == "require('default.hypr.toggles')") loadsToggles = true;
    }
    if (!loadsToggles || (migratedModule && !loadsControl)) return conflict;
    for (const auto &line : (config + '\n' + hyprland).split('\n')) {
        if (uncommented(line).contains("omarchy_monitor_panel_settings"))
            return QCoreApplication::translate("DisplayProvider", "Your Hyprland config customizes panel persistence. Review it before saving a layout here.");
    }
    QHash<QString, QByteArray> names;
    QSet<QByteArray> assigned;
    QSet<uint> blocks;
    for (const auto &line : workspaces.split('\n')) {
        if (line.isEmpty()) continue;
        const auto fields = line.split('\t');
        bool ok = false;
        const auto block = fields.first().toUInt(&ok);
        if (!ok || blocks.contains(block) || fields.size() != 3 || fields[2].trimmed().isEmpty() || assigned.contains(fields[2])) return conflict;
        blocks.insert(block);
        assigned.insert(fields[2]);
        const auto connector = QString::fromUtf8(fields[1]);
        if (connector.isEmpty()) continue;
        if (names.contains(connector)) return conflict;
        names.insert(connector, fields[2]);
    }
    QHash<QString, QVariantMap> connected;
    for (const auto &item : original) {
        const auto row = item.toMap();
        const auto output = row.value("output").toString();
        const auto description = row.value("description").toString();
        const auto identity = QString::fromUtf8(names.value(output));
        static const QRegularExpression suffix("\\A #(?:[2-9]|[1-9][0-9]+)\\z");
        // Omarchy assigns workspace identities to active outputs only. An
        // inactive connector must never overwrite a disconnected panel's row.
        if (!row.value("enabled").toBool() && !migratedModule) {
            connected.insert(output, row);
            continue;
        }
        if (description.trimmed().isEmpty() || description == output ||
            (identity != description && (!identity.startsWith(description) || !suffix.match(identity.mid(description.size())).hasMatch())))
            return conflict;
        connected.insert(output, row);
    }
    if (migratedModule) {
        // Old rules are keyed only by port. Never guess which panel owned a
        // disconnected rule, silently drop unsupported options, or replace
        // different geometry that was saved but is not active.
        if (layout != original || module.monitors().size() != connected.size()) return conflict;
        QSet<QString> seen;
        for (const auto &entry : module.monitors()) {
            const auto rule = entry.toObject();
            const auto output = rule.value("output").toString();
            const auto row = connected.value(output);
            if (seen.contains(output) || !row.value("enabled").toBool() || rule.size() != 5
                || rule.value("mode") != row.value("mode").toString()
                || rule.value("position") != QString("%1x%2").arg(row.value("x").toInt()).arg(row.value("y").toInt())
                || std::abs(rule.value("scale").toDouble(-1) - row.value("scale").toDouble()) > 0.0005
                || rule.value("transform").toInt(-1) != row.value("transform").toInt())
                return QCoreApplication::translate("DisplayProvider", "The saved display rules do not match the connected displays. Review the rules before migrating.");
            seen.insert(output);
        }
        module.setMonitors({});
    }
    QByteArray updates;
    QSet<QByteArray> replaced;
    for (const auto &item : layout) {
        const auto row = item.toMap();
        const auto output = row.value("output").toString();
        if (!connected.contains(output)) return conflict;
        const auto before = connected.take(output);
        const auto mirrored = [](const QVariantMap &r) {
            const auto mirror = r.value("mirrorOf").toString();
            return !mirror.isEmpty() && mirror != "none";
        };
        if (!before.value("enabled").toBool() && !row.value("enabled").toBool() && !mirrored(before) && !mirrored(row)
            && before.value("vrr").toBool() == row.value("vrr").toBool()) {
            for (const auto &field : {"mode", "x", "y", "scale", "transform"}) {
                if (before.value(field) != row.value(field))
                    return QCoreApplication::translate("DisplayProvider", "Turn the display on before changing its settings.");
            }
            continue;
        }
        if (!before.value("enabled").toBool() || !row.value("enabled").toBool() || mirrored(before) || mirrored(row)
            || before.value("vrr").toBool() != row.value("vrr").toBool())
            return QCoreApplication::translate("DisplayProvider", "Use the Omarchy display panel for mirroring or the laptop display tools for power. Omarchy’s monitor file cannot save variable refresh changes.");
        const auto identity = names.value(output);
        replaced.insert(identity);
        updates += row.value("mode").toByteArray() + '\t' + QByteArray::number(row.value("x").toInt()) + 'x'
            + QByteArray::number(row.value("y").toInt()) + '\t' + QByteArray::number(row.value("scale").toDouble(), 'g', 8)
            + '\t' + QByteArray::number(row.value("transform").toInt()) + '\t' + identity + '\n';
    }
    if (!connected.isEmpty() || replaced.isEmpty()) return conflict;
    QByteArray next;
    QSet<QByteArray> seen;
    static const QRegularExpression savedRow(
        R"(\A(?:[0-9]+x[0-9]+(?:@[0-9]+(?:\.[0-9]+)?)?)?\t(?:-?[0-9]+x-?[0-9]+)?\t(?:[0-9]+(?:\.[0-9]+)?)?\t(?:[0-7]?\t)?[^\t]+\z)");
    // Before rotation was added, the file had four columns. Keep disconnected
    // rows, including their original format, when saving the connected layout.
    for (const auto &line : settings.split('\n')) {
        if (line.isEmpty()) continue;
        const auto fields = line.split('\t');
        if (!savedRow.match(QString::fromUtf8(line)).hasMatch() || seen.contains(fields.last())) return conflict;
        seen.insert(fields.last());
        if (!replaced.contains(fields.last())) next += line + '\n';
    }
    if (next.size() + updates.size() > 256 * 1024) return conflict;
    if (planned) *planned = next + updates;
    if (migratedModule) *migratedModule = module.render();
    return {};
}

static QString persistencePath(const Env &env, const QString &slot) {
    if (slot == "settings") return DisplayPreview::settingsPath(env);
    HyprModule target(env);
    return slot == "module" ? target.path() : target.hyprlandPath();
}

static bool captureFiles(const Env &env, QJsonObject *r, const QMap<QString, QByteArray> &contents, QString *error) {
    if (!DisplayPreview::validToken(r->value("token").toString())) return fail(error, "Invalid display preview token.");
    QJsonObject files;
    for (auto it = contents.cbegin(); it != contents.cend(); ++it) {
        if (it.value().size() > 256 * 1024) return fail(error, "The display persistence files exceed their capture limit.");
        const QString slot = it.key(), path = persistencePath(env, slot);
        if (!safeDirectory(QFileInfo(path).absolutePath(), false, error)) return false;
        struct stat st{}; const bool exists = ::lstat(QFile::encodeName(path).constData(), &st) == 0;
        if (exists && (!S_ISREG(st.st_mode) || st.st_uid != geteuid() || st.st_nlink != 1 || st.st_size > 256 * 1024)) return fail(error, "A display persistence path is linked, unowned or oversized.");
        QByteArray bytes;
        if (exists) {
            QFile file(path); if (!file.open(QIODevice::ReadOnly)) return fail(error, "A display configuration file could not be captured.");
            bytes = file.read(256 * 1024 + 1); if (file.error() != QFileDevice::NoError || bytes.size() > 256 * 1024) return fail(error, "A display configuration file could not be read completely.");
        }
        const QString before = exists ? FileOps::fingerprintBytes(bytes) : "missing";
        if (before != r->value("fingerprints").toObject().value(path).toString()) return fail(error, "A display configuration file changed before capture.");
        const QString backup = directory(env) + "/" + r->value("token").toString() + ".before-" + slot;
        if (QFileInfo(backup).exists() || QFileInfo(backup).isSymLink()) return fail(error, "The display persistence backup already exists.");
        if (exists && !FileOps::atomicWrite(backup, bytes, error, 0600)) return false;
        files[slot] = QJsonObject{{"before", before}, {"after", FileOps::fingerprintBytes(it.value())}, {"mode", exists ? int(st.st_mode & 0777) : 0644}};
    }
    (*r)["persistence"] = files;
    return DisplayPreview::save(env, *r, error);
}

bool DisplayPreview::capturePersistence(const Env &env, QJsonObject *r, const QByteArray &module, const QByteArray &import, QString *error) {
    return captureFiles(env, r, {{"module", module}, {"import", import}}, error);
}

bool DisplayPreview::saveSettings(const Env &env, QJsonObject *r, QString *error) {
    QByteArray next, module;
    const bool migrate = r->value("migrateLayout").toBool();
    const QString problem = planSettings(env, r->value("original").toArray().toVariantList(), r->value("layout").toArray().toVariantList(),
                                         &next, migrate ? &module : nullptr);
    if (!problem.isEmpty()) return fail(error, problem);
    QMap<QString, QByteArray> files{{"settings", next}};
    if (migrate) files.insert("module", module);
    if (!captureFiles(env, r, files, error)) return false;
    const auto hashes = r->value("fingerprints").toObject();
    const auto path = settingsPath(env);
    if (!safeDirectory(monitorDirectory(env), false, error) || QFileInfo(path).isSymLink()) return fail(error, "The monitor settings path changed.");
    for (auto it = hashes.constBegin(); it != hashes.constEnd(); ++it)
        if (it.value() != FileOps::fingerprint(it.key()))
            return fail(error, "The display panel, configuration or workspace identities changed before saving.");
    if (!FileOps::atomicWrite(path, next, error, 0600)) return false;
    if (!migrate) return true;
    // Install physical settings first. Reloading after the old rules are
    // retired must see the corresponding replacement, never an empty layout.
    const auto target = HyprModule(env).path();
    QByteArray current;
    if (!safeDirectory(QFileInfo(target).absolutePath(), false, error) || !readPanelFile(target, &current))
        return fail(error, "The legacy display module became unavailable.");
    for (auto it = hashes.constBegin(); it != hashes.constEnd(); ++it) {
        const auto expected = it.key() == path ? FileOps::fingerprintBytes(next) : it.value().toString();
        if (expected != FileOps::fingerprint(it.key())) return fail(error, "The display configuration changed during migration.");
    }
    return FileOps::atomicWrite(target, module, error);
}

bool DisplayPreview::restorePersistence(const Env &env, const QJsonObject &r, QString *error) {
    if (!r.contains("persistence")) return true; // No persistence writer was started.
    if (!validToken(r.value("token").toString()) || !r.value("persistence").isObject()) return fail(error, "The persistence recovery record is malformed.");
    const auto files = r.value("persistence").toObject();
    if (!(files.size() == 1 && files.contains("settings")) &&
        !(r.value("migrateLayout").toBool() && files.size() == 2 && files.contains("settings") && files.contains("module")) &&
        !(files.size() == 2 && files.contains("module") && files.contains("import"))) return fail(error, "The persistence recovery record is incomplete.");
    QHash<QString, QByteArray> originals;
    // Validate all destinations and every needed backup before the first write.
    for (const auto &slot : files.keys()) {
        const auto file = files.value(slot).toObject(); const QString before = file.value("before").toString(), after = file.value("after").toString();
        const QString path = persistencePath(env, slot);
        const QRegularExpression hash("\\A[a-f0-9]{64}\\z");
        if ((before != "missing" && !hash.match(before).hasMatch()) || !hash.match(after).hasMatch() || file.value("mode").toInt(-1) < 0 || file.value("mode").toInt() > 0777
            || r.value("fingerprints").toObject().value(path) != before || !safeDirectory(QFileInfo(path).absolutePath(), false, error)) return fail(error, "The persistence recovery guards are malformed.");
        struct stat st{};
        if (::lstat(QFile::encodeName(path).constData(), &st) == 0 && (!S_ISREG(st.st_mode) || st.st_uid != geteuid() || st.st_nlink != 1)) return fail(error, "A display persistence destination became linked or unowned.");
        const QString now = FileOps::fingerprint(path);
        if (now != before && now != after) return fail(error, "A display configuration file has later edits and was left alone.");
        if (before != "missing") {
            const QString backup = directory(env) + "/" + r.value("token").toString() + ".before-" + slot;
            QByteArray bytes;
            if (!safeFile(backup, error) || !FileOps::readFile(backup, &bytes, error) || FileOps::fingerprintBytes(bytes) != before) return fail(error, "A display persistence backup is missing or changed.");
            originals[slot] = bytes;
        }
    }
    for (const auto &slot : files.keys()) {
        const auto file = files.value(slot).toObject(); const QString path = persistencePath(env, slot);
        const QString now = FileOps::fingerprint(path), before = file.value("before").toString();
        if (now == before) continue;
        if (now != file.value("after").toString()) return fail(error, "A display configuration file changed during recovery.");
        if (before == "missing") { if (!QFile::remove(path)) return fail(error, "A newly created display module could not be removed."); }
        else if (!FileOps::atomicWrite(path, originals.value(slot), error) || ::chmod(QFile::encodeName(path).constData(), file.value("mode").toInt())) return fail(error, "An original display configuration file could not be restored.");
        if (FileOps::fingerprint(path) != before) return fail(error, "Display persistence recovery could not be verified.");
    }
    return true;
}
