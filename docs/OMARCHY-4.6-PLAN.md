# Omarchy Control on Omarchy 4.6 — update plan

Status: analysis complete, no code changed yet. This is the work item list for moving the
catalog and compatibility baseline from Omarchy 4.5 to 4.6.

Baseline of the tested build: Omarchy and `omarchy-settings` 4.5.0-3, Hyprland 0.56.2-4.
Target of this plan: Omarchy and `omarchy-settings` 4.6.0-1, Hyprland 0.57.2, quickshell
0.3.2.r7, captured on this machine on 2026-12-09.

## 0. How the 4.6 delta was measured

- `omarchy commands --json --all` on 4.6 (692 routes) compared against
  `docs/inventory-2026-11-05.json` (565 routes, 433 public).
- `default/omarchy/omarchy-menu.jsonc` on 4.6 (492 static rows) compared against the 425
  rows in the 4.5 baseline; 68 rows removed, 135 added.
- `omarchy-control coverage --inventory` against a live 4.6 inventory:
  - commands: 279 claimed, 153 excluded, **48 unclassified**
  - menu rows: 294 claimed, 0 excluded, **121 unclassified**
- Upstream git tags `v4.5.0` and `v4.6.0` were diffed for every script the catalog calls.
- Each read/write route named below was run read-only on the live machine.

Counts at a glance:

| | 4.5 | 4.6 |
| --- | ---: | ---: |
| All commands | 565 | 692 |
| Public commands | 433 | 480 |
| Hidden commands | 132 | 212 |
| Command groups | 90 | 97 |
| Static menu rows | 425 | 492 |

## 1. P0 — things that are broken now

These either fail on 4.6, silently do the wrong thing, or disable an existing feature.
They must land before any new surface is added.

### 1.1 The icon layer is paused on every 4.6 machine

`src/iconlayer.cpp` decides whether the launcher icon layer is compatible by looking for
exact strings in `shell/services/AppLibrary.qml`:

```cpp
const bool homeFirst = text.contains("dirs=\"$HOME/.icons $HOME/.local/share/icons\"");
const bool appsOnly  = text.contains("\"*/apps/*\"");
const bool svgFirst  = text.contains(".svg$/");
```

4.6 rewrote that script. `dirs` is now a bash array:

```bash
'dirs=("$HOME/.icons" "${XDG_DATA_HOME:-$HOME/.local/share}/icons");',
```

so `homeFirst` is false and `IconLayer::incompatibility()` returns the "Omarchy changed how
its launcher finds icons" message on every 4.6 install. The feature is effectively off.

Change:
- Re-derive the invariants against the 4.6 script and check for the new forms
  (`dirs=("$HOME/.icons"`, `*/apps/*`, `.svg$/`, `root.iconIndex[value]`,
  `Quickshell.iconPath(value, true)`), not the old one-line command.
- Keep the ordering assumptions the layer relies on: home icons before system icons,
  app/device folders only, SVG before PNG, index before themed lookup. The 4.6 awk pass
  still documents "keeps SVG ahead of PNG, preserves XDG directory precedence".
- Add a 4.6 `AppLibrary.qml` fixture to the icon-layer tests (or a substring table test)
  so this cannot silently regress again.

Files: `src/iconlayer.cpp`, icon-layer tests.

### 1.2 `desktop.dock.autohide` no longer exists

`omarchy dock autohide` returns usage and exit 1 on 4.6. The replacement is two settings:

```
omarchy dock visibility [always|first-app|hidden|off]   # prints when given none
omarchy dock background [auto|glassy|none]              # prints when given none
```

`omarchy-dock` maps the legacy key for reads only:
`visibility // (autohide==true ? "hidden" : "first-app")`, and a write deletes
`dock.autohide`. So existing users' "autohide on" is `hidden`.

