#include "compat.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include "fileops.h"

// Distinguish the command family (also used to choose read-only UI on future
// patches) from the releases reviewed here. Arch may append a package revision.
bool Compat::isOmarchy46(const QString &version) {
    static const QRegularExpression pattern(QStringLiteral(R"(\A4\.6\.(?:0|[1-9][0-9]*)(?:-[0-9]+(?:\.[0-9]+)?)?\z)"));
    return pattern.match(version).hasMatch();
}

bool Compat::supportsOmarchy(const QString &version) {
    static const QRegularExpression pattern(QStringLiteral(R"(\A4\.(?:5\.(?:0|[1-9][0-9]*)|6\.[01])(?:-[0-9]+(?:\.[0-9]+)?)?\z)"));
    return pattern.match(version).hasMatch();
}

QString Compat::supportedVersions() {
    return QStringLiteral("4.5.x, 4.6.0, 4.6.1");
}

Compat::Compat(const Env &env, const QString &directory) : m_env(env) {
    QFile file(directory + "/compat.json");
    if (file.open(QIODevice::ReadOnly)) {
        const auto root = QJsonDocument::fromJson(file.readAll()).object();
        m_baselineHyprland = root.value("hyprland").toString();
        for (const auto &version : root.value("reviewedHyprland").toArray())
            m_reviewedHyprland.append(version.toString());
        // Usually one command; a setting that relies on how several behave together lists
        // them. Profile adapters that are not settings are pinned the same way.
        QJsonObject settings = root.value("settings").toObject();
        const QJsonObject adapters = root.value("adapters").toObject();
        for (auto it = adapters.begin(); it != adapters.end(); ++it)
            settings.insert(it.key(), it.value());
        for (auto it = settings.begin(); it != settings.end(); ++it) {
            QStringList binaries;
            if (it.value().isArray()) {
                for (const auto &binary : it.value().toArray())
                    binaries << binary.toString();
            } else {
                binaries << it.value().toString();
            }
            m_settingToBinaries.insert(it.key(), binaries);
        }
        const auto commands = root.value("commands").toObject();
        for (auto it = commands.begin(); it != commands.end(); ++it)
            m_reviewed.insert(it.key(), it.value().toString());
        auto loadLists = [&](const QString &field, QHash<QString, QStringList> &target) {
            const auto entries = root.value(field).toObject();
            for (auto it = entries.begin(); it != entries.end(); ++it)
                for (const auto &item : it.value().toArray())
                    target[it.key()].append(item.toString());
        };
        loadLists("reviewed46", m_reviewed46);
        loadLists("delegates46", m_delegates46);
    }
    loadAccepted();
}

void Compat::loadAccepted() {
    QByteArray contents;
    FileOps::readFile(m_env.appConfigDir + "/compat-accepted.json", &contents);
    const auto object = QJsonDocument::fromJson(contents).object();
    m_accepted.clear();
    for (auto it = object.begin(); it != object.end(); ++it)
        m_accepted.insert(it.key(), it.value().toString());
}

QString Compat::currentHash(const QString &binary) const {
    const auto cached = m_hashes.constFind(binary);
    if (cached != m_hashes.constEnd())
        return *cached;
    const QString path = m_env.findExecutable(binary);
    const QString hash = path.isEmpty() ? QString() : FileOps::fingerprint(path);
    m_hashes.insert(binary, hash);
    return hash;
}

bool Compat::isAccepted(const QString &key, const QString &value) const {
    return m_accepted.value(key) == value;
}

bool Compat::matches46(const QString &binary) const {
    const QString hash = currentHash(binary);
    return !hash.isEmpty() && m_reviewed46.value(binary).contains(hash);
}

// Private helper copies must use the very bytes reviewed here, even when the
// user accepted a different command for routine operations.
bool Compat::reviewedSource(const QString &binary, const QByteArray &source) const {
    const QString hash = FileOps::fingerprintBytes(source);
    if (m_reviewed.value(binary) == hash)
        return true;
    if (!m_reviewed46.value(binary).contains(hash))
        return false;
    for (const QString &helper : m_delegates46.value(binary))
        if (!matches46(helper))
            return false;
    return true;
}

QStringList Compat::changedDependencies(const QString &binary) const {
    const QString hash = currentHash(binary);
    // Absent entry points are handled by capabilities. A 4.6 wrapper whose
    // implementation is missing or replaced must never inherit the 4.5 pin.
    if (hash.isEmpty() || m_reviewed.value(binary) == hash)
        return {};
    if (!matches46(binary))
        return isAccepted(binary, hash) ? QStringList{} : QStringList{binary};
    QStringList changed;
    for (const QString &helper : m_delegates46.value(binary)) {
        const QString actual = currentHash(helper);
        if (actual.isEmpty() || (!matches46(helper) && !isAccepted(helper, actual)))
            changed.append(helper);
    }
    return changed;
}

bool Compat::hyprlandDiffers(const QString &version) const {
    return !version.isEmpty() && version != m_baselineHyprland && !version.startsWith(m_baselineHyprland + ".")
        && !m_reviewedHyprland.contains(version) && !isAccepted("hyprland", version);
}

QString Compat::changedFor(const CatalogEntry &entry, const QString &hyprlandVersion) const {
    if (!m_env.enforceCompat || !entry.isEditable())
        return {};
    if (entry.write.value("kind").toString() == QLatin1String("hypr") || entry.write.value("kind").toString() == QLatin1String("gestures"))
        return hyprlandDiffers(hyprlandVersion) ? QStringLiteral("Hyprland %1").arg(hyprlandVersion) : QString();
    return changedForKey(entry.id);
}

QString Compat::changedForKey(const QString &key) const {
    if (!m_env.enforceCompat)
        return {};
    for (const QString &binary : m_settingToBinaries.value(key)) {
        const QStringList changed = changedDependencies(binary);
        if (!changed.isEmpty())
            return changed.first();
    }
    return {};
}

QStringList Compat::changedCommands(const QString &hyprlandVersion) const {
    QStringList changed;
    if (!m_env.enforceCompat)
        return changed;
    if (hyprlandDiffers(hyprlandVersion))
        changed << QStringLiteral("Hyprland %1").arg(hyprlandVersion);
    for (auto it = m_reviewed.constBegin(); it != m_reviewed.constEnd(); ++it)
        changed << changedDependencies(it.key());
    // New 4.6 writers have no 4.5 baseline. Check only the entry points,
    // so a delegated script cannot independently disable an older command.
    for (const auto &binaries : m_settingToBinaries)
        for (const auto &binary : binaries)
            if (!m_reviewed.contains(binary))
                changed << changedDependencies(binary);
    changed.removeDuplicates();
    changed.sort();
    return changed;
}

void Compat::acceptAll(const QString &hyprlandVersion) {
    QJsonObject object;
    for (auto it = m_accepted.constBegin(); it != m_accepted.constEnd(); ++it)
        object.insert(it.key(), it.value());
    for (const QString &binary : changedCommands({})) {
        const QString hash = currentHash(binary);
        if (!hash.isEmpty())
            object.insert(binary, hash);
    }
    if (!hyprlandVersion.isEmpty())
        object.insert("hyprland", hyprlandVersion);
    FileOps::atomicWrite(m_env.appConfigDir + "/compat-accepted.json", QJsonDocument(object).toJson(), nullptr, 0600);
    loadAccepted();
}

QString Compat::baseline() const {
    QStringList versions{m_baselineHyprland + ".x"};
    versions << m_reviewedHyprland;
    return QStringLiteral("Omarchy %1, Hyprland %2").arg(supportedVersions(), versions.join(", "));
}
