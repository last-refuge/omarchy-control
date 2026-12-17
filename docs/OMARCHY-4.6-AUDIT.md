# Omarchy 4.6 source comparison

December 13, 2026 · [Implementation plan](OMARCHY-4.6-PLAN.md) · [Control v0.7.0](https://github.com/last-refuge/omarchy-control/tree/v0.7.0/src/data)

## December 16 reconciliation

The [4.6.1 installed inventory](inventory-4.6.1.json) includes 483 commands and 415 actionable stock menu IDs. It retains only command names, routes, menu IDs and action/provider presence. Control routes 345 commands and all 415 menu IDs. The remaining 138 commands have [explicit exclusions](../src/data/coverage-exclusions.json), including the four agent development preview commands, the Hex recording shortcut and Control itself. The [ledger](coverage-ledger.json) distinguishes native features from stock handoffs. Tests check individual choices for Plain, Ladybird and AliDNS, and distinguish Omarchy artwork from desktop icon themes.

The original missing-route lists below describe v0.7.0. Check the [support plan](OMARCHY-4.6-PLAN.md) for implementation status and the [live record](LIVE-CHECKS.md) for remaining hardware checks.

## Original source comparison

This is a static comparison of the [4.5.0](https://github.com/omacom/omarchy/tree/v4.5.0), [4.6.0](https://github.com/omacom/omarchy/tree/v4.6.0) and [4.6.1](https://github.com/omacom/omarchy/tree/v4.6.1) source archives. The counts come from source inspection. The source trees do not include every separately packaged command, installed plugin or local override. See the [v0.7.1 implementation status](OMARCHY-4.6-PLAN.md#v071-implementation-status) for subsequent tests.

| Source tag | Files in bin | Visible routes | Unclassified routes | Menu rows | Unclassified rows | Changed pins out of 52 |
|---|---:|---:|---:|---:|---:|---:|
| 4.5.0 | 560 | 427 | 0 | 356 | 0 | 0 |
| 4.6.0 | 687 | 474 | 44 | 415 | 121 | 28 |
| 4.6.1 | 689 | 474 | 44 | 415 | 121 | 28 |

To reproduce, unpack the three GitHub tag archives preserving LF bytes. For each direct `bin/omarchy-*` file, split the suffix at the first dash into group and name, turn remaining dashes into spaces, apply explicit group/name metadata and omit hidden commands. Count distinct canonical routes. For the [menu](https://github.com/omacom/omarchy/blob/v4.6.1/default/omarchy/omarchy-menu.jsonc), parse JSONC and count each ID with an action or provider once, regardless of visibility. Compare both sets using the claims in [coverage.cpp](../src/coverage.cpp), the 91 settings, 425 workflows and [exclusions](../src/data/coverage-exclusions.json). The static check uses exact and whole-string wildcard matches. Confirm results with live discovery before changing the ledger.

The [4.5 installed inventory](inventory-2026-11-05.json) had six additional public routes for Calendar, Notes and Neovim. That explains 433 there versus 427 here. A route match can mean a handoff, a wildcard or a reviewed exclusion. A missing match can mean a rename. Neither count measures native feature parity.

## Command fingerprint review

Compare the raw SHA-256 of each file below with [compat.json](../src/data/compat.json). All 52 reviewed files matched 4.5.0. These 28 changed in both 4.6 tags. Only `omarchy-theme-set` differs between those two tags among the 52 pins. Each dependent key counts once in the plan even if it appears in several rows.

| Changed script | Dependent settings | Dependent adapters |
|---|---|---|
| [omarchy-audio-output-sink](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-audio-output-sink) | — | `audio.output.routing` |
| [omarchy-bar](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-bar) | `desktop.bar.background`, `desktop.bar.position`, `desktop.clock.format`, `desktop.clock.vertical` | `profile.bar`, `widgets.move`, `widgets.option` |
| [omarchy-bluetooth-power](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-bluetooth-power) | — | `bluetooth.device`, `bluetooth.power` |
| [omarchy-brightness-display](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-brightness-display) | `displays.brightness` | — |
| [omarchy-debug](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-debug) | — | `diagnostics.export` |
| [omarchy-default-browser](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-default-browser) | `apps.default.browser` | — |
| [omarchy-default-editor](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-default-editor) | `apps.default.editor` | — |
| [omarchy-default-terminal](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-default-terminal) | `apps.default.terminal` | — |
| [omarchy-display-text-size](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-display-text-size) | `appearance.textsize` | — |
| [omarchy-dns](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-dns) | `network.dns` | — |
| [omarchy-dock](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-dock) | `desktop.dock.autohide`, `desktop.dock.position` | `dock.pin` |
| [omarchy-font-set](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-font-set) | `appearance.font` | — |
| [omarchy-hyprland-corners](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-hyprland-corners) | `appearance.corners` | — |
| [omarchy-hyprland-monitor-scaling](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-hyprland-monitor-scaling) | `displays.scale` | — |
| [omarchy-hyprland-window-transparency](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-hyprland-window-transparency) | `appearance.transparency` | — |
| [omarchy-hyprland-workspace-layout-default](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-hyprland-workspace-layout-default) | `desktop.layout` | — |
| [omarchy-language](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-language) | `system.language` | — |
| [omarchy-plugin-remove](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-plugin-remove) | — | `plugins.remove` |
| [omarchy-shell](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-shell) | `desktop.dnd` | `plugins.clone`, `plugins.enabled`, `plugins.recover`, `plugins.remove`, `widgets.move`, `widgets.option` |
| [omarchy-shell-config](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-shell-config) | — | `dock.pin`, `profile.bar` |
| [omarchy-theme-bg-set](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-theme-bg-set) | `appearance.background` | — |
| [omarchy-theme-set](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-theme-set) | `appearance.icons`, `appearance.theme` | — |
| [omarchy-theme-set-gnome](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-theme-set-gnome) | `appearance.icons` | — |
| [omarchy-toggle-animations](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-toggle-animations) | `appearance.animations` | — |
| [omarchy-toggle-nightlight](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-toggle-nightlight) | `displays.nightlight` | — |
| [omarchy-toggle-touchpad](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-toggle-touchpad) | `input.touchpad` | — |
| [omarchy-toggle-touchscreen](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-toggle-touchscreen) | `input.touchscreen` | — |
| [omarchy-weather-location](https://github.com/omacom/omarchy/blob/v4.6.1/bin/omarchy-weather-location) | `system.weather` | — |

## 44 unclassified command routes, with the omarchy prefix omitted

- **agent** (8) — `agent account threshold`, `agent instructions`, `agent look app`, `agent look page`, `agent look plugin`, `agent look theme`, `agent make`, `agent resume`
- **audio** (1) — `audio mv7plus`
- **battery** (1) — `battery limit`
- **bluetooth** (1) — `bluetooth`
- **boot** (1) — `boot switch`
- **camera** (2) — `camera`, `camera tuning`
- **device** (4) — `device gpu hybrid`, `device keyboard toprow`, `device touchpad`, `device touchscreen`
- **dictation** (1) — `dictation hex`
- **games** (5) — `games vibes copy`, `games vibes install`, `games vibes launch`, `games vibes remove`, `games vibes update`
- **hibernation** (1) — `hibernation encrypted`
- **hyprland** (2) — `hyprland monitor resolution`, `hyprland monitor rotate`
- **icons** (8) — `icons current`, `icons extras`, `icons install`, `icons list`, `icons remove`, `icons set`, `icons switcher`, `icons update`
- **menu** (1) — `menu region`
- **models** (1) — `models`
- **network** (2) — `network ethernet`, `network wifi`
- **region** (3) — `region`, `region formats`, `region set`
- **rollcall** (1) — `rollcall`
- **runs** (1) — `runs browser`

## 27 other newly visible routes already matched by a claim or exclusion

- **hw** (3) — `hw facetimehd`, `hw razer`, `hw software rendering`
- **hyprland** (1) — `hyprland window tile`
- **install** (7) — `install ai cli`, `install ai herdr`, `install cli basecamp`, `install cli hey`, `install dictation hex`, `install gaming epic`, `install gaming tools`
- **launch** (4) — `launch files`, `launch files cwd`, `launch manual`, `launch versions`
- **refresh** (2) — `refresh dock`, `refresh herdr app`
- **remove** (6) — `remove ai antigravity`, `remove ai cli`, `remove dictation hex`, `remove gaming epic`, `remove gaming moonlight`, `remove gaming tools`
- **restart** (1) — `restart browser`
- **setup** (3) — `setup hostname`, `setup security passwordless login`, `setup security secure boot`

## 121 unclassified menu IDs

- **appearance** (7) — `appearance.dock.background.auto`, `appearance.dock.background.clear`, `appearance.dock.background.glassy`, `appearance.dock.visibility.always`, `appearance.dock.visibility.first-app`, `appearance.dock.visibility.hidden`, `appearance.dock.visibility.off`
- **install** (47) — `install.ai.cli.amp`, `install.ai.cli.antigravity`, `install.ai.cli.claude`, `install.ai.cli.codex`, `install.ai.cli.copilot`, `install.ai.cli.crush`, `install.ai.cli.cursor`, `install.ai.cli.deepseek`, `install.ai.cli.devin`, `install.ai.cli.freebuff`, `install.ai.cli.grok`, `install.ai.cli.kilo`, `install.ai.cli.kimi`, `install.ai.cli.minimax`, `install.ai.cli.muse`, `install.ai.cli.oh-my-pi`, `install.ai.cli.ollama`, `install.ai.cli.opencode`, `install.ai.cli.ori`, `install.ai.cli.qwen`, `install.ai.desktop.amp`, `install.ai.desktop.antigravity`, `install.ai.desktop.chatgpt`, `install.ai.desktop.claude`, `install.ai.desktop.grok-bot`, `install.ai.desktop.herdr`, `install.ai.desktop.hermes`, `install.ai.desktop.lm-studio`, `install.ai.desktop.openclaw`, `install.ai.desktop.opencode`, `install.ai.desktop.perplexity`, `install.ai.desktop.t3-code`, `install.browser.chromium`, `install.browser.ladybird`, `install.cli.basecamp`, `install.cli.cloudflare`, `install.cli.github`, `install.cli.hey`, `install.cli.hunk`, `install.gaming.epic`, `install.gaming.moonlight`, `install.gaming.tools`, `install.gaming.vibes`, `install.service.dingtalk`, `install.service.wechat`, `install.style.font.maple`, `install.style.icons`
- **remove** (45) — `remove.ai.cli.amp`, `remove.ai.cli.antigravity`, `remove.ai.cli.claude`, `remove.ai.cli.codex`, `remove.ai.cli.copilot`, `remove.ai.cli.crush`, `remove.ai.cli.cursor`, `remove.ai.cli.deepseek`, `remove.ai.cli.devin`, `remove.ai.cli.freebuff`, `remove.ai.cli.grok`, `remove.ai.cli.kilo`, `remove.ai.cli.kimi`, `remove.ai.cli.minimax`, `remove.ai.cli.muse`, `remove.ai.cli.oh-my-pi`, `remove.ai.cli.ollama`, `remove.ai.cli.opencode`, `remove.ai.cli.ori`, `remove.ai.cli.qwen`, `remove.ai.desktop.amp`, `remove.ai.desktop.antigravity`, `remove.ai.desktop.chatgpt`, `remove.ai.desktop.claude`, `remove.ai.desktop.grok-bot`, `remove.ai.desktop.hermes`, `remove.ai.desktop.lm-studio`, `remove.ai.desktop.openclaw`, `remove.ai.desktop.opencode`, `remove.ai.desktop.perplexity`, `remove.ai.desktop.t3-code`, `remove.browser.chromium`, `remove.browser.ladybird`, `remove.cli.basecamp`, `remove.cli.cloudflare`, `remove.cli.github`, `remove.cli.hey`, `remove.cli.hunk`, `remove.dictation.hex`, `remove.factory-reset`, `remove.gaming.epic`, `remove.gaming.moonlight`, `remove.gaming.tools`, `remove.gaming.vibes`, `remove.icons`
- **setup** (13) — `setup.default.dictation.hex`, `setup.git`, `setup.keyboard.input-methods`, `setup.keyboard.inputs`, `setup.keyboard.keybindings`, `setup.network.hostname`, `setup.region.edition.cn`, `setup.region.edition.global`, `setup.region.formats`, `setup.region.language`, `setup.region.timezone`, `setup.security.passwordless-login`, `setup.security.secure-boot`
- **system** (4) — `system.about`, `system.firmware`, `system.snapshots`, `system.snapshots.restore`
- **update** (5) — `update.config.dock`, `update.games`, `update.icons`, `update.password`, `update.process.browser`

## Four new menu IDs already matched by name or wildcard

- **appearance** (1) — `appearance.icons`
- **setup** (3) — `setup.default.browser.ladybird`, `setup.default.editor.plain`, `setup.network.dns.alidns`

## 66 menu IDs that left the actionable inventory

- **about** (1) — `about`
- **appearance** (3) — `appearance.dock.always-on`, `appearance.dock.autohide`, `appearance.unlock`
- **install** (12) — `install.ai.amp`, `install.ai.chatgpt`, `install.ai.claude`, `install.ai.grok-bot`, `install.ai.hermes`, `install.ai.lm-studio`, `install.ai.ollama`, `install.ai.openclaw`, `install.ai.perplexity`, `install.ai.t3-code`, `install.service.chromium-account`, `install.service.spotify`
- **learn** (4) — `learn.arch`, `learn.bash`, `learn.neovim`, `learn.tmux-keybindings`
- **remove** (10) — `remove.ai.amp`, `remove.ai.chatgpt`, `remove.ai.claude`, `remove.ai.grok-bot`, `remove.ai.hermes`, `remove.ai.lm-studio`, `remove.ai.ollama`, `remove.ai.openclaw`, `remove.ai.perplexity`, `remove.ai.t3-code`
- **setup** (32) — `setup.config.git`, `setup.default.agent.agy`, `setup.default.agent.amp`, `setup.default.agent.claude`, `setup.default.agent.codex`, `setup.default.agent.commandcode`, `setup.default.agent.copilot`, `setup.default.agent.crush`, `setup.default.agent.cursor-agent`, `setup.default.agent.devin`, `setup.default.agent.dsh`, `setup.default.agent.freebuff`, `setup.default.agent.grok`, `setup.default.agent.hermes`, `setup.default.agent.kilo`, `setup.default.agent.kimi`, `setup.default.agent.kiro-cli`, `setup.default.agent.mcode`, `setup.default.agent.muse`, `setup.default.agent.omp`, `setup.default.agent.openclaw`, `setup.default.agent.opencode`, `setup.default.agent.ori`, `setup.default.agent.pi`, `setup.default.agent.qwen`, `setup.direct-boot`, `setup.keybindings`, `setup.language`, `setup.monitors`, `setup.reset`, `setup.typing.input`, `setup.typing.keyboard`
- **update** (4) — `update.config.plymouth`, `update.password.drive`, `update.password.user`, `update.timezone`

## 15 retained IDs whose action strings changed

- **appearance** (1) — `appearance.background`
- **install** (1) — `install.editor.cursor`
- **learn** (2) — `learn.keybindings`, `learn.omarchy`
- **setup** (5) — `setup.config.hyprland`, `setup.config.hyprsunset`, `setup.config.xcompose`, `setup.input`, `setup.security.fingerprint`
- **trigger** (6) — `trigger.hardware.hybrid-gpu-off`, `trigger.hardware.hybrid-gpu-on`, `trigger.hardware.touchpad-off`, `trigger.hardware.touchpad-on`, `trigger.hardware.touchscreen-off`, `trigger.hardware.touchscreen-on`

## 20 retained IDs whose visibility conditions changed

- **appearance** (6) — `appearance.animations-off`, `appearance.animations-on`, `appearance.dock.position.bottom`, `appearance.dock.position.left`, `appearance.dock.position.right`, `appearance.dock.position.top`
- **install** (8) — `install.editor.cursor`, `install.gaming.geforce-now`, `install.gaming.xbox-cloud`, `install.service.dropbox`, `install.service.microsoft`, `install.service.nordvpn`, `install.service.signal`, `install.service.slack`
- **learn** (1) — `learn.community`
- **remove** (1) — `remove.gaming.xbox-controllers`
- **setup** (2) — `setup.network.dns.cloudflare`, `setup.network.dns.google`
- **trigger** (2) — `trigger.hardware.hybrid-gpu-off`, `trigger.hardware.hybrid-gpu-on`

## Removed or renamed executable files

Of the 20 names gone from the source tree, these are referenced literally in Control workflow data. Check for separately installed tools and equivalent routes before retiring a workflow. This scan excludes split command arguments, so also review settings such as `appearance.plymouth`.

- `setup.direct-boot` — `omarchy-setup-direct-boot`
- `install.service.chromium-account` — `omarchy-install-chromium-google-account`
- `install.service.spotify` — `omarchy-install-service-spotify`
- `update.config.plymouth` — `omarchy-refresh-plymouth`
- `appearance.unlock` — `omarchy-plymouth-reset`, `omarchy-plymouth-set`, `omarchy-plymouth-set-by-theme`, `omarchy-plymouth-switcher`
- `appearance.unlock.reset` — `omarchy-plymouth-reset`
- `agent.account.mode` — `omarchy-agent-account-mode`
- `refresh.sddm` — `omarchy-refresh-sddm`

Other removed file names include `omarchy-boot-direct`, `omarchy-hw-dell-xps13-dx13260-ptl`, `omarchy-hw-dell-xps13-sidecar-amps`, `omarchy-installed-service-dropbox`, `omarchy-installed-service-tailscale`, `omarchy-launch-config-editor`, `omarchy-plymouth-current`, `omarchy-plymouth-list`, `omarchy-plymouth-preview`, `omarchy-screensaver`.

## Control v0.7.1 command review

The counts above compare the original v0.7.0 catalog. Control v0.7.1 retains all 52 base hashes and recognizes 27 of the 28 changed entry points by exact SHA-256. The two 4.6 tags differ on `theme-set`, where 4.6.1 suppresses a Hyprland diagnostic. Both variants are recorded. Names below omit the `omarchy-` prefix.

| Entry points | Reason for accepting the 4.6 versions |
|---|---|
| `bar`, `dock`, `shell-config`, `shell`, `plugin-remove` | Layout and pin data keep their shapes. Use the new dock visibility and background modes on 4.6. The shell still accepts the relevant IPC calls in a Wayland session. The changed interactive plugin prompt is outside Control's scripted path. |
| `theme-set`, `theme-set-gnome`, `theme-bg-set` | Theme hooks still run after desktop changes. Follow GNOME's new Adwaita default, check the separate icon helper and account for shell transitions and the boot background helper. |
| `font-set`, `display-text-size`, `default-terminal` | Terminal config updates now follow symlinks. Setting arguments remain valid, including the default terminal's XDG fallback. |
| `hyprland-corners`, `hyprland-window-transparency`, `hyprland-workspace-layout-default`, `toggle-animations`, `toggle-nightlight` | Refresh targets, comments and layout order changed. Toggle arguments and nightlight state remain compatible. Check the animation and hyprsunset helpers. |
| `audio-output-sink`, `bluetooth-power`, `brightness-display` | The same operations now handle BlueZ sinks, individual rfkill IDs and brightnessctl output changes. |
| `toggle-touchpad`, `toggle-touchscreen` | The wrappers delegate to device-specific helpers and a shared input toggle. Check both before allowing the corresponding change. |
| `dns`, `language`, `weather-location` | Existing DNS choices remain valid alongside AliDNS. Language delegates session and initial font setup. Weather accepts the existing coordinate form with stricter validation and optional country. |
| `debug` | Even print mode publishes a second raw copy. Private export requires reviewed source and battery helper bytes, redirects the log, removes the shared copy step and strips the menu including its upload code. |
| `default-browser`, `default-editor` | Use the reviewed helpers for detection. Control sets only the browser through XDG settings and writes only the editor preference. Full setup, including managed browser extensions and editor MIME associations, requires a separate guided action. |

The `hyprland-monitor-scaling` hash stays unapproved. It can reposition adjacent outputs without checking physical persistence. Control routes 4.6 scaling through the whole-layout preview even after a manual compatibility acceptance. The live 4.6.1 check reports this one changed command.

To verify [the recorded hashes](../src/data/compat.json), unpack the three source archives under `build/omarchy-audit/omarchy-<version>/bin` preserving LF bytes and run `python tools/gen-compat.py --sources build/omarchy-audit --check`. The [generator](../tools/gen-compat.py) lists delegated helpers separately so 4.5 commands do not require the newer scripts. This check verifies source identity. Live device behavior still needs a desktop smoke test.
