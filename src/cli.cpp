#include "cli.h"
#include "cliapi.h"
#include "featurecli.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTextStream>
#include <QTimer>

#include "appcore.h"
#include "coverage.h"
#include "displayprovider.h"
#include "fileops.h"
#include "iconlayer.h"
#include "helperlauncher.h"
#include "hypromodule.h"
#include "pluginsprovider.h"
#include "shortcutsprovider.h"
#include "iconthemeimporter.h"
#include "updater.h"
#include "windowrulesprovider.h"

namespace {

QTextStream &out() {
    static QTextStream stream(stdout);
    return stream;
}

QTextStream &err() {
    static QTextStream stream(stderr);
    return stream;
}

void printJson(const QJsonValue &value) {
    const QJsonDocument document = value.isArray() ? QJsonDocument(value.toArray()) : QJsonDocument(value.toObject());
    out() << document.toJson(QJsonDocument::Indented);
    out().flush();
}

QJsonObject txJson(const Transaction &tx) {
    return tx.toJson();
}

const char Usage[] =
    "Usage: omarchy-control <command> [options]\n\n"
    "  audio|bluetooth ... [--dry-run]       Device operations; see commands for API grammar\n"
    "  services <user|system> ...            Scoped service discovery and verified changes\n"
    "  startup list|enable|disable ...       Discover and change login app preferences\n"
    "  apps list|launch ...                  Discover installed apps or request a launch\n"
    "  mime list|get|set ...                 Read and change MIME default handlers\n"
    "  network status|general|devices|saved|wifi  Read NetworkManager state and cached access points (API v1)\n"
    "  network rescan [interface] [--dry-run] Request scans on selected eligible Wi-Fi adapters (API v1)\n"
    "  network radio <true|false> [--dry-run] [--yes] Plan/change NetworkManager's Wi-Fi switch (API v1)\n"
    "  network activate <uuid> <interface> [--dry-run] [--yes] Begin a protected connection preview\n"
    "  network disconnect <interface> [--dry-run] [--yes] Begin a protected disconnect preview\n"
    "  network preview status [token] | keep <token> --yes | revert <token> Inspect or settle an owned preview\n"
    "  display status                       Read outputs, modes, geometry and recovery-check state (API v1)\n"
    "  display layout <json-file> [--dry-run] [--yes]  Preview a full output arrangement\n"
    "  display migrate [--dry-run] [--yes]  Preview migration of Control display rules to Omarchy 4.6\n"
    "  display check [--dry-run] [--yes]     Test independent display recovery\n"
    "  display preview status [token] | keep <token> --yes | revert <token>\n"
    "  preferences pins|pin|unpin ...        Read and change Control search pins (API v1)\n"
    "  preferences crash-mutes|crash-mute ... Read and set per-program crash muting (API v1)\n"
    "  profile cancel <run-id> [--dry-run]   Request a stop after the current restore operation\n"
    "  system status|machine|battery|storage|hooks   Read system facts\n"
    "  features models|accounts|camera|mv7plus|rollcall [--json]\n"
    "  features <section> set <key> <value> [--dry-run] [--yes]\n"
    "  diagnostics export [--dry-run]        Save an awaited private local report\n"
    "  commands [--json]                     Discover the versioned automation API\n"
    "  describe <id> [--live] [--json]       Describe a setting or provider operation\n"
    "  --api-version 1 [--json]              Opt into structured API v1; see commands\n"
    "  open [--page <id>] [--setting <id>]   Open the window\n"
    "  catalog [--json]                      List every setting and workflow\n"
    "  search <text> [--json]                Search the catalog; never runs anything\n"
    "  get <id> [--json]                     Read a setting's current value\n"
    "  plan <id> <value> [--json]            Validate a change without applying it\n"
    "  apply <id> <value> [--yes] [--json]   Apply and verify a change\n"
    "  reset <id> [--yes] [--json]           Return a setting to its default\n"
    "  history [--json]                      Show recorded changes\n"
    "  undo <transaction> [--json]           Undo a recorded change if nothing edited it since\n"
    "  doctor [--json]                       Check compatibility and read every setting\n"
    "  coverage [--json] [--inventory <f>]   Report coverage; --live checks installed commands and stock menu\n"
    "  compat [accept]                       Show commands changed since testing; resume them\n"
    "  launch <id> [--yes]                   Open a helper route from the catalog\n"
    "  plugin list|status                   Inspect plugins, bar layout and dock pins\n"
    "  plugin clone|remove <id> --api-version 1 [--dry-run] [--yes]\n"
    "  plugin recover <token> [--dry-run] [--yes]  Restore a guarded lifecycle snapshot\n"
    "  plugin enable|disable <id>            Turn a shell plugin on or off\n"
    "  bar status                           Inspect live/persisted layout and widget selectors\n"
    "  dock status|pin|unpin ...             Read and change ordered dock preferences\n"
    "  widget move <id> <sec> <i> <from> <i> Move a bar widget\n"
    "  shortcut list|check <keys>            Inspect shortcuts and reported collisions (API v1)\n"
    "  shortcut add|remove ...               Manage shortcuts owned by this app\n"
    "  rule types|validate ...               Inspect supported rules and validate input (API v1)\n"
    "  rule add|remove|list ...              Manage window rules owned by this app\n"
    "  display preview <out> <x> <y> [--keep|--revert]   Move a display under the safety timer\n"
    "  integrate menu [--remove]             Add this app to the Omarchy menu\n"
    "  selftest display                      Prove display recovery on this machine\n"
    "  skill status|plan|install|reconcile|remove  Manage per-user agent skills\n"
    "  icons list [--json]                   List installed icon packs, and any problems reading them\n"
    "  icons samples <id>                   Read four sample paths and their originating packs (API v1)\n"
    "  icons search <id> [query] [--limit N] Search app/device icon names in a pack and its fallbacks (API v1)\n"
    "  icons import <folder|archive> [--yes] [--json]  Install an icon pack from a folder or a .zip, .tar, or .7z\n"
    "  icons reapply [theme]                 Reapply your icon pack choice; the theme hook runs this\n"
    "  icons remove-integration              Remove the hooks, saved choice, and launcher icons, leaving the icons\n"
    "  apps launcher list [--modified|--hidden] [--json]   Every app's launcher, and what was changed\n"
    "  apps launcher set <id> [--name N] [--icon NAME|FILE] [--hide|--show]   Rename, re-icon, or hide an app\n"
    "  apps launcher reset <id>              Put an app's launcher back as its package made it\n"
    "  apps launcher update <id>             Take a package's newer launcher, with the same changes\n"
    "  icons remove <id> [--yes]             Move an icon pack you installed to the Trash; undo brings it back\n"
    "  icons layer status [--json]           What the launcher icon layer covers, and why it may be idle\n"
    "  icons layer sync [--if-stale]         Rebuild the launcher icon layer; the update hook runs this\n"
    "  icons iconic [status|retire|restore]  Hand Iconic's icon files over to this app, or put them back\n"
    "  update [check] [--json]               Check GitHub for a newer version\n"
    "  update install [--yes]                Download, verify, and install it with pacman\n"
    "  profile capture|inspect|plan|apply|resume|status ...  Save this computer's choices and restore them (profile help)\n";

bool popFlag(QStringList &args, const QString &flag) {
    return args.removeAll(flag) > 0;
}

QString popOption(QStringList &args, const QString &flag) {
    const int at = args.indexOf(flag);
    if (at < 0 || at + 1 >= args.size())
        return {};
    const QString value = args[at + 1];
    args.remove(at, 2);
    return value;
}

template <typename Fn>
Transaction waitFor(Fn start) {
    // A callback may run before start() returns, when a value needs no process,
    // and quitting a loop that has not started yet would leave it waiting forever.
    Transaction result;
    QEventLoop loop;
    bool done = false;
    start([&](const Transaction &tx) {
        result = tx;
        done = true;
        loop.quit();
    });
    if (!done)
        loop.exec();
    return result;
}

ReadResult readBlocking(AppCore &core, const QString &id) {
    ReadResult result;
    QEventLoop loop;
    bool done = false;
    core.engine.read(id, [&](const ReadResult &r) {
        result = r;
        done = true;
        loop.quit();
    });
    if (!done)
        loop.exec();
    return result;
}

QVariantList choicesBlocking(AppCore &core, const QString &id) {
    QVariantList result;
    QEventLoop loop;
    bool done = false;
    core.engine.readChoices(id, [&](const QVariantList &choices) {
        result = choices;
        done = true;
        loop.quit();
    });
    if (!done)
        loop.exec();
    return result;
}

int cmdUpdate(const Env &env, const QStringList &args, bool yes, bool json) {
    const QString action = args.value(1, QStringLiteral("check"));
    if (action != QLatin1String("check") && action != QLatin1String("install")) {
        err() << Usage;
        return 1;
    }
    CommandRunner runner(env);
    // A copy a package repository installed updates with the system; a GitHub copy, here.
    const Updater::Source source = Updater::sourceBlocking(runner);
    if (source.fromRepository()) {
        const QString current = Updater::currentVersion();
        const bool waiting = Updater::isNewer(source.version, current);
        if (json) {
            printJson(QJsonObject{{"current", current}, {"repository", source.repository}, {"repositoryVersion", source.version}, {"updateAvailable", waiting}});
        } else {
            out() << "This copy of Omarchy Control came from the " << source.repository << " package repository and updates with the system.\n";
            if (waiting)
                out() << "Version " << source.version << " is waiting there. You have " << current << ".\n";
            out() << "Update it with: omarchy update\n";
            out().flush();
        }
        return action == QLatin1String("install") ? 1 : 0;
    }
    const Updater::Check check = Updater::fetchBlocking(runner);
    if (check.outcome == Updater::Check::Failed) {
        err() << check.error << "\n";
        return 1;
    }
    const QString current = Updater::currentVersion();
    const QString latest = check.release.version;
    const bool available = check.outcome == Updater::Check::Found && Updater::isNewer(latest, current);
    if (action == QLatin1String("check") && json) {
        printJson(QJsonObject{{"current", current}, {"latest", latest}, {"updateAvailable", available}, {"url", check.release.pageUrl}, {"notes", check.release.notes}});
        return 0;
    }
    if (check.outcome == Updater::Check::NoReleases) {
        out() << "No releases have been published yet.\n";
        out().flush();
        return 0;
    }
    if (!available) {
        out() << "Omarchy Control " << current << " is up to date.\n";
        out().flush();
        return 0;
    }
    if (action == QLatin1String("check")) {
        out() << "Version " << latest << " is available. You have " << current << ".\nRun: omarchy-control update install\n";
        out().flush();
        return 0;
    }
    QString error;
    const bool installed = Updater::install(runner, check.release, yes, &error, [](const QString &line) {
        out() << line << "\n";
        out().flush();
    });
    if (!installed) {
        err() << error << "\n";
        return 1;
    }
    out() << "Updated to " << latest << ". Restart Omarchy Control to use it.\n";
    out().flush();
    return 0;
}

int cmdCatalog(AppCore &core, bool json) {
    if (json)
        core.capabilities.scanServicesBlocking();
    QJsonArray rows;
    for (const auto &entry : core.catalog.entries()) {
        const auto availability = core.capabilities.availability(entry);
        QJsonObject row;
        row["id"] = entry.id;
        row["page"] = entry.page;
        row["section"] = entry.section;
        row["label"] = entry.label;
        row["type"] = entry.type;
        row["integration"] = entry.integration;
        row["available"] = availability.available;
        if (!availability.available)
            row["reason"] = availability.reason;
        rows.append(row);
    }
    if (json) {
        printJson(rows);
    } else {
        for (const auto &value : rows) {
            const auto row = value.toObject();
            out() << row.value("id").toString().leftJustified(42) << row.value("type").toString().leftJustified(8) << row.value("label").toString() << "\n";
        }
    }
    return 0;
}

int cmdSearch(AppCore &core, const QString &query, bool json) {
    QJsonArray rows;
    for (const auto &hit : core.catalog.search(query, 15)) {
        QJsonObject row;
        row["id"] = hit.entry->id;
        row["label"] = hit.entry->label;
        row["page"] = hit.entry->page;
        row["score"] = hit.score;
        rows.append(row);
    }
    if (json)
        printJson(rows);
    else
        for (const auto &value : rows)
            out() << value.toObject().value("id").toString().leftJustified(42) << value.toObject().value("label").toString() << "\n";
    return 0;
}

int cmdGet(AppCore &core, const QString &id, bool json) {
    const CatalogEntry *entry = core.catalog.find(id);
    if (!entry || !entry->isSetting()) {
        err() << "Unknown setting: " << id << "\n";
        return 1;
    }
    const ReadResult result = readBlocking(core, id);
    const QVariantList choices = choicesBlocking(core, id);
    QJsonObject row;
    row["id"] = id;
    row["status"] = result.status;
    row["value"] = result.value;
    row["display"] = core.engine.displayValue(*entry, result.value, choices);
    if (!result.source.isEmpty())
        row["source"] = result.source;
    if (!result.reason.isEmpty())
        row["reason"] = result.reason;
    if (!result.extra.isEmpty())
        row["details"] = QJsonObject::fromVariantMap(result.extra);
    if (json)
        printJson(row);
    else if (result.status == QLatin1String("ok"))
        out() << row.value("display").toString() << "\n";
    else
        err() << result.status << ": " << result.reason << "\n";
    return result.status == QLatin1String("ok") || result.status == QLatin1String("custom") ? 0 : 1;
}

int cmdPlan(AppCore &core, const QString &id, const QString &value, bool json) {
    const ChangePlan plan = core.engine.plan(id, value, choicesBlocking(core, id));
    if (json) {
        printJson(plan.toJson());
    } else if (plan.ok) {
        out() << "OK: " << id << " = " << plan.normalized << "\n";
        for (const auto &effect : plan.effects)
            out() << "  " << effect << "\n";
        if (!plan.confirmText.isEmpty())
            out() << "  Needs --yes: " << plan.confirmText << "\n";
    }
    if (!plan.ok && !json)
        err() << plan.error << "\n";
    return plan.ok ? 0 : 1;
}

int report(const Transaction &tx, bool json) {
    const bool ok = tx.phase == QLatin1String("committed");
    if (json)
        printJson(txJson(tx));
    else if (ok)
        out() << tx.label << ": " << tx.before << " -> " << tx.after << " (verified, transaction " << tx.id << ")\n";
    if (!ok && !json)
        err() << tx.phase << ": " << tx.message << "\n";
    return ok ? 0 : 1;
}

int cmdApply(AppCore &core, const QString &id, const QString &value, bool yes, bool json) {
    const ChangePlan plan = core.engine.plan(id, value, choicesBlocking(core, id));
    if (!plan.ok) {
        err() << plan.error << "\n";
        return 1;
    }
    if (!plan.confirmText.isEmpty() && !yes) {
        err() << plan.confirmText << "\nRe-run with --yes to go ahead.\n";
        return 1;
    }
    core.capabilities.scanServicesBlocking();
    const Transaction tx = waitFor([&](auto done) { core.engine.apply(id, value, done); });
    return report(tx, json);
}

int cmdHistory(AppCore &core, bool json) {
    QJsonArray rows;
    for (const auto &tx : core.coordinator.history())
        rows.append(tx.toJson());
    if (json) {
        printJson(rows);
        return 0;
    }
    for (const auto &value : rows) {
        const auto row = value.toObject();
        out() << row.value("id").toString() << "  " << row.value("at").toString() << "  " << row.value("phase").toString().leftJustified(12)
              << row.value("label").toString() << ": " << row.value("before").toString() << " -> " << row.value("after").toString() << "\n";
    }
    return 0;
}

int cmdDoctor(AppCore &core, bool json) {
    core.capabilities.scanServicesBlocking();
    const QString version = core.capabilities.versions().value("omarchy").toString();
    QJsonObject report;
    report["omarchy"] = version;
    report["hyprland"] = core.capabilities.versions().value("hyprland").toString();
    const bool compatible = Compat::supportsOmarchy(version);
    report["compatible"] = compatible;
    report["changedCommands"] = QJsonArray::fromStringList(core.compat.changedCommands(core.capabilities.versions().value("hyprland").toString()));
    report["capabilities"] = QJsonObject::fromVariantMap(core.capabilities.values());
    const auto moduleState = HyprModule(core.env).state();
    report["ownedLuaModule"] = moduleState == HyprModule::Absent ? "absent" : moduleState == HyprModule::Ours ? "ours" : "modified-by-user";
    report["ownedLuaImport"] = HyprModule(core.env).importInstalled();

    QJsonArray reads;
    int ok = 0, unavailable = 0, failed = 0;
    for (const auto &entry : core.catalog.entries()) {
        if (!entry.isSetting())
            continue;
        const ReadResult result = readBlocking(core, entry.id);
        QJsonObject row;
        row["id"] = entry.id;
        row["status"] = result.status;
        if (!result.reason.isEmpty())
            row["reason"] = result.reason;
        reads.append(row);
        if (result.status == QLatin1String("ok") || result.status == QLatin1String("custom"))
            ++ok;
        else if (result.status == QLatin1String("unavailable"))
            ++unavailable;
        else
            ++failed;
    }
    report["reads"] = reads;
    report["readSummary"] = QJsonObject{{"ok", ok}, {"unavailable", unavailable}, {"failed", failed}};

    // Resolves every route to an executable. Nothing here launches anything.
    QJsonArray missing;
    const bool hasUwsm = core.capabilities.hasCommand("uwsm-app");
    int routes = 0;
    for (const auto &entry : core.catalog.entries()) {
        if (!entry.isAction() || entry.launch.value("kind").toString() == QLatin1String("page"))
            continue;
        if (core.capabilities.availability(entry).kind == "version")
            continue;
        ++routes;
        const QStringList argv = HelperLauncher::resolve(entry.launch, core.env, hasUwsm);
        if (argv.isEmpty() || !core.capabilities.hasCommand(argv.first()))
            missing.append(QJsonObject{{"id", entry.id}, {"command", argv.value(0)}});
    }
    report["routes"] = QJsonObject{{"checked", routes}, {"unresolved", missing}};

    QByteArray check;
    FileOps::readFile(core.env.appStateDir + "/display-recovery-check.json", &check);
    report["displayRecoveryCheck"] = QJsonDocument::fromJson(check).object();

    int interrupted = 0;
    for (const auto &tx : core.coordinator.history())
        if (!tx.finished())
            ++interrupted;
    report["unfinishedTransactions"] = interrupted;

    if (json) {
        printJson(report);
    } else {
        out() << "Omarchy " << version << (compatible ? " (reviewed baseline)\n" : " (outside the reviewed baseline)\n");
        out() << "Hyprland " << report["hyprland"].toString() << ", shell " << (core.capabilities.has("shell") ? "responding" : "not responding") << "\n";
        out() << "Settings read: " << ok << " ok, " << unavailable << " not applicable here, " << failed << " failed\n";
        for (const auto &value : reads)
            if (value.toObject().value("status").toString() == QLatin1String("unknown"))
                out() << "  " << value.toObject().value("id").toString() << ": " << value.toObject().value("reason").toString() << "\n";
        out() << "Commands changed since testing: " << report["changedCommands"].toArray().size() << "\n";
        out() << "Routes resolved: " << routes - missing.size() << "/" << routes << " (none launched)\n";
        out() << "Owned Lua module: " << report["ownedLuaModule"].toString() << ", import " << (report["ownedLuaImport"].toBool() ? "present" : "not added") << "\n";
        out() << "Display recovery check: " << (report["displayRecoveryCheck"].toObject().value("passed").toBool() ? "passed" : "not passed; display editing locked") << "\n";
    }
    return failed == 0 && compatible ? 0 : 1;
}

int cmdCoverage(AppCore &core, QStringList args, bool json) {
    const bool live = popFlag(args, "--live");
    QString inventoryPath = popOption(args, "--inventory");
    Coverage::Result result;
    if (live) {
        const auto command = core.runner.runBlocking({"omarchy", "commands", "--json", "--all"}, CommandOptions{30000});
        if (!command.ok()) {
            err() << command.describe("omarchy") << "\n";
            return 1;
        }
        const auto commands = QJsonDocument::fromJson(command.out).object().value("commands").toArray();
        if (commands.isEmpty()) {
            err() << "No commands returned by omarchy commands\n";
            return 1;
        }
        const QString menuPath = core.env.omarchyPath + "/default/omarchy/omarchy-menu.jsonc";
        QJsonArray entries;
        if (QFile::exists(menuPath)) {
            QByteArray source;
            FileOps::readFile(menuPath, &source);
            const auto menu = QJsonDocument::fromJson(FileOps::stripJsonComments(source)).object();
            if (menu.isEmpty()) {
                err() << "Cannot read stock menu " << menuPath << "\n";
                return 1;
            }
            for (auto it = menu.begin(); it != menu.end(); ++it) {
                auto row = it.value().toObject();
                row.insert("id", it.key());
                entries.append(row);
            }
        }
        result = Coverage::reconcile(core.catalog, {{"commands", commands}, {"menu_entries", entries}});
    } else if (!inventoryPath.isEmpty()) {
        QByteArray contents;
        if (!FileOps::readFile(inventoryPath, &contents)) {
            err() << "Cannot read " << inventoryPath << "\n";
            return 1;
        }
        result = Coverage::reconcile(core.catalog, QJsonDocument::fromJson(contents).object());
    }
    QJsonObject evidence;
    const QString evidencePath = popOption(args, "--evidence");
    if (!evidencePath.isEmpty()) {
        QByteArray contents;
        if (FileOps::readFile(evidencePath, &contents))
            evidence = QJsonDocument::fromJson(contents).object();
    }
    QHash<QString, int> byMode;
    for (const auto &entry : core.catalog.entries())
        byMode[entry.integration]++;
    QJsonObject modes;
    for (auto it = byMode.constBegin(); it != byMode.constEnd(); ++it)
        modes[it.key()] = it.value();
    QJsonObject report;
    report["entries"] = int(core.catalog.entries().size());
    report["modes"] = modes;
    report["claimedCommands"] = result.claimedCommands;
    report["excludedCommands"] = result.excludedCommands;
    report["claimedMenu"] = result.claimedMenu;
    report["excludedMenu"] = result.excludedMenu;
    report["unclassifiedCommands"] = QJsonArray::fromStringList(result.unclassifiedCommands);
    report["unclassifiedMenu"] = QJsonArray::fromStringList(result.unclassifiedMenu);
    report["exclusions"] = core.catalog.exclusions();
    report["ledger"] = Coverage::ledger(core.catalog, evidence);
    if (json) {
        printJson(report);
    } else {
        out() << "Catalog entries: " << report["entries"].toInt() << "\n";
        for (auto it = modes.constBegin(); it != modes.constEnd(); ++it)
            out() << "  " << it.key().leftJustified(18) << it.value().toInt() << "\n";
        out() << "Commands: " << result.claimedCommands << " routed, " << result.excludedCommands << " excluded with a reason, " << result.unclassifiedCommands.size() << " unclassified\n";
        out() << "Menu rows: " << result.claimedMenu << " routed, " << result.excludedMenu << " excluded with a reason, " << result.unclassifiedMenu.size() << " unclassified\n";
        for (const auto &route : result.unclassifiedCommands)
            out() << "  unclassified: " << route << "\n";
        for (const auto &id : result.unclassifiedMenu)
            out() << "  unclassified: " << id << "\n";
    }
    return result.unclassifiedCommands.isEmpty() && result.unclassifiedMenu.isEmpty() ? 0 : 1;
}

int cmdIntegrateMenu(AppCore &core, bool remove) {
    const QString path = core.env.configHome + "/omarchy/extensions/omarchy-menu.jsonc";
    QByteArray contents;
    if (!FileOps::readFile(path, &contents))
        FileOps::readFile(core.env.omarchyPath + "/config/omarchy/extensions/omarchy-menu.jsonc", &contents);
    if (contents.trimmed().isEmpty())
        contents = "{\n}\n";
    QString error;
    const QStringList key{"omarchy-control"};
    const bool edited = remove ? FileOps::jsonRemove(&contents, key, &error)
                               : FileOps::jsonSet(&contents, key, QJsonObject{{"icon", QString::fromUtf8("\xef\x80\x93")}, {"label", "Control Center"}, {"description", "Omarchy Control"}, {"action", "omarchy-control open"}}, &error);
    if (!edited || !FileOps::atomicWrite(path, contents, &error, 0644)) {
        err() << error << "\n";
        return 1;
    }
    core.runner.runBlocking({"omarchy", "menu", "refresh"}, CommandOptions{3000});
    out() << (remove ? "Removed the Omarchy menu entry.\n" : "Added Control Center to the Omarchy menu. Your other entries are unchanged.\n");
    return 0;
}

int cmdSelftestDisplay(AppCore &core, bool json) {
    core.capabilities.scanServicesBlocking();
    if (!core.capabilities.has("hyprland")) {
        err() << "Hyprland is not reachable from here.\n";
        return 1;
    }
    DisplayProvider provider(&core.runner, &core.coordinator);
    bool passed = false;
    QString detail;
    QEventLoop loop;
    QObject::connect(&provider, &DisplayProvider::checkFinished, &loop, [&](bool ok, const QString &text) {
        passed = ok;
        detail = text;
        loop.quit();
    });
    QObject::connect(&provider, &DisplayProvider::changed, &loop, [&] {
        if (provider.status() == QLatin1String("ok") && provider.checkState() == QLatin1String("idle"))
            provider.runRecoveryCheck();
    });
    QTimer::singleShot(30000, &loop, [&] {
        detail = "The check timed out.";
        loop.quit();
    });
    provider.refresh();
    loop.exec();
    if (json)
        printJson(QJsonObject{{"passed", passed}, {"detail", detail}});
    else
        (passed ? out() : err()) << detail << "\n";
    return passed ? 0 : 1;
}

int cmdCompat(AppCore &core, const QStringList &args, bool json) {
    core.capabilities.scanServicesBlocking();
    const QString hyprland = core.capabilities.versions().value("hyprland").toString();
    if (args.value(1) == QLatin1String("accept")) {
        core.compat.acceptAll(hyprland);
        out() << "Changes resumed for every command that changed. Check the results of what you change next.\n";
        return 0;
    }
    const QStringList changed = core.compat.changedCommands(hyprland);
    if (json) {
        printJson(QJsonObject{{"changed", QJsonArray::fromStringList(changed)}, {"baseline", core.compat.baseline()}});
    } else if (changed.isEmpty()) {
        out() << "Every command behind a setting matches what was tested (" << core.compat.baseline() << ").\n";
    } else {
        out() << "Changed since testing; these settings read normally, but changes are paused:\n";
        for (const auto &name : changed)
            out() << "  " << name << "\n";
        out() << "Run `omarchy-control compat accept` after reviewing.\n";
    }
    return changed.isEmpty() ? 0 : 1;
}

// Waits for a provider's next message, which is how these report an outcome.
template <typename Provider, typename Start>
int providerResult(Provider &provider, Start start, bool json) {
    bool isError = true;
    QString text = QStringLiteral("Timed out.");
    QEventLoop loop;
    bool answered = false;
    QObject::connect(&provider, &Provider::message, &loop, [&](const QString &message, bool error) {
        text = message;
        isError = error;
        answered = true;
        loop.quit();
    });
    QTimer::singleShot(30000, &loop, &QEventLoop::quit);
    start();
    // A refusal can arrive before start() returns, and quitting a loop that has not
    // started would leave it waiting out the whole timeout.
    if (!answered)
        loop.exec();
    if (json)
        printJson(QJsonObject{{"ok", !isError}, {"message", text}});
    else
        (isError ? err() : out()) << text << "\n";
    return isError ? 1 : 0;
}

int cmdShortcut(AppCore &core, const QStringList &args, bool json, bool yes) {
    ShortcutsProvider provider(&core.runner, &core.coordinator);
    const QString verb = args.value(1);
    if (verb == QLatin1String("add") && args.size() == 5) {
        return providerResult(provider, [&] { provider.addBinding(args[2], args[3], args[4], yes); }, json);
    }
    if (verb == QLatin1String("remove") && args.size() == 3)
        return providerResult(provider, [&] { provider.removeBinding(args[2]); }, json);
    err() << "Usage: omarchy-control shortcut add <keys> <description> <command> [--yes] | remove <keys>\n";
    return 1;
}

int cmdRule(AppCore &core, const QStringList &args, bool json) {
    WindowRulesProvider provider(&core.runner, &core.coordinator);
    const QString verb = args.value(1);
    if (verb == QLatin1String("add") && (args.size() == 4 || args.size() == 5))
        return providerResult(provider, [&] { provider.addRule(args[2], args[3], args.value(4)); }, json);
    if (verb == QLatin1String("remove") && args.size() == 3) {
        bool ok = false;
        const int index = args[2].toInt(&ok);
        static const QRegularExpression digits("\\A[0-9]+\\z");
        if (ok && digits.match(args[2]).hasMatch())
            return providerResult(provider, [&] { provider.removeRule(index); }, json);
        if (json) printJson(QJsonObject{{"ok", false}, {"message", "A rule index must be a nonnegative integer from rule list."}});
        else err() << "A rule index must be a nonnegative integer from rule list.\n";
        return 1;
    }
    if (verb == QLatin1String("list") && args.size() == 2) {
        printJson(QJsonArray::fromVariantList(provider.rules()));
        return 0;
    }
    err() << "Usage: omarchy-control rule add <class> <float|tile|workspace|opacity|noblur> [value] | remove <index> | list\n";
    return 1;
}

// A headless preview, for scripts and for proving recovery. Without --keep or --revert
// it does nothing further, which is the point: the watchdog restores on its own.
int cmdDisplayPreview(AppCore &core, const QStringList &args, bool json) {
    if (args.value(1) != QLatin1String("preview") || args.size() < 5) {
        err() << "Usage: omarchy-control display preview <output> <x> <y> [--keep|--revert]\n";
        return 1;
    }
    core.capabilities.scanServicesBlocking();
    DisplayProvider provider(&core.runner, &core.coordinator);
    QEventLoop ready;
    QObject::connect(&provider, &DisplayProvider::changed, &ready, [&] {
        if (provider.status() != QLatin1String("loading") && provider.editingUnlocked())
            ready.quit();
    });
    QTimer::singleShot(4000, &ready, &QEventLoop::quit);
    provider.refresh();
    ready.exec();
    if (!provider.editingUnlocked()) {
        err() << "Run `omarchy-control selftest display` first.\n";
        return 1;
    }
    QVariantList layout = provider.monitors();
    bool found = false;
    for (auto &row : layout) {
        auto map = row.toMap();
        if (map.value("output").toString() == args[2]) {
            map["x"] = args[3].toInt();
            map["y"] = args[4].toInt();
            row = map;
            found = true;
        }
    }
    const QString problem = found ? provider.validateLayout(layout) : QStringLiteral("No such display.");
    if (!problem.isEmpty()) {
        err() << problem << "\n";
        return 1;
    }
    const bool keep = args.contains("--keep"), revert = args.contains("--revert");
    bool isError = false;
    QString text;
    QEventLoop loop;
    QObject::connect(&provider, &DisplayProvider::previewChanged, &loop, [&] {
        if (provider.previewing() && keep)
            provider.keep();
        else if (provider.previewing() && revert)
            provider.revert();
    });
    bool answered = false;
    QObject::connect(&provider, &DisplayProvider::message, &loop, [&](const QString &message, bool error) {
        text = message;
        isError = error;
        answered = true;
        loop.quit();
    });
    QTimer::singleShot(40000, &loop, &QEventLoop::quit);
    provider.preview(layout);
    if (!answered)
        loop.exec();
    if (json)
        printJson(QJsonObject{{"ok", !isError}, {"message", text}});
    else
        (isError ? err() : out()) << text << "\n";
    return isError ? 1 : 0;
}

int cmdPlugin(AppCore &core, const QStringList &args, bool json) {
    PluginsProvider provider(&core.runner, &core.coordinator);
    const QString verb = args.value(1);
    if ((verb == QLatin1String("enable") || verb == QLatin1String("disable")) && args.size() == 3)
        return providerResult(provider, [&] { provider.setEnabled(args[2], verb == QLatin1String("enable")); }, json);
    err() << "Usage: omarchy-control plugin enable|disable <id>\n";
    return 1;
}

int cmdWidget(AppCore &core, const QStringList &args, bool json) {
    if (args.value(1) != QLatin1String("move") || args.size() != 7) {
        err() << "Usage: omarchy-control widget move <id> <section> <index> <from-section> <from-index>\n";
        return 1;
    }
    PluginsProvider provider(&core.runner, &core.coordinator);
    bool indexOk = false, sourceOk = false;
    const int index = args[4].toInt(&indexOk), source = args[6].toInt(&sourceOk);
    static const QRegularExpression integer("\\A[0-9]+\\z");
    if (!indexOk || !sourceOk || !integer.match(args[4]).hasMatch() || !integer.match(args[6]).hasMatch()) {
        if (json) printJson(QJsonObject{{"ok", false}, {"message", "Widget indices must be nonnegative integers."}});
        else err() << "Widget indices must be nonnegative integers.\n";
        return 1;
    }
    return providerResult(provider, [&] { provider.moveWidget(args[2], args[3], index, args[5], source); }, json);
}

// Opens a catalog route. Reports only that it opened; what happens next is the
// helper's business, and a consequential route needs --yes first.
int cmdLaunch(AppCore &core, const QString &id, bool yes, bool json) {
    const CatalogEntry *entry = core.catalog.find(id);
    if (!entry || !entry->isAction()) {
        err() << "Unknown route: " << id << "\n";
        return 1;
    }
    if (!entry->confirm.isEmpty() && !yes) {
        QString error;
        const auto prompt = id == "update.config.dock" ? HelperLauncher::dockResetPreview(core.env, &error) : entry->confirmText;
        if (!error.isEmpty()) {
            err() << error << "\n";
            return 1;
        }
        err() << prompt << "\nRe-run with --yes to go ahead.\n";
        return 1;
    }
    HelperLauncher launcher(&core.runner, &core.capabilities);
    HelperLauncher::Outcome outcome;
    QEventLoop loop;
    bool done = false;
    launcher.launch(*entry, [&](const HelperLauncher::Outcome &o) {
        outcome = o;
        done = true;
        loop.quit();
    });
    if (!done)
        loop.exec();
    if (json)
        printJson(QJsonObject{{"opened", outcome.opened}, {"message", outcome.message}});
    else
        (outcome.opened ? out() : err()) << outcome.message << "\n";
    return outcome.opened ? 0 : 1;
}

int cmdIcons(AppCore &core, const QStringList &args, bool yes, bool json) {
    const QString action = args.value(1);
    if (action == QLatin1String("list")) {
        QStringList diagnostics;
        const QVariantList packs = core.icons.listJson(&diagnostics);
        if (json) {
            QJsonObject row;
            row["packs"] = QJsonArray::fromVariantList(packs);
            row["problems"] = QJsonArray::fromStringList(diagnostics);
            printJson(row);
            return 0;
        }
        for (const auto &pack : packs)
            out() << pack.toMap().value("id").toString() << "\t" << pack.toMap().value("name").toString() << "\n";
        for (const auto &problem : diagnostics)
            err() << problem << "\n";
        return 0;
    }
    if (action == QLatin1String("reapply")) {
        // Runs from a hook with no one watching, so a changed Omarchy pauses it just as it
        // pauses the setting in the window.
        if (const CatalogEntry *entry = core.catalog.find("appearance.icons")) {
            const QString changed = core.compat.changedFor(*entry, {});
            if (!changed.isEmpty()) {
                err() << "Not reapplying: Omarchy's " << changed << " changed since this was tested.\n";
                return 0;
            }
        }
        QString message;
        const int code = core.icons.reapply(&message, args.value(2));
        if (!message.isEmpty())
            err() << message << "\n";
        return code;
    }
    if (action == QLatin1String("remove") && args.size() >= 3) {
        const IconThemeProvider::Removal plan = core.icons.planRemoval(args[2]);
        if (!plan.ok) {
            err() << plan.reason << "\n";
            return 1;
        }
        if (!yes) {
            err() << plan.name << " (" << plan.path << ") would move to the Trash. Re-run with --yes to go ahead.\n";
            return 1;
        }
        Transaction result;
        QEventLoop loop;
        core.icons.removePack(args[2], [&](const Transaction &tx) {
            result = tx;
            loop.quit();
        });
        if (result.phase.isEmpty())
            loop.exec();
        const bool ok = result.phase == QLatin1String("committed");
        if (json)
            printJson(QJsonObject{{"ok", ok}, {"id", result.id}, {"message", result.message}});
        else
            (ok ? out() : err()) << (ok ? "Moved " + plan.name + " to the Trash. Undo with: omarchy-control undo " + result.id : result.message) << "\n";
        return ok ? 0 : 1;
    }
    if (action == QLatin1String("layer")) {
        const QString verb = args.value(2, QStringLiteral("status"));
        if (verb == QLatin1String("sync")) {
            QString message;
            const int code = core.icons.syncLayer(args.contains(QStringLiteral("--if-stale")), &message);
            if (!message.isEmpty())
                err() << message << "\n";
            return code;
        }
        if (verb != QLatin1String("status")) {
            err() << Usage;
            return 1;
        }
        const QVariantMap state = core.icons.layerState();
        if (json) {
            QJsonObject row = QJsonObject::fromVariantMap(state);
            row["folder"] = IconLayer::folder(core.env);
            row["reason"] = IconThemeProvider::layerReason(state);
            printJson(row);
            return 0;
        }
        out() << "Launcher icons: " << (state.value("enabled").toBool() ? "on" : "off") << "\n";
        if (state.value("built").toBool())
            out() << state.value("pack").toString() << " covers " << state.value("fromPack").toInt() << " of " << state.value("total").toInt()
                  << " app icons; " << state.value("own").toInt() << " use the app's own, " << state.value("missing").toInt() << " have none.\n";
        else
            out() << "No layer is built.\n";
        const QString reason = IconThemeProvider::layerReason(state);
        if (!reason.isEmpty())
            out() << reason << "\n";
        return 0;
    }
    if (action == QLatin1String("iconic")) {
        const QString verb = args.value(2, QStringLiteral("status"));
        QString message;
        int code = 0;
        if (verb == QLatin1String("retire")) {
            code = core.icons.retireIconic(&message);
        } else if (verb == QLatin1String("restore")) {
            code = core.icons.restoreIconic(&message);
        } else if (verb == QLatin1String("status")) {
            const QStringList paths = IconLayer::iconicPaths(core.env);
            if (json) {
                printJson(QJsonObject{{"present", QJsonArray::fromStringList(paths)}, {"retired", IconLayer::iconicRetired(core.env)}});
                return 0;
            }
            message = paths.isEmpty() ? QStringLiteral("Iconic's files are not here.") : "Iconic's files: " + paths.join(", ");
            if (IconLayer::iconicRetired(core.env))
                message += "\nAn earlier hand-over is kept and can be restored.";
        } else {
            err() << Usage;
            return 1;
        }
        (code == 0 ? out() : err()) << message << "\n";
        return code;
    }
    if (action == QLatin1String("remove-integration")) {
        QString message;
        const int code = core.icons.removeIntegration(&message);
        out() << message << "\n";
        return code;
    }
    if (action == QLatin1String("import") && args.size() >= 3) {
        for (const auto &message : core.coordinator.recoverInterrupted())
            err() << message << "\n";
        IconThemeImporter importer(core.env, &core.coordinator);
        for (const auto &message : importer.recoverStaging())
            err() << message << "\n";
        QEventLoop loop;
        QObject::connect(&importer, &IconThemeImporter::finished, &loop, &QEventLoop::quit);
        // An archive only knows what it holds once unpacked, so the question can come later.
        bool declined = false;
        const auto answer = [&] {
            if (importer.state() != QLatin1String("confirm"))
                return;
            if (yes) {
                importer.confirm();
                return;
            }
            err() << importer.message() << "\nRe-run with --yes to go ahead.\n";
            declined = true;
            importer.cancel();
            loop.quit();
        };
        QObject::connect(&importer, &IconThemeImporter::changed, &loop, answer, Qt::QueuedConnection);
        importer.choosePath(args[2]);
        answer();
        if (declined)
            return 1;
        if (importer.busy() || importer.state() == QLatin1String("confirm"))
            loop.exec();
        if (declined)
            return 1;
        const bool ok = importer.state() == QLatin1String("imported");
        if (json) {
            QJsonObject row;
            row["ok"] = ok;
            row["id"] = importer.themeId();
            row["name"] = importer.themeName();
            row["message"] = importer.message();
            printJson(row);
        } else if (ok) {
            out() << importer.message() << "\n";
        } else {
            err() << importer.message() << "\n";
        }
        return ok ? 0 : 1;
    }
    err() << Usage;
    return 1;
}

// Waits for a change the coordinator runs, and reports it as every other command does.
int finishChange(AppCore &core, const std::function<void(ChangeCoordinator::Finished)> &start, bool json) {
    Q_UNUSED(core);
    Transaction result;
    QEventLoop loop;
    start([&](const Transaction &tx) {
        result = tx;
        loop.quit();
    });
    if (result.phase.isEmpty())
        loop.exec();
    const bool ok = result.phase == QLatin1String("committed");
    if (json)
        printJson(QJsonObject{{"ok", ok}, {"id", result.id}, {"message", result.message}});
    else
        (ok ? out() : err()) << (ok ? "Done. Undo with: omarchy-control undo " + result.id : result.message) << "\n";
    return ok ? 0 : 1;
}

int cmdApps(AppCore &core, QStringList args, bool json) {
    if (args.value(1) != QLatin1String("launcher")) {
        err() << Usage;
        return 1;
    }
    const QString verb = args.value(2, QStringLiteral("list"));
    const QString id = args.value(3);
    if (verb == QLatin1String("list")) {
        const bool modified = args.contains(QStringLiteral("--modified")), hidden = args.contains(QStringLiteral("--hidden"));
        QJsonArray rows;
        for (const LauncherEditor::Entry &entry : core.launchers.scan()) {
            if ((modified && !entry.modified) || (hidden && entry.visible))
                continue;
            if (json) {
                rows << QJsonObject{{"id", entry.id}, {"name", entry.name}, {"icon", entry.icon}, {"kind", entry.kind}, {"visible", entry.visible},
                                    {"modified", entry.modified}, {"outdated", entry.outdated}, {"omarchyHidden", entry.omarchyHidden}, {"path", entry.path}};
                continue;
            }
            QStringList notes;
            if (entry.modified)
                notes << "changed";
            if (entry.outdated)
                notes << "out of date";
            if (!entry.visible)
                notes << "hidden";
            out() << entry.id << "\t" << entry.name << (notes.isEmpty() ? QString() : "\t(" + notes.join(", ") + ")") << "\n";
        }
        if (json)
            printJson(QJsonObject{{"launchers", rows}});
        return 0;
    }
    if (id.isEmpty()) {
        err() << Usage;
        return 1;
    }
    if (verb == QLatin1String("set")) {
        LauncherEditor::Edit edit;
        const auto option = [&args](const QString &flag) -> std::optional<QString> {
            const qsizetype at = args.indexOf(flag);
            if (at < 0 || at + 1 >= args.size())
                return std::nullopt;
            return args[at + 1];
        };
        edit.name = option(QStringLiteral("--name"));
        if (const auto icon = option(QStringLiteral("--icon"))) {
            // A file is copied in first, so the launcher keeps it if the original moves.
            if (icon->contains('/')) {
                QString error;
                const QString copy = core.launchers.importIcon(QFileInfo(*icon).absoluteFilePath(), &error);
                if (copy.isEmpty()) {
                    err() << error << "\n";
                    return 1;
                }
                edit.icon = copy;
            } else {
                edit.icon = *icon;
            }
        }
        if (args.contains(QStringLiteral("--hide")))
            edit.hidden = true;
        else if (args.contains(QStringLiteral("--show")))
            edit.hidden = false;
        if (!edit.name && !edit.icon && !edit.hidden) {
            err() << "Nothing to change. Use --name, --icon, --hide, or --show.\n";
            return 1;
        }
        return finishChange(core, [&](ChangeCoordinator::Finished done) { core.launchers.apply(id, edit, done); }, json);
    }
    if (verb == QLatin1String("reset"))
        return finishChange(core, [&](ChangeCoordinator::Finished done) { core.launchers.reset(id, done); }, json);
    if (verb == QLatin1String("update"))
        return finishChange(core, [&](ChangeCoordinator::Finished done) { core.launchers.update(id, done); }, json);
    err() << Usage;
    return 1;
}

// ---- My Omarchy profiles ----------------------------------------------------------

QStringList popOptions(QStringList &args, const QString &flag) {
    QStringList values;
    for (int at = args.indexOf(flag); at >= 0 && at + 1 < args.size(); at = args.indexOf(flag)) {
        values << args[at + 1];
        args.remove(at, 2);
    }
    return values;
}

const char ProfileUsage[] =
    "Usage: omarchy-control profile <command>\n\n"
    "  capture <dir> [--category <name>]... [--setting <id>]... [--suggested]\n"
    "                [--inherit <id>]... [--forget <id>]... [--app <package>]... [--suggested-apps]\n"
    "                [--exclude-app <package>]... [--forget-app <package>]... [--resolve-aur]\n"
    "                [--dock] [--launchers] [--associations] [--shortcuts] [--window-rules] [--background]\n"
    "                [--themes] [--bar] [--plugins] [--desktop] [--file ghostty|alacritty]...\n"
    "                [--terminal-configs]\n"
    "                [--name <text>] [--dry-run] [--json]\n"
    "      Save this computer's choices to <dir>/profile.json. A first capture needs a selection;\n"
    "      a later one re-reads what the profile remembers. Categories: appearance, windows,\n"
    "      desktop, input, idle, defaults, language. --app remembers an installed package, CLI tools\n"
    "      included; --suggested-apps takes what is installed beyond Omarchy's defaults;\n"
    "      --exclude-app remembers a package as unwanted, so a restore removes it. --resolve-aur\n"
    "      asks the AUR which saved apps from no configured repository it has: the only network use.\n"
    "      --dock, --launchers, --associations, --shortcuts, --window-rules, and --background remember\n"
    "      those desktop choices, with the files they need. --themes remembers where each theme\n"
    "      installed from Git came from; the selected theme's comes along whenever it is one.\n"
    "      --bar remembers the order and options of Omarchy's own bar widgets; --plugins, which of\n"
    "      Omarchy's own plugins are switched off. --desktop takes all nine. --file carries a\n"
    "      terminal's configuration file when nothing in it runs a program or loads another file.\n"
    "      Without <dir>, capture uses this computer's own profile, which saves versions and\n"
    "      publishes to GitHub; it starts from the newest saved or published version.\n"
    "  inspect [<dir> | --revision <version>] [--json]\n"
    "      Check a profile and show what it holds\n"
    "  plan [<dir> | --revision <version>] [--use-saved <id|all>]... [--keep-local <id|all>]... [--json]\n"
    "      Compare a profile with this computer and save a restore plan. Changes nothing. A\n"
    "      version is a commit from history, saved (the newest here), or published.\n"
    "  apply <plan-id> [--yes] [--partial] [--json]\n"
    "      Restore a reviewed plan. --partial goes ahead when some items are left out. Apps are\n"
    "      installed and removed with pacman in this terminal, which asks before it changes anything.\n"
    "  resume <run-id> [--json]        Continue a restore that stopped\n"
    "  status [--json]                 Show this computer's profile versions and recent restores\n"
    "  save [--message <text>]         Save this computer's profile as a new version, here only\n"
    "  history [--published] [--json]  List the versions saved here, or last seen published\n"
    "  connect <owner/name> [--branch <name>] [--allow-public]\n"
    "  connect --create <name>\n"
    "      Connect a GitHub repository, or create a private one, with GitHub CLI signed in.\n"
    "      A public repository is refused unless --allow-public says so.\n"
    "  diff <version> [<version>]      What changed between two versions; the second defaults to\n"
    "                                  working, this computer's profile as it is now\n"
    "  fetch                           Get the published versions. Changes nothing here.\n"
    "  publish                         Fetch, then add this computer's versions to GitHub\n"
    "  resolve --use-published | --keep-mine\n"
    "      When both sides changed: take the published version here, keeping this computer's\n"
    "      as a version of its own, or save this computer's on top of the published one.\n";

// A value as its row would show it, from the catalog's own choices. Live lists, such as
// themes, are their own labels, so nothing is read to show one.
QString shownValue(AppCore &core, const QString &id, const QString &value) {
    const CatalogEntry *entry = core.catalog.find(id);
    if (!entry)
        return value;
    QVariantList choices;
    for (const QJsonValue &choice : entry->choices)
        choices << QVariantMap{{"value", choice.toObject().value("value").toString()}, {"label", choice.toObject().value("label").toString()}};
    const QString shown = core.engine.displayValue(*entry, value, choices);
    return shown.isEmpty() ? QStringLiteral("(empty)") : shown;
}

QString profileValue(AppCore &core, const QString &id, const ProfileSetting &setting) {
    if (setting.mode == QLatin1String("inherit"))
        return QStringLiteral("this computer's default");
    return shownValue(core, id, setting.value);
}

ProfileRepository::Result waitForRepository(std::function<void(ProfileRepository::Done)> start) {
    ProfileRepository::Result result;
    QEventLoop loop;
    bool done = false;
    start([&](const ProfileRepository::Result &r) {
        result = r;
        done = true;
        loop.quit();
    });
    if (!done)
        loop.exec();
    return result;
}

int reportRepository(const ProfileRepository::Result &result, bool json) {
    if (json) {
        printJson(result.toJson());
    } else if (result.ok) {
        out() << (result.message.isEmpty() ? QStringLiteral("Done.") : result.message) << "\n";
        out().flush();
    } else {
        err() << result.error << "\n";
        for (const QString &problem : result.problems)
            err() << "  " << problem << "\n";
    }
    return result.ok ? 0 : 1;
}

// The profile a command works on: a folder given by name, a version read back from history,
// or this computer's own profile.
bool profileDirectory(AppCore &core, QStringList &args, QString *directory, bool json) {
    const QString revision = popOption(args, "--revision");
    if (!revision.isEmpty()) {
        if (args.size() != 2) {
            err() << ProfileUsage;
            return false;
        }
        const ProfileRepository::Result read = waitForRepository([&](ProfileRepository::Done done) { core.profileRepository.read(revision, done); });
        if (!read.ok) {
            reportRepository(read, json);
            return false;
        }
        *directory = read.directory;
        return true;
    }
    if (args.size() == 3) {
        *directory = args[2];
        return true;
    }
    if (args.size() == 2) {
        *directory = core.profileRepository.workingDirectory();
        return true;
    }
    err() << ProfileUsage;
    return false;
}

int cmdProfileCapture(AppCore &core, QStringList args, bool json) {
    ProfileCapture::Selection selection;
    selection.settings = popOptions(args, "--setting");
    selection.categories = popOptions(args, "--category");
    selection.inherit = popOptions(args, "--inherit");
    selection.forget = popOptions(args, "--forget");
    selection.apps = popOptions(args, "--app");
    selection.excludeApps = popOptions(args, "--exclude-app");
    selection.forgetApps = popOptions(args, "--forget-app");
    selection.suggestedApps = popFlag(args, "--suggested-apps");
    selection.resolveAur = popFlag(args, "--resolve-aur");
    const bool desktop = popFlag(args, "--desktop");
    selection.dock = popFlag(args, "--dock") || desktop;
    selection.launchers = popFlag(args, "--launchers") || desktop;
    selection.associations = popFlag(args, "--associations") || desktop;
    selection.shortcuts = popFlag(args, "--shortcuts") || desktop;
    selection.windowRules = popFlag(args, "--window-rules") || desktop;
    selection.background = popFlag(args, "--background") || desktop;
    selection.themes = popFlag(args, "--themes") || desktop;
    selection.bar = popFlag(args, "--bar") || desktop;
    selection.plugins = popFlag(args, "--plugins") || desktop;
    selection.configFiles = popOptions(args, "--file");
    if (popFlag(args, "--terminal-configs"))
        selection.configFiles << "ghostty" << "alacritty";
    selection.suggested = popFlag(args, "--suggested");
    selection.name = popOption(args, "--name");
    const bool dryRun = popFlag(args, "--dry-run");
    if (args.size() != 3 && args.size() != 2) {
        err() << ProfileUsage;
        return 1;
    }
    const QString directory = args.size() == 3 ? args[2] : core.profileRepository.workingDirectory();
    if (args.size() == 2) {
        // This computer's own profile picks up where its history is, never from nothing.
        const ProfileRepository::Result prepared = waitForRepository([&](ProfileRepository::Done done) { core.profileRepository.prepareWorking(done); });
        if (!prepared.ok)
            return reportRepository(prepared, json);
        if (!prepared.message.isEmpty() && !json)
            out() << prepared.message << "\n";
    }
    bool exists = false;
    const ProfileModel::Parsed parsed = ProfileModel::load(directory, &exists);
    if (exists && !parsed.ok) {
        err() << "The profile in " << directory << " cannot be used, so nothing was written:\n";
        for (const QString &error : parsed.errors)
            err() << "  " << error << "\n";
        return 1;
    }
    if (!exists && selection.isEmpty()) {
        err() << "Choose what to remember: --category <name> (" << ProfileTraits::categories().join(", ")
              << "), --setting <id>, or --suggested for what differs from a fresh installation.\n";
        return 1;
    }
    ProfileCapture::Result result;
    QEventLoop loop;
    bool done = false;
    core.profileCapture.capture(exists ? &parsed.profile : nullptr, selection, [&](const ProfileCapture::Result &r) {
        result = r;
        done = true;
        loop.quit();
    });
    if (!done)
        loop.exec();
    if (!result.ok) {
        err() << result.error << "\n";
        return 1;
    }
    QString error;
    if (!dryRun && !core.profileCapture.save(directory, result, &error)) {
        err() << error << "\n";
        return 1;
    }
    if (json) {
        QJsonObject report = result.toJson();
        report["directory"] = QFileInfo(directory).absoluteFilePath();
        report["written"] = !dryRun && result.changed;
        printJson(report);
        return 0;
    }
    for (const ProfileCapture::Item &item : result.items) {
        if (item.kind == QLatin1String("package")) {
            const auto wanted = [](const ProfilePackage &package) {
                return package.intent == QLatin1String("absent") ? QStringLiteral("unwanted, so a restore removes it") : QStringLiteral("wanted");
            };
            const QString note = item.reason.isEmpty() ? QString() : "  " + item.reason;
            if (item.change == QLatin1String("added"))
                out() << "  + app " << item.label << ": " << wanted(item.packageAfter) << note << "\n";
            else if (item.change == QLatin1String("modified"))
                out() << "  ~ app " << item.label << ": " << wanted(item.packageBefore) << " -> " << wanted(item.packageAfter) << note << "\n";
            else if (item.change == QLatin1String("removed"))
                out() << "  - app " << item.label << ": no longer remembered\n";
            else if (item.change == QLatin1String("kept"))
                out() << "  ! app " << item.label << ": " << item.reason << "\n";
            else if (item.change == QLatin1String("excluded"))
                out() << "  x app " << item.label << ": " << item.reason << "\n";
            else if (item.change == QLatin1String("suggested"))
                out() << "  ? app " << item.label << ": " << item.reason << "\n";
            continue;
        }
        if (item.kind == QLatin1String("desktop")) {
            const QString note = item.reason.isEmpty() ? QString() : "  " + item.reason;
            if (item.change == QLatin1String("added"))
                out() << "  + " << item.label << ": " << item.after.value << "\n";
            else if (item.change == QLatin1String("modified"))
                out() << "  ~ " << item.label << ": " << item.before.value << " -> " << item.after.value << "\n";
            else if (item.change == QLatin1String("removed"))
                out() << "  - " << item.label << ":" << note << "\n";
            else if (item.change == QLatin1String("kept") || item.change == QLatin1String("excluded"))
                out() << (item.change == QLatin1String("kept") ? "  ! " : "  x ") << item.label << ": " << item.reason << "\n";
            else if (item.change == QLatin1String("unchanged") && !item.reason.isEmpty())
                out() << "  = " << item.label << "\n";
            // What was left out of one that is saved, such as a widget from a plugin installed
            // separately, is said under it.
            if (!item.reason.isEmpty() && (item.change == QLatin1String("added") || item.change == QLatin1String("modified") || item.change == QLatin1String("unchanged")))
                out() << "      " << item.reason << "\n";
            continue;
        }
        if (item.change == QLatin1String("added"))
            out() << "  + " << item.label << ": " << profileValue(core, item.id, item.after) << "\n";
        else if (item.change == QLatin1String("modified"))
            out() << "  ~ " << item.label << ": " << profileValue(core, item.id, item.before) << " -> " << profileValue(core, item.id, item.after) << "\n";
        else if (item.change == QLatin1String("removed"))
            out() << "  - " << item.label << ": no longer remembered\n";
        else if (item.change == QLatin1String("kept"))
            out() << "  ! " << item.label << ": " << item.reason << "\n";
        else if (item.change == QLatin1String("excluded"))
            out() << "  x " << item.label << " (" << item.id << "): " << item.reason << "\n";
    }
    const QString file = ProfileModel::manifestPath(QFileInfo(directory).absoluteFilePath());
    const QString held = QStringLiteral("%1 settings, %2 apps, and %3 desktop choices")
                             .arg(result.profile.settings.size())
                             .arg(result.profile.packages.size())
                             .arg(ProfileDesktop::targets(result.profile.desktop).size());
    if (!result.changed)
        out() << "No changes: " << file << " already matches this computer.\n";
    else if (dryRun)
        out() << "Would save " << held << " to " << file << " (dry run; nothing written).\n";
    else
        out() << "Saved " << held << " to " << file << ".\n";
    out().flush();
    return 0;
}

int cmdProfileInspect(AppCore &core, QStringList args, bool json) {
    QString directory;
    if (!profileDirectory(core, args, &directory, json))
        return 1;
    const ProfileModel::Parsed parsed = ProfileModel::load(directory);
    if (!parsed.ok) {
        if (json) {
            printJson(QJsonObject{{"valid", false}, {"errors", QJsonArray::fromStringList(parsed.errors)}});
        } else {
            err() << "This profile cannot be used:\n";
            for (const QString &error : parsed.errors)
                err() << "  " << error << "\n";
        }
        return 1;
    }
    const Profile &profile = parsed.profile;
    QJsonArray settings;
    for (auto it = profile.settings.constBegin(); it != profile.settings.constEnd(); ++it) {
        const CatalogEntry *entry = core.catalog.find(it.key());
        const ProfileTraits traits = entry ? ProfileTraits::of(*entry) : ProfileTraits();
        QJsonObject row{{"id", it.key()}, {"mode", it.value().mode}, {"label", entry ? entry->label : it.key()},
                        {"display", profileValue(core, it.key(), it.value())}, {"known", entry != nullptr},
                        {"portability", traits.portability}, {"category", traits.category}};
        if (it.value().mode == QLatin1String("set"))
            row["value"] = it.value().value;
        settings.append(row);
    }
    const QJsonObject sections{{"packages", profile.packages.size()}, {"desktop", profile.desktop.size()},
                               {"files", profile.files.size()}, {"assets", profile.assets.size()}};
    if (json) {
        printJson(QJsonObject{{"valid", true}, {"name", profile.name}, {"schemaVersion", profile.schemaVersion}, {"source", profile.source},
                              {"digest", profile.digest()}, {"settings", settings}, {"sections", sections}});
        return 0;
    }
    out() << profile.name << " (profile version " << profile.schemaVersion << ")\n";
    if (!profile.source.isEmpty())
        out() << "Saved from Omarchy " << profile.source.value("omarchy").toString("?") << ", Hyprland " << profile.source.value("hyprland").toString("?")
              << ", " << profile.source.value("architecture").toString("?") << "\n";
    for (const QString &category : ProfileTraits::categories() + QStringList{QString()}) {
        bool heading = false;
        for (const QJsonValue &value : settings) {
            const QJsonObject row = value.toObject();
            const bool listed = ProfileTraits::categories().contains(row.value("category").toString());
            if (category.isEmpty() ? listed : row.value("category").toString() != category)
                continue;
            if (!heading) {
                out() << "\n" << (category.isEmpty() ? QStringLiteral("other") : category) << "\n";
                heading = true;
            }
            QString note;
            if (!row.value("known").toBool())
                note = "  (unknown to this version)";
            else if (row.value("portability").toString() != QLatin1String("portable"))
                note = "  (not restored by this version)";
            out() << "  " << row.value("label").toString() << ": " << row.value("display").toString() << note << "\n";
        }
    }
    for (auto it = sections.begin(); it != sections.end(); ++it)
        if (it.value().toInt() > 0)
            out() << "\n" << it.key() << ": " << it.value().toInt() << " saved, not restored by this version yet\n";
    out().flush();
    return 0;
}

void printPlanItems(AppCore &core, const ProfilePlan &plan) {
    const auto group = [&](const QString &title, const std::function<bool(const ProfilePlanItem &)> &which,
                           const std::function<QString(const ProfilePlanItem &)> &line) {
        bool first = true;
        for (const ProfilePlanItem &item : plan.items) {
            if (!which(item))
                continue;
            if (first)
                out() << "\n" << title << "\n";
            first = false;
            out() << "  " << line(item) << "\n";
        }
    };
    const auto change = [&](const ProfilePlanItem &item) {
        if (item.kind == QLatin1String("desktop"))
            return item.label + ": " + ProfileDesktop::summary(item.target, item.current) + " -> " + ProfileDesktop::summary(item.target, item.desired);
        if (item.kind == QLatin1String("package")) {
            if (item.action == QLatin1String("install"))
                return "Install " + item.target + (item.transaction.size() > 1 ? QStringLiteral(", with %1 more packages it needs").arg(item.transaction.size() - 1) : QString());
            if (item.action == QLatin1String("build"))
                return "Build " + item.target + " from the AUR";
            if (item.action == QLatin1String("remove"))
                return "Remove " + item.target;
            if (item.action == QLatin1String("mark-explicit"))
                return "Keep " + item.target + " as an app you want";
            return item.target;
        }
        const QString wanted = item.mode == QLatin1String("inherit") ? QStringLiteral("this computer's default") : shownValue(core, item.target, item.desired);
        return item.label + ": " + shownValue(core, item.target, item.current) + " -> " + wanted;
    };
    group("Will restore", [](const ProfilePlanItem &item) { return item.willRun(); }, change);
    group("Conflicts: choose with --use-saved <id> or --keep-local <id>",
          [](const ProfilePlanItem &item) { return item.status == QLatin1String("conflict") && item.resolution.isEmpty(); },
          [&](const ProfilePlanItem &item) { return change(item) + "  [" + item.target + "] " + item.reason; });
    group("Kept as this computer has it", [](const ProfilePlanItem &item) { return item.resolution == QLatin1String("keep-local"); },
          [&](const ProfilePlanItem &item) { return item.label + ": " + shownValue(core, item.target, item.current); });
    group("Blocked", [](const ProfilePlanItem &item) { return item.status == QLatin1String("blocked"); },
          [](const ProfilePlanItem &item) { return item.label + ": " + item.reason; });
    group("Not restored by this version", [](const ProfilePlanItem &item) { return item.status == QLatin1String("manual"); },
          [](const ProfilePlanItem &item) { return item.label + ": " + item.reason; });
    QStringList effects;
    for (const ProfilePlanItem &item : plan.items) {
        if (!item.willRun())
            continue;
        for (const QString &key : item.activation)
            if (!effects.contains(ProfileTraits::describeActivation(key)))
                effects << ProfileTraits::describeActivation(key);
        // What a restored shortcut runs is part of the review, before anything is bound.
        if (item.kind == QLatin1String("desktop"))
            for (const QString &effect : item.effects)
                if (!effects.contains(effect))
                    effects << effect;
        if (item.needsOwnership && !effects.contains(item.confirmText))
            effects << item.confirmText;
    }
    if (!effects.isEmpty()) {
        out() << "\nWhat restoring also does\n";
        for (const QString &effect : effects)
            out() << "  " << effect << "\n";
    }
    const int unchanged = plan.count("unchanged");
    if (unchanged > 0)
        out() << "\n" << unchanged << " already match.\n";
}

int cmdProfilePlan(AppCore &core, QStringList args, bool json) {
    ProfilePlanner::Options options;
    options.useSaved = popOptions(args, "--use-saved");
    options.keepLocal = popOptions(args, "--keep-local");
    QString directory;
    if (!profileDirectory(core, args, &directory, json))
        return 1;
    ProfilePlan plan;
    QEventLoop loop;
    bool done = false;
    core.profilePlanner.plan(directory, options, [&](const ProfilePlan &p) {
        plan = p;
        done = true;
        loop.quit();
    });
    if (!done)
        loop.exec();
    if (!plan.valid) {
        if (json) {
            printJson(plan.toJson());
        } else {
            err() << "This profile cannot be restored, so nothing was planned:\n";
            for (const QString &error : plan.errors)
                err() << "  " << error << "\n";
        }
        return 1;
    }
    QString error;
    if (!core.profilePlanner.save(plan, &error)) {
        err() << error << "\n";
        return 1;
    }
    if (json) {
        printJson(plan.toJson());
        return 0;
    }
    out() << "Plan " << plan.id << " for " << plan.profileName << ". Nothing has changed yet.\n";
    printPlanItems(core, plan);
    int toRun = 0;
    for (const ProfilePlanItem &item : plan.items)
        toRun += item.willRun() ? 1 : 0;
    if (toRun == 0)
        out() << "\nNothing to restore.\n";
    else
        out() << "\nRestore with: omarchy-control profile apply " << plan.id << " --yes" << (plan.leftOut() > 0 ? " --partial" : "") << "\n";
    out().flush();
    return 0;
}

int reportRun(const ProfileRun &run, bool json) {
    if (run.state.isEmpty()) {
        if (json)
            printJson(QJsonObject{{"ok", false}, {"message", run.message}, {"run", run.id}});
        else
            err() << run.message << "\n";
        return 1;
    }
    const bool fulfilled = run.state == QLatin1String("completed") || run.state == QLatin1String("partial");
    if (json) {
        QJsonObject report = run.toJson();
        report["ok"] = fulfilled;
        printJson(report);
        return fulfilled ? 0 : 1;
    }
    for (const ProfileRunItem &item : run.items) {
        if (item.state == QLatin1String("verified"))
            continue;
        out() << "  " << item.state << ": " << item.label << (item.message.isEmpty() ? QString() : ": " + item.message) << "\n";
    }
    (fulfilled ? out() : err()) << run.message << "\n";
    if (run.resumable())
        out() << "Resume with: omarchy-control profile resume " << run.id << "\n";
    out().flush();
    return fulfilled ? 0 : 1;
}

int waitForRun(AppCore &core, const std::function<void(ProfileRunner::Done)> &start, bool json) {
    QMetaObject::Connection progress;
    if (!json) {
        progress = QObject::connect(&core.profileRunner, &ProfileRunner::itemChanged, [](const ProfileRun &run, int index) {
            const ProfileRunItem &item = run.items[index];
            if (item.state == QLatin1String("running"))
                out() << "  " << item.label << "...\n";
            else if (item.state == QLatin1String("verified"))
                out() << "  verified: " << item.label << "\n";
            else
                out() << "  " << item.state << ": " << item.label << ": " << item.message << "\n";
            out().flush();
        });
    }
    ProfileRun result;
    QEventLoop loop;
    bool done = false;
    start([&](const ProfileRun &run) {
        result = run;
        done = true;
        loop.quit();
    });
    if (!done)
        loop.exec();
    QObject::disconnect(progress);
    return reportRun(result, json);
}

int cmdProfileApply(AppCore &core, QStringList args, bool yes, bool json) {
    const bool partial = popFlag(args, "--partial");
    if (args.size() != 3) {
        err() << ProfileUsage;
        return 1;
    }
    QString error;
    const ProfilePlan plan = core.profilePlanner.load(args[2], &error);
    if (!error.isEmpty() || !plan.valid) {
        err() << (error.isEmpty() ? QStringLiteral("This plan cannot be restored.") : error) << "\n";
        return 1;
    }
    if (!yes) {
        out() << "Plan " << plan.id << " for " << plan.profileName << ":\n";
        printPlanItems(core, plan);
        err() << "\nRe-run with --yes to go ahead.\n";
        return 1;
    }
    // A partial restore is chosen, never fallen into: what is left out was shown first.
    if (plan.leftOut() > 0 && !partial) {
        err() << plan.leftOut() << " items in this plan will not be restored:\n";
        for (const ProfilePlanItem &item : plan.items)
            if (item.status != QLatin1String("unchanged") && !item.willRun())
                err() << "  " << item.label << ": " << (item.status == QLatin1String("conflict") && item.resolution.isEmpty() ? QStringLiteral("unresolved conflict") : item.reason) << "\n";
        err() << "Re-run with --partial to restore the rest, or make a new plan with --use-saved or --keep-local.\n";
        return 1;
    }
    for (const ProfilePlanItem &item : plan.items) {
        if (!json && item.kind == QLatin1String("package") && item.willRun()) {
            out() << "Apps are installed and removed with pacman, in this terminal. sudo may ask for your password, and pacman\n"
                     "shows each transaction and asks before it changes anything.\n";
            break;
        }
    }
    core.profileRunner.setPackageTerminal(true);
    return waitForRun(core, [&](ProfileRunner::Done done) { core.profileRunner.apply(plan, done); }, json);
}

QString shownLabel(AppCore &core, const QString &id) {
    const CatalogEntry *entry = core.catalog.find(id);
    return entry ? entry->label : id;
}

QString versionLine(const ProfileRepository::Version &version) {
    return version.commit.left(7) + "  " + QDateTime::fromSecsSinceEpoch(version.time).toString(QStringLiteral("yyyy-MM-dd HH:mm")) + "  " + version.message;
}

int cmdProfileStatus(AppCore &core, bool json) {
    const bool running = core.coordinator.leaseHeldElsewhere();
    const QList<ProfileRun> runs = core.profileRunner.runs(10);
    ProfileRepository::Status repository;
    QEventLoop loop;
    bool done = false;
    core.profileRepository.status([&](const ProfileRepository::Status &status) {
        repository = status;
        done = true;
        loop.quit();
    });
    if (!done)
        loop.exec();
    if (json) {
        QJsonArray rows;
        for (const ProfileRun &run : runs) {
            QJsonObject row = run.toJson();
            row.remove("items");
            row["resumable"] = run.resumable();
            rows.append(row);
        }
        QJsonObject profile = repository.toJson();
        profile["directory"] = core.profileRepository.workingDirectory();
        printJson(QJsonObject{{"restoreRunning", running}, {"runs", rows}, {"profile", profile}});
        return 0;
    }
    // Saved on this computer, and published to GitHub, are told apart.
    if (!repository.saved.isEmpty())
        out() << "Saved on this computer: " << versionLine(repository.saved) << "\n";
    else if (repository.relation == QLatin1String("unsaved-only"))
        out() << "This computer's profile has not been saved as a version yet.\n";
    else
        out() << "No profile has been saved on this computer.\n";
    if (repository.unsavedChanges && !repository.saved.isEmpty())
        out() << "  It has changes since that version. Save them with: omarchy-control profile save\n";
    if (repository.connection.isEmpty()) {
        out() << "Not connected to GitHub.\n";
    } else {
        out() << "GitHub: " << repository.connection.webUrl() << " (" << (repository.connection.visibility.isEmpty() ? QStringLiteral("visibility unknown") : repository.connection.visibility)
              << "), branch " << repository.connection.branch << "\n";
        if (!repository.published.isEmpty())
            out() << "Published, as last fetched: " << versionLine(repository.published) << "\n";
        const QString relation = repository.relation;
        if (relation == QLatin1String("same"))
            out() << "  Up to date.\n";
        else if (relation == QLatin1String("ahead"))
            out() << "  " << repository.ahead << " version(s) not published yet. Publish with: omarchy-control profile publish\n";
        else if (relation == QLatin1String("behind") || relation == QLatin1String("published-only"))
            out() << "  GitHub has newer versions. Restore one with: omarchy-control profile plan --revision published\n";
        else if (relation == QLatin1String("diverged"))
            out() << "  Both sides changed. Choose with: omarchy-control profile resolve --use-published | --keep-mine\n";
    }
    if (!repository.gitAvailable)
        out() << "Saving versions needs git, which is not installed.\n";
    out() << (running ? "A restore is running now.\n" : "No restore is running.\n");
    for (const ProfileRun &run : runs) {
        out() << run.id << "  " << run.startedAt << "  " << run.state.leftJustified(11) << run.profileName << ": "
              << run.count("verified") << " of " << run.items.size() << " verified\n";
        if (run.resumable() && !running)
            out() << "    Resume with: omarchy-control profile resume " << run.id << "\n";
    }
    out().flush();
    return 0;
}

int cmdProfile(AppCore &core, const QStringList &args, bool yes, bool json) {
    const QString verb = args.value(1);
    if (verb.isEmpty() || verb == QLatin1String("help")) {
        out() << ProfileUsage;
        return 0;
    }
    if (verb == QLatin1String("capture"))
        return cmdProfileCapture(core, args, json);
    if (verb == QLatin1String("inspect"))
        return cmdProfileInspect(core, args, json);
    if (verb == QLatin1String("plan"))
        return cmdProfilePlan(core, args, json);
    if (verb == QLatin1String("apply"))
        return cmdProfileApply(core, args, yes, json);
    if (verb == QLatin1String("resume") && args.size() == 3) {
        core.profileRunner.setPackageTerminal(true);
        return waitForRun(core, [&](ProfileRunner::Done done) { core.profileRunner.resume(args[2], done); }, json);
    }
    if (verb == QLatin1String("status"))
        return cmdProfileStatus(core, json);
    QStringList rest = args;
    if (verb == QLatin1String("save")) {
        const QString message = popOption(rest, "--message");
        if (rest.size() != 2) {
            err() << ProfileUsage;
            return 1;
        }
        return reportRepository(waitForRepository([&](ProfileRepository::Done done) { core.profileRepository.save(message, done); }), json);
    }
    if (verb == QLatin1String("history")) {
        const bool published = popFlag(rest, "--published");
        QList<ProfileRepository::Version> versions;
        QEventLoop loop;
        bool done = false;
        core.profileRepository.history(published, 50, [&](const QList<ProfileRepository::Version> &list, const QString &) {
            versions = list;
            done = true;
            loop.quit();
        });
        if (!done)
            loop.exec();
        if (json) {
            QJsonArray rows;
            for (const ProfileRepository::Version &version : versions)
                rows.append(version.toJson());
            printJson(QJsonObject{{"published", published}, {"versions", rows}});
            return 0;
        }
        if (versions.isEmpty())
            out() << (published ? "Nothing has been fetched from GitHub yet.\n" : "Nothing has been saved on this computer yet.\n");
        for (const ProfileRepository::Version &version : versions)
            out() << versionLine(version) << "\n";
        out().flush();
        return 0;
    }
    if (verb == QLatin1String("connect")) {
        const QString create = popOption(rest, "--create");
        const QString branch = popOption(rest, "--branch");
        const bool allowPublic = popFlag(rest, "--allow-public");
        if (!create.isEmpty() && rest.size() == 2)
            return reportRepository(waitForRepository([&](ProfileRepository::Done done) { core.profileRepository.create(create, done); }), json);
        if (create.isEmpty() && rest.size() == 3)
            return reportRepository(waitForRepository([&](ProfileRepository::Done done) { core.profileRepository.connectTo(rest[2], branch, allowPublic, done); }), json);
        err() << ProfileUsage;
        return 1;
    }
    if (verb == QLatin1String("diff") && (rest.size() == 3 || rest.size() == 4)) {
        // Each side is a version, or "working" for this computer's profile as it is now.
        const auto side = [&](const QString &name, Profile *profile) {
            QString directory = core.profileRepository.workingDirectory();
            if (name != QLatin1String("working")) {
                const ProfileRepository::Result read = waitForRepository([&](ProfileRepository::Done done) { core.profileRepository.read(name, done); });
                if (!read.ok) {
                    reportRepository(read, json);
                    return false;
                }
                directory = read.directory;
            }
            const ProfileModel::Parsed parsed = ProfileModel::load(directory);
            if (!parsed.ok) {
                err() << name << ": " << parsed.errors.value(0, QStringLiteral("there is no profile there")) << "\n";
                return false;
            }
            *profile = parsed.profile;
            return true;
        };
        Profile from, to;
        if (!side(rest[2], &from) || !side(rest.value(3, QStringLiteral("working")), &to))
            return 1;
        const QJsonArray rows = ProfileRepository::differences(from, to);
        if (json) {
            printJson(QJsonObject{{"from", rest[2]}, {"to", rest.value(3, QStringLiteral("working"))}, {"differences", rows}});
            return 0;
        }
        if (rows.isEmpty())
            out() << "No differences.\n";
        for (const QJsonValue &value : rows) {
            const QJsonObject row = value.toObject();
            const QString change = row.value("change").toString();
            const QString id = row.value("kind").toString() == QLatin1String("setting") ? shownLabel(core, row.value("id").toString()) : row.value("id").toString();
            if (change == QLatin1String("added"))
                out() << "  + " << id << ": " << row.value("after").toString() << "\n";
            else if (change == QLatin1String("removed"))
                out() << "  - " << id << ": " << row.value("before").toString() << "\n";
            else
                out() << "  ~ " << id << ": " << row.value("before").toString() << " -> " << row.value("after").toString() << "\n";
        }
        out().flush();
        return 0;
    }
    if (verb == QLatin1String("fetch") && rest.size() == 2)
        return reportRepository(waitForRepository([&](ProfileRepository::Done done) { core.profileRepository.fetch(done); }), json);
    if (verb == QLatin1String("publish") && rest.size() == 2)
        return reportRepository(waitForRepository([&](ProfileRepository::Done done) { core.profileRepository.publish(done); }), json);
    if (verb == QLatin1String("resolve")) {
        const bool published = popFlag(rest, "--use-published");
        const bool mine = popFlag(rest, "--keep-mine");
        if (published != mine && rest.size() == 2)
            return reportRepository(waitForRepository([&](ProfileRepository::Done done) {
                                        core.profileRepository.resolve(published ? QStringLiteral("published") : QStringLiteral("mine"), done);
                                    }),
                                    json);
    }
    err() << ProfileUsage;
    return 1;
}

}  // namespace

