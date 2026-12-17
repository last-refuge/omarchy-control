# Omarchy Control

A native control center for Omarchy: one searchable place to understand the machine, change its settings, and open the right specialist tool.

The application on `main` uses the embedded Omarchy UI Qt Quick kit. See the [source build instructions](../README.md#development) and [verification record](LIVE-CHECKS.md) for the current UI and earlier desktop checks.

- [Omarchy 4.6 support plan](OMARCHY-4.6-PLAN.md) prioritizes compatibility fixes and new settings using the [source comparison](OMARCHY-4.6-AUDIT.md).
- [Everyday settings](EVERYDAY-46.md) covers icon sets, regional preferences, gestures, keyboard mode and battery behavior.
- [Agents, camera, microphone and Rollcall](FEATURES.md) covers on-demand reads, validation and the features CLI.
- [Omarchy 4.6.1 inventory](inventory-4.6.1.json) records installed commands and actionable stock menu IDs.
- [Upgrading to Omarchy UI](UPGRADING.md) covers existing GitHub, package repository, and source installations.
- [Implementation plan](PLAN.md): product direction, native design, architecture, change handling, milestones, and acceptance criteria.
- [CLI and agent integration plan](CLI-AGENT-PLAN.md): CLI coverage, machine-readable discovery, stock Omarchy skill routing, automatic per-user installation, and verification gates.
- [CLI and agent readiness](CLI-AGENT-READINESS.md): current implementation scope, passing evidence and remaining desktop acceptance gates.
- [Helper workflow scope](CLI-WORKFLOWS.md): native alternatives, file locations and explicit handoff reasons for upstream workflows.
- [Agent skill registration](AGENT-SKILLS.md): per-user registration, stock forwarding, ownership, opt-out, removal and tested harness paths.
- [Packaged agent lifecycle](AGENT-LIFECYCLE.md): actual package/user-manager activation, deferred cleanup, migration and dependency limits.
- [CLI automation API](CLI-API.md): API v1 settings, devices, services/startup, apps/MIME, system facts, diagnostics, shortcuts/rules, plugins/bar/dock, outcomes, and current gaps.
- [Network previews](NETWORK-PREVIEWS.md): protected CLI activation/disconnection, durable token status/keep/revert, ownership, expiry and recovery limits.
- [Icon theme plan](ICON-THEMES-PLAN.md): installed icon pack selection, previews, persistent overrides, local folder import, and verification gates.
- [Omarchy UI integration](OMARCHY-UI-UPSTREAM.md) covers the kit revision, shared controls, local behavior and upstream fixes.
- [Blur plan](BLUR-PLAN.md): dedicated blur controls, why their values load after Omarchy's toggles, and what upstream is changing.
- [Coverage map](COVERAGE.md): configuration domains, integration choices, helper availability, and the process for keeping coverage complete.
- [P0 findings](P0-FINDINGS.md): what each Omarchy command actually does, the write strategy for each provider, and what was tried and rejected.
- [0.7.1 manual release checklist](RELEASE-0.7.1-CHECKLIST.md) covers candidate identity, upgrades, physical recovery, device checks and support claims.
- [Live checks](LIVE-CHECKS.md): what is verified, what is not, and the steps for a first live run.
- [Display previews](DISPLAY-PREVIEWS.md): durable full-layout CLI input, timer ownership, Keep and recovery.
- [My Omarchy](MY-OMARCHY.md): saving a machine's choices to a profile and restoring them elsewhere. The profile contract, which settings travel and why, the command audit behind them, and progress by milestone. The [profile schema](profile.schema.json) defines `profile.json`.
- [Coverage ledger](coverage-ledger.json): one generated row per setting and workflow, from `bin/coverage`.
- [Omarchy 4.5 discovery inventory](inventory-2026-11-05.json): installed versions, command metadata, stock menu entries, plugin manifests, configuration paths, and source fingerprints.
- [Overview concept image](../branding/omarchy-control-overview.png): an illustrative mockup using the current charcoal-and-amber theme, with fictional status values. Generated with the built-in image tool from [this prompt](../branding/overview-prompt.txt).

Control uses C++ and Qt 6 Quick/QML, builds with qmake6 and make, and ships as `omarchy-control`. It follows the active Omarchy theme and language, reuses existing Omarchy commands and system services, and preserves settings managed outside the application.

The [project README](../README.md) covers installing and using it.
