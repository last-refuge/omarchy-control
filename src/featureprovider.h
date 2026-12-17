#pragma once

#include <QObject>
#include <QVariantMap>
#include <functional>

class CommandRunner;
class ChangeCoordinator;
class Compat;

// Optional Omarchy 4.6 helpers. Constructing the provider only checks PATH.
// In particular, model discovery, HID queries and Rollcall are user initiated.
class FeatureProvider : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap reports READ reports NOTIFY reportsChanged)
public:
    FeatureProvider(CommandRunner *runner, ChangeCoordinator *coordinator, Compat *compat, QObject *parent = nullptr);
    QVariantMap reports() const { return m_reports; }

    QVariantMap plan(const QString &section, const QString &key, const QString &value);
    Q_INVOKABLE void refresh(const QString &section);
    Q_INVOKABLE void change(const QString &section, const QString &key, const QString &value);

signals:
    void reportsChanged();

private:
    using Done = std::function<void(QVariantMap)>;
    QVariantMap prepare(const QString &section, const QString &key, const QString &value, bool execute);
    void read(const QString &section, Done done);
    void publish(const QString &section, QVariantMap report);
    CommandRunner *m_runner;
    ChangeCoordinator *m_coordinator;
    Compat *m_compat;
    QVariantMap m_reports;
};