namespace Cli {

bool isCliCommand(const QString &command) {
    static const QStringList commands{"open", "features", "commands", "describe", "audio", "bluetooth", "network", "preferences", "services", "startup", "mime", "system", "diagnostics", "catalog", "search", "get", "plan", "apply", "reset", "history", "undo", "doctor", "coverage", "compat", "shortcut", "rule", "display", "plugin", "bar", "dock", "widget", "launch", "integrate", "selftest", "skill", "display-watchdog", "icons", "apps", "profile", "update", "help", "--help", "-h", "--version"};
    return commands.contains(command);
}

int run(const Env &env, const QStringList &arguments) {
    if (CliApi::requested(arguments)) {
        const auto response = CliApi::execute(env, arguments);
        printJson(response.body);
        return response.exitCode;
    }
    if (arguments == QStringList{"skill", "install"}) {
        const auto response = CliApi::execute(env, arguments);
        if (response.exitCode) {
            err() << response.body.value("error").toObject().value("message").toString() << '\n';
        } else if (response.body.value("outcome") == QLatin1String("opted_out")) {
            out() << "Skill integration is opted out. Use skill opt-in to enable it.\n";
        } else {
            for (const auto &value : response.body.value("data").toObject().value("registrations").toArray()) {
                const auto registration = value.toObject();
                if (registration.value("name") == QLatin1String("omarchy-control") && registration.value("state") == QLatin1String("registered"))
                    out() << "Installed " << registration.value("path").toString() << "/SKILL.md\n";
            }
        }
        for (const auto &warning : response.body.value("data").toObject().value("warnings").toArray())
            err() << warning.toString() << '\n';
        return response.exitCode;
    }
    QStringList args = arguments;
    const bool json = popFlag(args, "--json");
    const bool yes = popFlag(args, "--yes");
    const QString command = args.value(0);

    if (command == QLatin1String("--version")) {
        out() << "omarchy-control " << QCoreApplication::applicationVersion() << "\n";
        return 0;
    }
    if (command.isEmpty() || command == QLatin1String("help") || command == QLatin1String("--help") || command == QLatin1String("-h")) {
        out() << Usage;
        return 0;
    }
    if (command == QLatin1String("display-watchdog"))
        return DisplayProvider::runWatchdog(env, args.value(1));
    if (command == QLatin1String("update"))
        return cmdUpdate(env, args, yes, json);

    AppCore core(env);
    if (command == QLatin1String("features"))
        return FeatureCli::run(core, args, yes, json);
    if (command == QLatin1String("catalog"))
        return cmdCatalog(core, json);
    if (command == QLatin1String("search"))
        return cmdSearch(core, args.mid(1).join(' '), json);
    if (command == QLatin1String("doctor"))
        return cmdDoctor(core, json);
    if (command == QLatin1String("coverage"))
        return cmdCoverage(core, args.mid(1), json);
    if (command == QLatin1String("history"))
        return cmdHistory(core, json);
    if (command == QLatin1String("integrate") && args.value(1) == QLatin1String("menu"))
        return cmdIntegrateMenu(core, args.contains("--remove"));
    if (command == QLatin1String("compat"))
        return cmdCompat(core, args, json);
    if (command == QLatin1String("icons"))
        return cmdIcons(core, args, yes, json);
    if (command == QLatin1String("apps"))
        return cmdApps(core, args, json);
    if (command == QLatin1String("plugin"))
        return cmdPlugin(core, args, json);
    if (command == QLatin1String("widget"))
        return cmdWidget(core, args, json);
    if (command == QLatin1String("shortcut"))
        return cmdShortcut(core, args, json, yes);
    if (command == QLatin1String("rule"))
        return cmdRule(core, args, json);
    if (command == QLatin1String("display"))
        return cmdDisplayPreview(core, args, json);
    if (command == QLatin1String("selftest") && args.value(1) == QLatin1String("display"))
        return cmdSelftestDisplay(core, json);

    core.capabilities.scanServicesBlocking();
    if (command == QLatin1String("profile"))
        return cmdProfile(core, args, yes, json);
    // Anything that changes state settles earlier interruptions first, and the window
    // is not the only way in.
    if (command == QLatin1String("apply") || command == QLatin1String("reset") || command == QLatin1String("undo"))
        for (const auto &message : core.coordinator.recoverInterrupted())
            err() << message << "\n";
    if (command == QLatin1String("launch") && args.size() >= 2)
        return cmdLaunch(core, args[1], yes, json);
    if (command == QLatin1String("get") && args.size() >= 2)
        return cmdGet(core, args[1], json);
    if (command == QLatin1String("plan") && args.size() >= 3)
        return cmdPlan(core, args[1], args[2], json);
    if (command == QLatin1String("apply") && args.size() >= 3)
        return cmdApply(core, args[1], args[2], yes, json);
    if (command == QLatin1String("reset") && args.size() >= 2) {
        const CatalogEntry *entry = core.catalog.find(args[1]);
        if (!entry) {
            err() << "Unknown setting: " << args[1] << "\n";
            return 1;
        }
        return report(waitFor([&](auto done) { core.engine.reset(args[1], done); }), json);
    }
    if (command == QLatin1String("undo") && args.size() >= 2)
        return report(waitFor([&](auto done) { core.engine.undo(args[1], done); }), json);

    err() << Usage;
    return 1;
}

}  // namespace Cli