Change:
- Replace `desktop.dock.autohide` with `desktop.dock.visibility`:
  choice, `read`/`write` argv `["omarchy","dock","visibility"(,"{value}")]`.
  Choices and labels (use Omarchy's own wording from `omarchy-dock`):
  - `always` — "Hidden always"
  - `first-app` — "Hide until a window opens" (4.6 stock when no key is set)
  - `hidden` — "Show only at the screen edge" (classic autohide; what old `autohide=on` maps to)
  - `off` — "Always visible"
- Add `desktop.dock.background`: choice `auto|glassy|none`, labels "Automatic",
  "Glassy", "No background"; stock `auto`.
- `profile.stock` for visibility: `first-app`.
- Update `sources`: `appearance.dock.autohide`, `appearance.dock.always-on` become
  `appearance.dock.visibility*`.
- Update the write mapper in `src/settingsengine.cpp` only if needed (plain value, no map).

Files: `src/data/settings.json`, `src/data/compat.json` (regenerate),
`tools/fake-omarchy`, `tools/nested-check.py`, `tests/omarchy-control_tests.cpp`.

### 1.3 `appearance.plymouth` is removed

`omarchy plymouth *` no longer exists (`omarchy plymouth current` → unknown command, 127).
Boot and unlock theming moved to:

```
omarchy theme set splash            # hidden; applies current theme colors to splash/login/shutdown
omarchy theme set splash-colors ... # hidden, called by the above
omarchy theme set splash-icon ...
```

There is no read route. State lives in `/var/lib/omarchy/login/colors` (world-readable):

```
background=#122738
foreground=#ffffff
accent=#ffc600
error=#ff628c
```

Change:
- Delete `appearance.plymouth` (`read.kind: cmd` → `omarchy plymouth current`,
  `requiresCommands: ["plymouth"]`).
- Add `appearance.splash` as a **status** row, section "Boot and unlock":
  - read from `/var/lib/omarchy/login/colors`; show the `background`/`accent` values.
    Needs a small read kind (`filekv`) or `filetext` with a key selector, because
    `filetext` currently returns only the first line.
  - no write; `recovery: none`/status only.
- Add an action `appearance.splash.refresh` → `omarchy theme set splash` (exec), described
  as "Apply the current theme colors to the boot splash and login screen". This is the
  only supported way to change it.
- Mark it available when the file exists; otherwise "This machine's splash colors are not
  readable." No `plymouth` command requirement.
- Remove `omarchy plymouth *` and `omarchy refresh plymouth`/`sddm` exclusions when the
  inventory is regenerated (they no longer exist).

Files: `src/data/settings.json`, `src/data/workflows.json`,
`src/data/coverage-exclusions.json`, `src/settingsengine.cpp` (new read kind),
`src/data/compat.json`.

### 1.4 Touchpad and touchscreen writes call removed aliases

`omarchy toggle touchpad|touchscreen` still answers in 4.6, but as **hidden compatibility
aliases** forwarding to `omarchy device touchpad|touchscreen`. New code should call the
documented route.

Change:
- `input.touchpad` write → `["omarchy","device","touchpad","{value}"]`
- `input.touchscreen` write → `["omarchy","device","touchscreen","{value}"]`
- Sources: `omarchy device touchpad` / `omarchy device touchscreen`
  (keep the old `omarchy toggle …` in keywords only).
- Read state files are unchanged; verify
  `~/.local/state/omarchy/toggles/hypr/{touchpad,touchscreen}-disabled-name` after the
  change.

Files: `src/data/settings.json`, `src/data/compat.json`, nested checks.

### 1.5 Icon packs moved to `omarchy icons`

In 4.5 the app treated the GTK icon theme as the icon pack, reading
`~/.local/state/omarchy/current/theme/icons.theme` (theme-supplied) and writing GSettings
plus `icons.json`. 4.6 has a first-class icon-set system:

```
omarchy icons current      # prints the current set's display name
omarchy icons list         # e.g. Arcade, Original, Papercraft
omarchy icons set <name>   # accepts display name or directory name
omarchy icons install|remove|update|extras|switcher
```

State: `~/.local/state/omarchy/current/icons.name` holds the lowercase directory name
(absent → `papercraft` → "Papercraft"). `omarchy theme set icons` (hidden) redraws the
current set in theme colors. `omarchy-theme-set-gnome` now forces GTK to **Adwaita** on
every theme change, so writing a GTK icon theme is no longer durable.

Change (recommended):
- `appearance.icons` becomes a command-backed choice:
  - `read`: `{kind:"cmd", argv:["omarchy","icons","current"]}`
  - `write`: `{kind:"cmd", argv:["omarchy","icons","set","{value}"]}`
  - `choicesFrom`: `{kind:"cmd", argv:["omarchy","icons","list"]}`
  - remove the `follow-theme` choice; "Original" is now the no-icons choice.
  - description: icons inside Omarchy's launcher and dock.
- Stop routing this setting through `IconThemeProvider`. Keep `appearance.icons.launcher`
  (the app's own per-icon layer) as the only consumer of `IconThemeProvider` /
  `IconThemes`, with 1.1 fixed.
- Add actions: `appearance.icons.switcher` → `omarchy icons switcher`,
  `appearance.icons.install` → `omarchy icons install`, `appearance.icons.update` →
  `omarchy icons update`, `appearance.icons.remove` → `omarchy icons remove`.
- Decide what to do with the GTK/Qt icon-theme writer in `src/iconthemes.cpp`:
  - Option A (recommended): keep the code but expose it only as an advanced
    "Icon theme for GTK apps" action, with a note that an Omarchy theme change resets it
    to Adwaita.
  - Option B: delete the GTK writer and let Omarchy own icon selection entirely.
  Do not leave `appearance.icons` claiming to change GTK apps and the launcher at once in
  4.6; it cannot.

Files: `src/data/settings.json`, `src/settingsengine.cpp`,
`src/iconthemeprovider.cpp`, `src/iconthemes.cpp`, `src/iconlayer.cpp`,
`docs/ICON-THEMES-PLAN.md`, `docs/ICONIC-PLAN.md`, `src/data/compat.json`.

### 1.6 Bar background gained `cycle` and changed its stock

```
omarchy bar background [opaque|glassy|none|cycle]
```

`cycle` is a mutating convenience (none → glassy → opaque → none), not a stable value.
4.6's default `shell.json` has `bar.background: "none"`; the legacy `bar.transparent`
key is deleted on write.

Change:
- Keep choices `opaque`, `glassy`, `none`; **do not** list `cycle` as a choice.
- Update `profile.stock` from `opaque` to `none`.
- Description: "Solid, blurred, or no background."
- Optionally add an action "Cycle bar background" → `omarchy bar background cycle`.
- Menu source `appearance.top-bar.background*` is fine (`...clear` maps to `none`).

Files: `src/data/settings.json`, `src/data/compat.json`.

### 1.7 DNS gained AliDNS

`omarchy dns` accepts `Cloudflare|Google|AliDNS|DHCP|Custom`. `Custom` needs typed
addresses in a terminal, so it is an action, not a choice.

Change:
- Add choice `AliDNS` / "AliDNS" to `network.dns`.
- Keep `Custom` out of the choice list; add an action `network.dns.custom` →
  `omarchy dns Custom` (terminal handoff) if a terminal launch is available.
- Update `sources` to include `setup.network.dns.alidns`.

Files: `src/data/settings.json`, `src/data/workflows.json`, `src/data/compat.json`.

### 1.8 Language was rewritten; region formats are separate

```
omarchy language                # prints the code
omarchy language <code>
omarchy language list
omarchy language locale [<code>]
omarchy language seed <code>
```

The file is still `~/.config/omarchy/language`, default `en`, but there is now a separate
format layer:

```
omarchy region formats [<code>|list|default]   # LC_TIME/NUMERIC/MONETARY/MEASUREMENT/PAPER
omarchy region                                  # prints cn or global
omarchy region set <cn|global>                  # sudo; changes editions
```

Change:
- `system.language`: read stays `filetext` (or switch to `cmd` `["omarchy","language"]`);
  write stays `["omarchy","language","{value}"]`; update the description to say it sets
  the interface language and leaves date/number formats alone. Keep `timeout: 120000`
  (locale generation can prompt for authentication).
- Add `system.region.formats`: choice, read `["omarchy","region","formats"]`, write
  `["omarchy","region","formats","{value}"]`, choices from
  `["omarchy","region","formats","list"]`. That command prints tab-separated
  `code<TAB>name<TAB>sample`; extend `choicesFrom.kind:"cmd"` with
  `delimiter:"\t"`, `valueField:0`, `labelField:1`.
- Add `system.region` (status): read `["omarchy","region"]`, values `cn|global`.
- Do not make region edition a normal toggle: `omarchy region set` needs sudo and hands
  off to an update. Make `system.region.edition` a workflow action in a terminal.
- Menu sources: `setup.language` → `setup.region.language`; add
  `setup.region.formats` and `setup.region.edition.*`.

Files: `src/data/settings.json`, `src/data/workflows.json`, `src/settingsengine.cpp`
(choicesFrom delimiter), `src/data/compat.json`.

### 1.9 Removed routes still appear in `sources`

`omarchy-control coverage` reports 2 settings and 63 workflows whose `sources` contain
4.5 menu ids. Fixing the ids is part of P0 because coverage otherwise keeps "claiming"
nonexistent rows and hides real gaps.

Settings:
- `desktop.dock.autohide` → `appearance.dock.visibility.*` (handled in 1.2)
- `system.language` → `setup.region.language` (handled in 1.8)

Workflows (main mappings; apply to every entry that lists them):

| Stale 4.5 source | 4.6 replacement |
| --- | --- |
| `about`, `omarchy launch about` | `system.about` (command unchanged) |
| `appearance.unlock` | none; splash is `omarchy theme set splash` |
| `appearance.dock.autohide` / `always-on` | `appearance.dock.visibility.*` |
| `setup.config.git` | `setup.git` |
| `setup.direct-boot` | removed (`omarchy boot direct` gone) |
| `setup.language` | `setup.region.language` |
| `setup.monitors` | removed; the app's Displays page / `omarchy hyprland monitor` |
| `setup.keybindings` | `setup.keyboard.keybindings` |
| `setup.typing.input` | `setup.keyboard.input-methods` |
| `setup.typing.keyboard` | `setup.keyboard.inputs` |
| `setup.reset` | `remove.factory-reset` |
| `update.config.plymouth` | removed |
| `update.password.drive`, `update.password.user` | `update.password` |
| `update.timezone` | `setup.region.timezone` |
| `learn.arch`, `learn.bash`, `learn.neovim`, `learn.tmux-keybindings` | removed from the menu |
| `install.ai.*` | `install.ai.desktop.*` / `install.ai.cli.*` |
| `remove.ai.*` | `remove.ai.desktop.*` / `remove.ai.cli.*` |
| `install.service.chromium-account`, `install.service.spotify` | removed |
| `setup.default.agent.*` | menu row removed; `omarchy default agent` still exists |
| `install.service.*` | still exists, new set (1password, bitwarden, dingtalk, dropbox, microsoft, nordvpn, notion, once, signal, slack, tailscale, wechat) |

Note: `omarchy launch about`, `omarchy launch screensaver`, `omarchy launch webapp` etc.
still exist; only the *menu ids* are stale, so keep command sources that still resolve.

## 2. P1 — new 4.6 settings and actions

Add only what is a real, readable/writable preference. Anything needing sudo or a
terminal stays an action (handoff) unless the write path can be verified without a
password prompt.

### 2.1 New typed settings

| id | type | read | write | notes |
| --- | --- | --- | --- | --- |
| `desktop.dock.visibility` | choice | `omarchy dock visibility` | `omarchy dock visibility {value}` | see 1.2 |
| `desktop.dock.background` | choice | `omarchy dock background` | `omarchy dock background {value}` | `auto|glassy|none`, stock `auto` |
| `appearance.splash` | status | `/var/lib/omarchy/login/colors` | — | see 1.3 |
| `system.region.formats` | choice | `omarchy region formats` | `omarchy region formats {value}` | `list` has code/name/sample |
| `system.region` | status | `omarchy region` | — | `cn|global` |
| `power.battery.limit` | choice | `omarchy battery limit status --shell` | `omarchy battery limit on|off` | `once` is an action; read `field:state`, and mark unavailable when `field:supported` is `0` |
| `hardware.camera.brightness` | slider | `omarchy camera brightness` → int/float | `omarchy camera brightness {value}` | optional; `omarchy camera status --json` may be a better source |
| `hardware.camera.gamma` | slider | `omarchy camera gamma` | `omarchy camera gamma {value}` | optional |
| `hardware.camera.contrast` | slider | `omarchy camera contrast` | `omarchy camera contrast {value}` | optional |
| `hardware.camera.warmth` | slider | `omarchy camera warmth` | `omarchy camera warmth {value}` | optional |
| `hardware.camera.tint` | slider | `omarchy camera tint` | `omarchy camera tint {value}` | optional |
| `input.keyboard.toprow` | choice | `omarchy device keyboard toprow` | `omarchy device keyboard toprow {value}` | `mediakeys|fnkeys`; requires sudo + `omarchy-boot-rebuild` |

For `power.battery.limit`, `omarchy battery limit status --shell` prints `state` and
`supported` rows (`state	unsupported`, `supported	0` on a desktop with no battery).
Read `parse: "field:state"`; `on`/`off` writes are the only durable choice.

Do **not** add `omarchy network band` as a setting: with no argument it prints nothing,
so there is no readable state. Keep it as an action if it is exposed at all.

Do **not** add `omarchy device gpu hybrid` as a status read. With no argument it installs
`supergfxctl` (sudo) and starts switching; it is a mutating action, not a read. Expose it,
if at all, as a strongly confirmed "Switch graphics mode" action, never as a status row.

`omarchy camera status --json` exists; prefer one JSON read over six commands if the
sliders ship.

The camera and battery rows are conditional: `battery limit status` prints `unsupported`
on a machine without a battery, and the camera rows should be unavailable when
`omarchy camera status` fails.

### 2.2 New actions and workflows

Grouped by destination page. Every command below exists in 4.6 and was listed by
`omarchy commands --json --all`.

**System & maintenance**
- `about` (existing workflow) → keep `omarchy launch about`, replace the stale `about`
  menu source with `system.about`
- `system.firmware` → `omarchy update firmware` (sudo; terminal)
- `system.snapshots` → `omarchy snapshot list` / `create` / `restore` (sudo;
  the menu uses the native `snapshots` provider — link to `omarchy-shell` summon or run
  in a terminal)
- `system.boot.secure` → `omarchy boot secure` (owner: `omarchy-boot-secure`)
- `system.boot.switch` → `omarchy boot switch status` (hidden: `[--available] [--check]
  [--yes] | status | revert | install`)
- `system.update.analyze` → `omarchy update analyze logs`
- `system.rollcall` → `omarchy rollcall` (diagnostic report)
- `system.factory.reset` → `omarchy setup factory reset` (sudo, destructive; strong
  confirmation)

**Setup & security**
- `setup.git` → `omarchy setup git [--name --email]`
- `setup.hostname` → `omarchy setup hostname [<name>]` (sudo; terminal)
- `setup.security.fido2` → `omarchy setup security fido2`
- `setup.security.fingerprint` → `omarchy setup security fingerprint`
- `setup.security.passwordless-login` → `omarchy setup security passwordless login`
- `setup.security.secure-boot` → `omarchy setup security secure boot`
- `setup.security.ssh-agent` → `omarchy setup security ssh agent`
- `setup.security.sshd` → `omarchy setup security sshd`
- `setup.security.sudoless-docker` → `omarchy setup security sudoless docker`
- `setup.keyboard.input-methods` / `setup.keyboard.inputs` → `omarchy setup input`
  (`mozc|hangul|pinyin|chewing|cangjie5`)
- `setup.keyboard.keybindings` → `omarchy menu keybindings`
- remove actions: `omarchy remove security fido2|fingerprint|sshd|sudoless-docker`

**Network**
- `network.wifi` → `omarchy network wifi status|on|off|list` (a small panel could reuse
  the existing network provider; otherwise a terminal handoff)
- `network.ethernet` → `omarchy network ethernet status|list|connect`
- `network.status` → `omarchy network status --verbose`
- `network.captive-portal` → `omarchy network captive portal <url>`
- `network.qr` → `omarchy network qr`
- `network.speedtest` → `omarchy network speedtest`

**Devices / input / sound**
- `device.gpu-hybrid` → `omarchy device gpu hybrid` (installs `supergfxctl`; strongly
  confirmed action, never a status read)
- `device.keyboard.toprow` → `omarchy device keyboard toprow`
- `dictation.default` → `omarchy default dictation [backend]`
- `dictation.hex` → `omarchy dictation hex <start|stop|toggle>`
- `dictation.backend` → `omarchy dictation use <backend>` (hidden) / `omarchy default
  dictation`
- `audio.mv7plus` → `omarchy audio mv7plus status|mode|gain|tone|...`
- `audio.tuning` → `omarchy audio tuning on|off|status|match`
- `bluetooth` → `omarchy bluetooth status|on|off|list`; `omarchy bluetooth device
  pair|connect|disconnect|forget <address>`; `omarchy bluetooth power` is now a thin
  alias
- `camera.tuning` → `omarchy camera tuning on|off|status|match|set|reset`
- `camera` → `omarchy camera status|set|reset`

**Appearance**
- `appearance.icons.switcher|install|update|remove` (see 1.5)
- `appearance.theme.background.generate` → `omarchy theme bg generate <theme-dir>` (hidden;
  probably an advanced action)
- `appearance.theme.background.next` → `omarchy theme bg next`
- `appearance.theme.background.intro` → `omarchy theme bg intro enable|disable|toggle|status`
- `appearance.theme.switcher` already exists; verify it still calls `omarchy-theme-switcher`.
- `appearance.icons.launcher` — keep, fix compatibility check (1.1).

**Apps**
- `apps.install.ai.desktop.*` / `apps.install.ai.cli.*` → the matching
  `omarchy install ai ...` commands
- `apps.remove.ai.desktop.*` / `apps.remove.ai.cli.*`
- `apps.install.browser` / `apps.remove.browser`
- `apps.install.gaming.*` / `apps.remove.gaming.*` (steam, lutris, heroic, battlenet,
  retroarch, xbox-cloud, xbox-controllers, geforce-now, tools)
- `apps.install.cli.*` (basecamp, hey, github, …)
- `apps.install.service.*` (1password, bitwarden, dingtalk, dropbox, microsoft, nordvpn,
  notion, once, signal, slack, tailscale, wechat)
- `apps.install.style.font.*` (cascadia, meslo, fira, victor, bitstream, iosevka, maple)
- `apps.models` → `omarchy models list|use` (owned by `omarchy`; a terminal/helper
  surface, since the output is long)
- `apps.local-ai` → `omarchy local ai` — **third-party package**, exclude from coverage
  or mark as an installed helper
- `apps.task-manager` → `omarchy task manager` — **third-party**, same treatment

**Agent**
- `agent.look.app|page|plugin|theme` → `omarchy agent look ...`
- `agent.make` → `omarchy agent make ...`
- `agent.instructions` → `omarchy agent instructions [--edit]`
- `agent.account.threshold` → `omarchy agent account threshold [claude|codex|grok] [percent]`
- `agent.resume` → `omarchy agent resume ...`

These are advanced/developer surfaces; they can be helper launches rather than typed
settings.

## 3. P2 — coverage, inventory, and exclusions

The 4.5 inventory was assembled by hand from live data. 4.6 needs a reproducible
generator and a cleaner exclusion list.

### 3.1 Add a 4.6 inventory generator

Add `tools/gen-inventory.py` (or extend `bin/coverage`) that writes
`docs/inventory-2026-12-09.json` with the same schema as
`docs/inventory-2026-11-05.json`:

- `versions` from `pacman -Q` for the packages in the 4.5 inventory plus the new ones.
- `commands` from `omarchy commands --json --all`, keeping the same fields
  (`route`, `binary`, `group`, `name`, `summary`, `args`, `requires_sudo`, `hidden`,
  `aliases`). 4.6 also provides `examples`, `filename_route`, `routes`; store them.
- `menu_entries` parsed from `default/omarchy/omarchy-menu.jsonc` (JSONC; strip comments
  or parse with a tolerant reader). 4.6 rows may be `file:line`, `provider`, `when`.
- `counts` and `command_group_counts` recomputed.
- packaged/user plugin manifest counts and locale definitions, as before.
- a `packages` block that records which package supplied each command, and an explicit
  allowlist/denylist.

Route filtering rule: the inventory should describe **Omarchy**, not whatever the user
installed. Include packages owned by Omarchy's stock install (`omarchy`,
`omarchy-settings`, `omarchy-nvim`, `omarchy-boot`, `omarchy-boot-secure`,
`omarchy-speedtest`, `omarchy-screensaver`, theme packages). Exclude with a recorded
reason: `omarchy-control` (this app), `omarchy-local-ai`, `omarchy-task-manager`, and any
other third-party `omarchy-*` package that only appears because it is installed.

Consequence for the current coverage numbers: of the 48 unclassified commands, 3 are
third-party (`omarchy control`, `omarchy local ai`, `omarchy task manager`) and should not
be "gaps" in the Omarchy surface.

### 3.2 Regenerate and clean exclusions

`src/data/coverage-exclusions.json` still names routes that no longer exist:

- `omarchy plymouth *`, `omarchy refresh plymouth`, `omarchy refresh sddm`
- `omarchy screensaver` (the route is gone, but `omarchy-launch-screensaver` remains)
- `omarchy calendar`, `omarchy calendar service`
- `omarchy notes preview`, `omarchy notes rust`
- `omarchy launch config editor`
- `omarchy installed service dropbox|tailscale`
- `omarchy install service spotify`
- `omarchy boot direct`, `omarchy setup direct boot`
- `omarchy agent account mode`
- `omarchy install chromium google account`

Replace them with the 4.6 routes that took their place, or delete the entry. Keep reasons
attached to the new routes (e.g. `omarchy boot switch`, `omarchy snapshot`, `omarchy
rollcall`).

Also add explicit exclusions/classifications for new hidden machinery that should not
become buttons: `omarchy agent usage *`, `omarchy agent account exec|dispatch|state|home|
transfer`, `omarchy boot sync *`, `omarchy boot cmdline`, `omarchy boot partitions`,
`omarchy camera guard|relay *`, `omarchy update lock|status|*notify*`, `omarchy theme set
*` internals, `omarchy games retro cores|install`, `omarchy models warmup|launchers`,
`omarchy locale generate|session`.

### 3.3 Classify the 48 unclassified commands and 121 menu rows

The 121 unclassified menu rows are almost entirely the new install/remove trees
(12 `install.ai.desktop.*`, 20 `install.ai.cli.*`, 11 `remove.ai.desktop.*`,
20 `remove.ai.cli.*`, 4 `install.gaming.*`, 5 `install.cli.*`, 3 `remove.*`,
5 `update.*`, 2 `install.style.*`, 2 `install.browser.*`, 2 `install.service.*`), plus:

- `appearance.dock.visibility.*` (4) and `appearance.dock.background.*` (3) → the two new
  settings from 1.2
- `system.about`, `system.firmware`, `system.snapshots`, `system.snapshots.restore`
- `setup.default.dictation.hex`
- `setup.git`, `setup.network.hostname`
- `setup.security.*` (fido2, fingerprint, passwordless-login, passwordless-sudo,
  secure-boot, ssh-agent, sshd, sudoless-docker)
- `setup.keyboard.*` (input-methods, inputs, keybindings)
- `setup.region.*` (edition, edition.cn, edition.global, formats, language, timezone)

Decide for each: typed setting, action, helper, or excluded. The plan above already maps
the substantial ones. The install/remove trees should be **actions** driven by the same
package provider the app already uses, not one workflow per package, so this is mostly a
classification pass, not 100 new entries.

### 3.4 Update `bin/coverage` and `tools/gen-compat.py`

- `bin/coverage` hardcodes `docs/inventory-2026-11-05.json` twice; point it at the new
  inventory (or make the path an argument with the current capture as default).
- `tools/gen-compat.py` hardcodes the same filename and `"hyprland": "0.56"`. Update both,
  and change the `appearance.icons` special case from `omarchy-hook`,
  `omarchy-theme-set`, `omarchy-theme-set-gnome` to `omarchy-icons-set` +
  `omarchy-theme-set-icons` (plus `omarchy-theme-set` if the hook ordering still matters).
- Re-read every changed script before regenerating; `gen-compat.py` is documented as the
  reviewer's signature, so the hashes must reflect a study, not a blind run.

## 4. P3 — version baselines, docs, and tests

### 4.1 Version checks

The app currently treats only `4.5` as tested:

- `src/backend.cpp:629` — `version.startsWith("4.5")`
- `src/cli.cpp:380` — `report["compatible"] = version.startsWith("4.5")`
- `src/cli.cpp:436` — doctor exit code
- `src/cli.cpp:447` — "(tested baseline)" text
- `src/coverage.cpp:124` — `"supported_versions": "omarchy 4.5.x"`
- `src/skillintegration.cpp:450` — `"provisioningBaseline": "Omarchy 4.5.0"`

Decision: accept 4.5 and 4.6 while the catalog is migrated, then make 4.6 the tested
baseline. Suggested helper in `Capabilities`: `testedOmarchy()` returns true for
`4.5*` or `4.6*`; text says "tested with 4.5 and 4.6". If the project prefers a single
baseline, flip to `4.6` only and accept that 4.5 users see the "newer/older than tested"
warning.

`compat.json`:
- `"omarchy": "4.6.0-1"`, `"hyprland": "0.57"` (only after re-reading the Hyprland
  options the adapters use; `hyprctl getoption` still works, and 4.6 adds
  `omarchy_default_gestures` and touchpad gesture changes).
- regenerate `settings`, `commands`, and `adapters` hashes.

### 4.2 Docs

Update every 4.5/0.56 claim:

- `README.md` badge and the version paragraph (4.5 → 4.6, Hyprland 0.56 → 0.57).
- `docs/PLAN.md` baseline row and the "Local evidence" table.
- `docs/COVERAGE.md` counts (433/565/425/301/98/495/…) after regeneration.
- `docs/inventory-2026-11-05.json` stays as the 4.5 record; add the 4.6 capture beside
  it and say which one the app targets.
- `docs/coverage-ledger.json` regenerated.
- `docs/ICON-THEMES-PLAN.md`, `docs/ICONIC-PLAN.md`: `icons.theme`/Yaru is 4.5-only;
  4.6 uses `omarchy icons` and Adwaita for GTK.
- `docs/CLI-AGENT-READINESS.md`, `docs/LIVE-CHECKS.md`, `docs/AGENT-SKILLS.md`: baseline
  sentences.
- `docs/CLI-API.md` / `docs/CLI-WORKFLOWS.md` if they enumerate routes.

### 4.3 Tests and fixtures

- `tools/fake-omarchy` — replace `dock autohide` with `dock visibility`/`background`;
  add `icons current|list|set`, `device touchpad|touchscreen`, `region formats`,
  `theme set splash`, `battery limit`, `bluetooth`, `camera`, `snapshot`.
- `tests/omarchy-control_tests.cpp` — dock autohide fixtures and icon-pack fixtures.
  Add: visibility mapping (legacy `hidden`), `first-app` stock, `icons` list parsing,
  splash file read, region-formats choice parsing.
- `tools/nested-check.py` — swap `desktop.dock.autohide` for `desktop.dock.visibility`,
  add the new settings that can run without sudo (`dock background`, `bar background`,
  `region formats` if available), keep the touchpad/touchscreen checks on the new route.
- Icon-layer substring test against a checked-in `AppLibrary.qml` fixture (4.6).
- Add a doctor/coverage assertion that the new inventory resolves every route and that
  the unclassified count is 0.

### 4.4 Menu extension and integration

Unchanged and verified: the app writes
`~/.config/omarchy/extensions/omarchy-menu.jsonc` and runs `omarchy menu refresh`; the
entry calls `omarchy-control open`, and `omarchy control` exists in 4.6 (owned by this
package). No change beyond keeping `omarchy-control` out of the Omarchy inventory.

### 4.5 Packaging

- `packaging/omarchy-pkgs/omarchy-control/PKGBUILD` and `pkgbuild/PKGBUILD`: bump
  `pkgver` for the release that ships 4.6 support (0.7.0), refresh `sha256sums`, and keep
  the existing dependency list. `omarchy-settings` is not a hard dependency; the app
  probes it.
- If the icon-layer work needs a newer Qt, verify against the installed Qt 6.12 first.

## 5. Suggested sequencing

**M1 — unbreak 4.6 (P0)**
1. Icon-layer compatibility check (1.1).
2. Dock visibility/background (1.2).
3. Splash status/action (1.3).
4. Touchpad/touchscreen routes (1.4).
5. Bar background stock/labels (1.6).
6. DNS AliDNS (1.7).
7. Language/region split (1.8).
8. Fix stale `sources` (1.9).

**M2 — inventory and coverage**
9. Generator + `docs/inventory-2026-12-09.json` (3.1).
10. Exclusion cleanup (3.2).
11. Classify 48 commands / 121 menu rows (3.3).
12. `bin/coverage` + `gen-compat.py` (3.4).
13. Regenerate `compat.json` and the ledger; make coverage green.

**M3 — icons**
14. `appearance.icons` delegation + icon actions (1.5).
15. Decide GTK icon writer fate; update icon docs.

**M4 — new surfaces**
16. New typed settings (2.1).
17. New actions/workflows (2.2), starting with system/security/network/device.

**M5 — baselines, docs, tests, package**
18. Version checks and `compat.json` (4.1).
19. Docs and tests (4.2–4.3).
20. Bump packaging and tag.

## 6. Verification checklist

Before calling 4.6 support done:

- [ ] `omarchy-control doctor` says the version is tested; exit 0.
- [ ] `omarchy-control coverage` against the 4.6 inventory: 0 unclassified commands,
      0 unclassified menu rows, 0 stale sources.
- [ ] `omarchy dock visibility` round-trips `always → first-app → hidden → off` and the
      dock behaves; `background` round-trips `auto|glassy|none`.
- [ ] `appearance.icons` lists `Arcade, Original, Papercraft`, sets each, and the launcher
      redraws; `icons.name` matches; theme switch redraws the set.
- [ ] The icon layer reports compatible on 4.6, and its files land under `~/.icons`.
- [ ] `appearance.splash` reads the colors file; "Apply theme colors" runs
      `omarchy theme set splash` and updates it.
- [ ] Touchpad/touchscreen toggles use `omarchy device …` and the state files change.
- [ ] `system.region.formats` reads `default`, lists codes with names, sets a code, and
      `LC_TIME` changes for a new session.
- [ ] `network.dns` offers AliDNS and the write succeeds (with the existing authentication
      prompt path).
- [ ] Bar background reads `none` on a stock 4.6 machine and accepts `opaque|glassy|none`.
- [ ] Every new action resolves its route (`coverage` route check) and refuses cleanly
      when the command or hardware is missing.
- [ ] `tools/fake-omarchy`, `tests/omarchy-control_tests.cpp`, `tools/nested-check.py`,
      `tools/icons-check.sh` pass.
- [ ] No doc or badge still claims "4.5" / "0.56" except the historical baseline.

## 7. Open decisions

1. **Icon pack scope.** Delegate `appearance.icons` to `omarchy icons set` and keep the
   GTK writer as an advanced action (recommended), or drop the GTK writer entirely?
2. **Version acceptance.** Accept both 4.5 and 4.6 as "tested", or move the baseline to
   4.6 only? This changes the warning shown to 4.5 users and the `doctor` exit code.
3. **New install/remove trees.** One workflow per package (100+ new entries) or one
   generic "Install apps" page driven by the package provider? Recommended: generic.
4. **Splash status depth.** Show the colors as read from the file, or compute
   "matches the current theme" by comparing with `omarchy theme color --all`?
5. **Camera sliders.** Ship six camera sliders now, or one "Camera tuning" helper until
   `omarchy camera status --json` is studied?

## Appendix A — verified 4.6 facts

Read-only checks on this machine, 2026-12-09:

- `omarchy version` → `4.6.0-1`; `omarchy-settings` 4.6.0-1; Hyprland 0.57.2.
- `omarchy dock visibility` → `hidden` here (legacy `autohide: true`); stock 4.6 is
  `first-app`. Values `always|first-app|hidden|off`.
- `omarchy dock background` → `auto`; values `auto|glassy|none`.
- `omarchy bar background` → `glassy` here; stock `none`; values
  `opaque|glassy|none|cycle`.
- `omarchy icons current` → `Papercraft`; `omarchy icons list` → Arcade, Original,
  Papercraft; state file `~/.local/state/omarchy/current/icons.name` (absent → papercraft).
- `~/.local/state/omarchy/current/theme/icons.theme` → `Yaru-blue` (legacy, no longer
  read by `omarchy-theme-set-gnome`, which forces Adwaita).
- `omarchy theme current`, `omarchy theme list`, `omarchy theme set splash` exist;
  `/var/lib/omarchy/login/colors` is world-readable.
- `omarchy battery limit status` → `unsupported` on this desktop; `status --shell` emits
  `state` and `supported` rows, not `mode`/`threshold`.
- `omarchy device keyboard toprow` prints `fnkeys` when given no argument.
- `omarchy device gpu hybrid` with no argument **installs** `supergfxctl` and asks for
  sudo; it is not a read.
- `omarchy network band` with no argument prints nothing.
- `omarchy camera status` → "Camera tuning is not installed on this machine." here, so
  camera rows must degrade to unavailable.
- `omarchy region formats` → `default`; `omarchy region` → `global`;
  `omarchy region formats list` emits `code<TAB>name<TAB>sample`.
- `omarchy language`, `omarchy language list`, `omarchy language locale`, `omarchy language
  seed` exist; file `~/.config/omarchy/language`.
- `omarchy setup hostname`, `omarchy setup git`, `omarchy setup security …`,
  `omarchy device keyboard toprow`, `omarchy device gpu hybrid`, `omarchy battery limit`,
  `omarchy bluetooth`, `omarchy camera`, `omarchy snapshot`, `omarchy network wifi|
  ethernet`, `omarchy models`, `omarchy agent look|make|instructions|account threshold`
  all resolve in `omarchy commands --json --all`.
- `omarchy plymouth current` → unknown command (127); `omarchy dock autohide` → usage
  (1).
- `omarchy toggle touchpad|touchscreen` still resolve but are hidden aliases.
- Third-party routes in the 4.6 command list: `omarchy control` (this package),
  `omarchy local ai`, `omarchy task manager`. Omarchy-owned extras:
  `omarchy debug`, `omarchy security functions`, `omarchy sudo passwordless`,
  `omarchy upload log` (`omarchy-settings`), `omarchy nvim refresh|setup`
  (`omarchy-nvim`), `omarchy boot secure` (`omarchy-boot-secure`).

## Appendix B — command removals checked

Removed between 4.5 and 4.6 (24), including:
`omarchy plymouth *`, `omarchy refresh plymouth`, `omarchy refresh sddm`,
`omarchy screensaver`, `omarchy calendar`, `omarchy calendar service`,
`omarchy notes preview`, `omarchy notes rust`, `omarchy launch config editor`,
`omarchy installed service dropbox|tailscale`, `omarchy install service spotify`,
`omarchy boot direct`, `omarchy setup direct boot`, `omarchy agent account mode`,
`omarchy install chromium google account`.

Renames to handle in `sources`:
`dock autohide` → `dock visibility`; `toggle touchpad|touchscreen` → `device …`;
`theme icons` → `icons set`; `language` split from `region formats`;
`plymouth` → `theme set splash`.
