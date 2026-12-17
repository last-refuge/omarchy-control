# What has and has not been verified

## December 16, 2026 · Control 0.7.1 release rehearsal

See the [manual release checklist](RELEASE-0.7.1-CHECKLIST.md) for acceptance on actual installations. This rehearsal used isolated builds of the working tree. Package tests used temporary roots with activation hooks masked. No package was published or installed on the running system.

| Area | Evidence |
|---|---|
| Release workflow | `tools/release-build.sh v0.7.1` passed in a clean source copy. Qt reported 1,013 passes including suite setup and cleanup (588 functions and 1,011 test rows), no failures and no skips. All 12 package and 10 installer checks passed. A wrong tag and a checksum-valid package for the wrong pinned version were refused. |
| Release artifact | The local x86_64 rehearsal package passed `sha256sum -c SHA256SUMS`. Its extracted executable reported 0.7.1, matched the coverage ledger and accepted 14 offscreen page requests without QML errors. The local digest is `4b1f5f0f8441d8e91e13b6baa34aff83158c9263d1779f86dd29f2645215e6cd`. A later CI build will generate its own checksum. |
| Other automation | All 41 Python tests passed. CLI accounting found 95 classified provider operations and no unclassified methods. Translation checks passed with English fallback still in use. The three archived source trees matched the compatibility records. |
| Upgrades | GitHub 0.6.0-1 and 0.7.0-1 packages matched their release checksums. The signed Omarchy repository 0.6.0-2 package matched its repository checksum. All three passed 14 checks each, including upgrading to 0.7.1-1 and preserving user preferences through removal. Invalid desktop metadata, a wrong launch command and a file outside `/usr` each failed the package check. |
| Command lifetime | Before the fix, the same closed-page callback caused a crash during a full run and incorrectly executed in a focused run. Three regression tests passed in 20 consecutive rounds after the fix. They exercise an active read, a queued read and a callback that releases the runner. |
| Profiles | 14 disposable pacman checks covered installation and removal during profile restore. The editor fixture distinguishes Neovim on 4.5 from Plain on 4.6 when suggesting changes and detecting conflicts. |
| Desktop simulation | The pinned Qt kit passed 86 checks including private-socket reconnect. The display watchdog passed 34 checks. Private network tests passed 61 discovery and 92 preview checks, including expiry. |
| Helpers and artwork | Each of 4.5.0, 4.6.0 and 4.6.1 passed 39 CLI workflow checks and 13 desktop icon checks. The last icon state was correct after overlapping switches, although an intermediate read occasionally warned. The 4.6.1 renderer applied and undid Original, Arcade and a temporary custom set while preserving personal artwork. |
| Agent discovery | Both skills appeared in 15 of 16 isolated cases. Claude Code required its dedicated directory when generic registration alone was tested. No model turns or live package activation were tested. See [CLI readiness](CLI-AGENT-READINESS.md). |
| Live reads | An Omarchy clock with no explicit vertical format exposed an inherited-value read failure. The fixed reader passed with the three archived bar helpers. A repeat on 4.6.1-1 with Hyprland 0.57.2 found 97 readable settings, two inapplicable legacy controls, no read failures and only optional Notes missing. Rollcall reported eight passes and two skips. |

## December 16, 2026 · Omarchy 4.6.1 development build

On Arch Linux x86_64 with Omarchy 4.6.1-1, Hyprland 0.57.2 and Qt 6.12.1, the running desktop was used only for reads. No live setting was changed.

| Check | Result |
|---|---|
| Automated checks | All 583 Qt test functions (1,006 test rows, excluding per-process setup and cleanup) passed offscreen in five batches. All 41 Python tests passed. CLI accounting found no unclassified operations. The translation check passed with English fallback still in use. |
| `coverage --live` | 345 routed commands, 138 explained exclusions, all 415 actionable stock menu rows routed. The menu matches tag 4.6.1. |
| `doctor --json` | 95 readable settings including a custom gesture declaration, four unavailable and zero read failures. The old dock switch, Plymouth and two clock controls were inapplicable. 495 of 496 route checks resolved. The optional Notes app was absent. |
| `features rollcall --json` | Eight passes, panel and backlight skipped, no failures. |
| Compatibility | The only changed helper reported is the direct monitor scaling command. The packaged launcher index matched the 4.6.0 and 4.6.1 sources. |
| Archived commands | With a temporary home, simulated version response and each tag’s actual helper tree on PATH, `compat --json` found no changes on 4.5.0 and only direct scaling on 4.6.0 and 4.6.1. |
| Default preferences | Using a temporary home, stub app executables and desktop files, real 4.6.1 readers and XDG settings, Control applied and undid Zed → Plain and Firefox → Ladybird. The unrelated plain-text association survived. |
| Isolated Hyprland | In a separate nested 0.57.2 compositor with a temporary home, minimal Lua configuration, private socket and simulated touchpad presence, 19 distinct input and appearance values changed and returned to their starting values after undo. The blur size check started at its requested value. No configuration errors appeared. This checks parsing, reload and restoration only. |

The [everyday checks](EVERYDAY-46.md) include hardware charge threshold, history, format and icon reads. Use the [display](DISPLAY-PREVIEWS.md) and [device](FEATURES.md) procedures on representative hardware before release. Outstanding tests include actual display recovery, monitor migration across reconnect and logout, dock and launcher visuals, battery reactivation, gestures on hardware, camera and MV7+ changes, paired and offline model behavior, clean and upgraded installations, China edition, ARM, package activation and privileged workflow cancellation. No changes to boot configuration, credentials or managed devices were attempted on the running desktop.

## Omarchy UI on main

On December 12, 2026, the Qt 6.12.1 build on Arch Linux x86_64 passed 973 Control tests, 41 Python tests and 11 package checks. The pinned kit passed 86 Qt checks including first theme creation, live palette replacement, reduced motion and simulated Hyprland reconnection. The offscreen suite visits every page and checks for QML warnings. The screenshot harness uses fictional data.

Repeat the [source checks](../README.md#development) after kit changes. A physical desktop session is still needed to verify compositor behavior and hardware. The nested-session results below predate this interface.

## November 6, 2026 baseline

### Verified

| Check | Evidence |
| --- | --- |
| 395 automated tests | `bin/test`, all passing on repeated runs, against fake commands in a temporary root. PATH there holds only fakes and plain file utilities, so a test cannot reach the desktop |
| 124 checks against real Hyprland 0.56.2, the real Omarchy shell, and real Omarchy scripts | `tools/nested-check.py`, details below |
| Package install, upgrade, and removal | `tools/package-check.sh`, the real package in a disposable pacman root, with real `pacman` under `fakeroot` |
| All 77 typed settings read correctly on real hardware | `omarchy-control doctor` on Omarchy 4.5.0-3; recorded in `live-evidence.json` |
| 391 of 392 routes resolve to an installed executable | Same run. `omarchy-notes` is not installed on that machine, and the row says so. None were launched |
| Curl installer | `tools/installer-check.sh` runs `install.sh` against real release files in a local mirror, installing the real package into a disposable pacman root. It refuses a tampered package or missing checksums before pacman runs, and a truncated download runs nothing |
| Release build | The steps in `.github/workflows/release.yml` ran in a clean `archlinux:base-devel` container: tests, package check, package build, checksums, installer check. The workflow then published v0.1.0 on GitHub |
| In-app updates | Fixture-tested with fake `curl` and `sudo`, including a real click through Check, Install, and Restart on the About page. See the real run below |
| Real install and update | On November 6, 2026, Jason installed v0.1.0 with the curl installer from GitHub, then updated to v0.1.1 through About: Check for updates, Install update with his password at `sudo`, and Restart now. He confirmed it all worked. The same paths also passed from the command line against GitHub, in a disposable pacman root |
| Icon packs through Omarchy's real scripts | `tools/icons-check.sh` runs the real `gsettings` on GLib's keyfile backend, the real `omarchy-theme-set-gnome` and `omarchy-hook`, and the real binary, under a throwaway `HOME`. A fixed choice survives theme changes with no window open, including overlapping switches, and following, reset, and undo all land on the right pack. It checks that the real value did not move. It models `omarchy-theme-set`'s ordering rather than running it |
| Coverage against the 4.5 inventory | 433 of 433 public commands and all 356 actionable menu rows have a destination or recorded reason |
| Accessibility tree | Every control reachable by Tab, on every page, reports a name through Qt's accessibility layer, and Tab scrolls to keep focus on screen. No screen reader has actually spoken it |
| Layouts | Real QML on every page: dark and light, sharp and rounded, Arabic and German at the largest text size, 620px wide, and this machine's live data (read-only, config files confirmed untouched) |
| Independent adversarial review | 33 findings on the code that changes things, covering data loss, false success, and semantic mistakes against Omarchy's scripts. All were fixed, and the concrete ones have regression tests |

### What the nested session proves

`tools/nested-check.py` runs Hyprland and the real Omarchy shell as a window on the desktop, with a temporary `HOME` and runtime directory, and without Omarchy's autostart. Tools that act on the whole machine (`sudo`, `systemctl`, `nmcli`, `pactl`, `pkill`, and others) are stubbed first on PATH, and logged. An isolated runtime directory was confirmed unable to reach the desktop's own shell.

- **60 of 76 writable settings verified:** see the ledger entries with status `verified`. Nearly all went through apply, read back, and undo, including theme, font, background, notifications, clock format, touchpad options, and every blur row. This found real bugs that fakes could not: Omarchy scripts that exit 1 after succeeding when the shell is down, and a touchpad Lua key spelled differently from its `getoption` name.
- **Display recovery:** the recovery check passes against real Hyprland, using the real detached watchdog. A preview left alone restores itself, restores on request, and restores after the app is killed mid-preview. A kept layout survives a Hyprland reload.
- **Owned Lua:** one marked import in the right place, no config errors from overrides, shortcuts, or window rules, and undo refuses after an outside edit.
- **Blur:** Glassy windows, turned on through Omarchy's own command, bring Omarchy's glass. Each blur row's value then wins over it in real Hyprland, from the second owned file whose one line sits after the toggles, and reads back and undoes. Undoing the last choice removes that file and its line and brings the glass values back. Glassy windows keep their blur with Animations and blur off, as the status row says.
- **Shell:** plugin toggles and bar widget moves work through it. Five panel routes answer over IPC. With the shell killed, shell-only settings and panels report that plainly.
- **Helpers:** the config editor, a TUI, and a terminal workflow each open a real window.
- **A real window:** correct Wayland app ID, no QML warnings. Real key events through a real keymap drive Ctrl+K, search, Enter, `?`, Esc, and Q. A second launch hands over and leaves one window. The accent color and Arabic mirroring follow file changes live.
- **The tray:** on a private bus that starts nothing on its own, the real shell hosts the app's icon, named for the app. Closing the window keeps the app running in the tray, clicking the icon brings the window back, a launch from the hidden state shows the one window, and Quit in the tray's menu ends the app and removes the icon. No warnings.
- **Launcher and dock icons:** choosing Yaru-blue through the app builds the layer from the real packs and launchers, and the real shell's own index command, taken from its `AppLibrary.qml`, takes every layer icon first. Yaru's PNG icons reach it as SVG. Twelve rebuilds while that index runs in a loop never show it a half-built or missing layer. After a real theme switch, Omarchy's hook runner moves the layer to the new theme's pack, and Omarchy's `post-update` hook gives a newly added app its icon. The pack is named in the GTK files and `kdeglobals`. Turning the switch off removes the layer, and the index falls back. The theme switch's own detached batch runs its hooks after the retints, which never finish in this session, so the hooks were run the way that batch runs them.
- **App launchers:** renaming and hiding a real package's launcher through the app makes a copy that Omarchy's own `hidden-entries.sh` reports as hidden, with the package's file untouched. Omarchy's own Remove on that copy takes it away and brings the package's launcher back, the same as Reset.

It is a nested session: one virtual output and no real devices. The touchpad reported to it is simulated, while the options set on it are real.

### One accidental write

On November 6, 2026, while auditing GSettings for icon packs, a test meant to be isolated reached the real session and left `org.gnome.desktop.interface icon-theme` set to a nonsense value for about a minute. It was run as `dbus-run-session -- env HOME=... gsettings set ...`. The `env` reaches only the child, and the bus started `dconf-service` with the real environment. The value was restored to the `Yaru-blue` recorded just before, and the other keys in that schema were checked. `tools/icons-check.sh` uses the keyfile backend instead, which has no bus or dconf involved, and fails if the real value moves. Restoring it took a detour: the running service compares a write against what it holds in memory, so writing the old value back did nothing until a different value was written first.

## Not verified

These need your real session or hardware. Jason decided on November 6, 2026 to run them himself, using the checklist below:

- **Blur on a real session:** how each strength looks and performs, and whether anything stutters. The steps are below.
- **Icon packs on a real session:** which apps visibly change, and whether they need reopening. Login was checked by reading Omarchy's source, which sets the icon theme only at first run and on theme changes; it has not been observed. The steps are below.
- **16 writable settings:** brightness, night light, DNS, Wi-Fi band, three power profile rows, language, touchscreen, the five Superwhisper rows, and the icon pack and launcher icons rows. The first fourteen read correctly on real hardware (touchscreen aside, where none was reported), and their writes are fixture-tested only. The icon rows went through the nested session and the icon checks, but not a real desktop session; see [Icon packs](#icon-packs).
- **Devices:** real sound routing, Bluetooth, Wi-Fi switching, and NetworkManager checkpoints, where polkit's real answer is unknown. Services and startup-app changes too.
- **Other helper routes,** especially installers and removals, which were deliberately not run. Their routes resolve.
- **Display hardware:** arranging real monitors, modes, rotation, hotplug. The recovery mechanism is proven, on one virtual output. The Displays page's states are drawn from the sandbox, including a real watchdog preview against fake displays; dragging with a real pointer, per-display brightness over DDC/CI, and unplugging a cable mid-edit are not yet observed. The steps are below.
- **The installed package on this machine,** in the real launcher with the real icon.
- **A screen reader speaking,** though the accessibility tree is checked.
- **Hardware not on the audit machine:** desktops, other GPUs.

## Languages

Danish, German, Arabic, and Simplified Chinese are 100% translated: 881 interface and 1068 catalog strings. The Danish, German, and Arabic translations are machine-written and not reviewed by a native speaker. Simplified Chinese (`zh-CN`) was contributed by MonroeLiang in #17; its strings for the blur controls were machine-written afterwards and wait for review. The other 46 Omarchy languages fall back to English per string, with the framework, plurals, and layout direction ready. The plan treats language-switch support and translation coverage as separate facts. Jason decided on November 6, 2026 to leave those languages on the English fallback rather than ship unreviewed machine translation.

## First live run

These go from harmless to consequential. Stop at anything surprising, and use `omarchy-control history` and `undo`.

```sh
bin/install
omarchy-control doctor
omarchy-control open
```

1. **Look:** switch themes from the Omarchy menu with the window open. The window should follow. Do the same with `omarchy language da`, then back with `omarchy language en`.
2. **Reversible settings:**
   ```sh
   omarchy-control apply power.stayawake true
   omarchy-control apply power.stayawake false
   omarchy-control apply desktop.bar.position bottom   # Check the bar moved
   omarchy-control apply desktop.bar.position top
   ```
3. **Idle timers, the plan's first path:** set Lock after in the window, check `shell.json` kept its other keys, then press Ctrl+Z.
4. **Owned Lua:** change Key repeat rate. Approve the prompt, then check `git diff`-style that `hyprland.lua` gained exactly one line. Choose Use default, and `omarchy-control.lua` should lose the value.
5. **Display recovery:**
   ```sh
   omarchy-control selftest display
   ```
   This moves your first display 8 pixels for three seconds, so windows may shift very slightly, and then it should move back on its own. It is already proven on nested Hyprland; this proves it on your hardware, and unlocks the Arrangement editor. Then preview a harmless layout change on the Displays page, and let it time out without pressing Keep.
6. **Wi-Fi switch:** with a second saved network nearby, connect and let the timer run out without pressing Keep. The previous connection should return.

## Icon packs

Stop at anything surprising, and use `omarchy-control history` and `undo`. This changes your real icons, and undo puts them back.

1. **Choose one:** open Appearance, then Icons, and pick a pack. Open Files. Its folders should change. Note any app that needs reopening. Open the launcher (Super + Space) and the dock's app grid: their app icons should come from the pack, or be the app's own where the pack has none, as Launcher and dock icons lists. Note how long the dock takes to change. They resolve app icons from their own list across all packs, so they are not expected to follow.
2. **Keep it:** with Omarchy Control closed, switch themes twice. The pack should stay. Log out and back in. It should still stay.
3. **Follow:** pick Follow desktop theme, then switch to `catppuccin`, which asks for `Yaru-purple`. Files should follow.
4. **Undo:** in History, undo each change, newest first. The first undo of all should remove `~/.config/omarchy/hooks/theme-set.d/90-omarchy-control-icons` and `~/.config/omarchy-control/icons.json`, and leave `gsettings get org.gnome.desktop.interface icon-theme` where it started.
5. **Import:** download a pack. Drag the downloaded archive onto the tiles, and separately use Import archive. Then extract it and do the same with its folder and Import folder. Try one that holds several packs, such as Papirus, whose dark variants link into the main pack: each should arrive, and its dark variant should show icons. Each should say Imported and change nothing until you press Use this pack. An imported pack can change launcher and dock icons even when it is not chosen, because their list reads every pack. 
6. **Launcher icons off and on:** turn off Launcher and dock icons. `~/.icons/omarchy-control` should be gone, and the launcher should go back to mixing packs the next time it opens. Turn it on again.
7. **Remove:** hover a pack you imported and press its trash button, or focus it and press Delete. It should go to the Trash (check your file manager's Trash), and undo in History should bring it back. Try removing the pack in use, and a pack another one builds on: each should explain why it stays.
8. **An app's launcher:** in Apps, open Installed apps and edit an app from a package: rename it, give it an icon from your pack, and save. The launcher should show the new name and icon the next time it opens, and `/usr/share/applications` should be unchanged. Hide another app and check it leaves the launcher. Undo both in History. Then edit a web app, and use Reset.
9. **Other apps:** open an XWayland GTK 3 app and a KDE app, if any are installed. Note whether they follow the pack now that `~/.config/gtk-3.0/settings.ini` and `~/.config/kdeglobals` name it.

## Blur

Stop at anything surprising, and use `omarchy-control history` and `undo`. This changes how your desktop looks, and undo puts it back.

1. **Off:** with Window transparency on Transparent and Bar background not Glassy, open Appearance, then Blur. It should say Off and explain how to turn blur on. The rows should show Omarchy's glass values.
2. **On:** set Window transparency to Glassy. Blur should say Behind Glassy windows and menus, and a terminal over a busy background should look frosted.
3. **Strength:** drag Blur strength through each step. Each should look stronger than the last, with no stutter at Omarchy and Medium. Note how Strong and Very strong feel while moving windows. The first change asks to add one line to `hyprland.lua`; it should go after `require("default.hypr.toggles")`.
4. **Look and reach:** change Brightness, Color boost and Grain, and turn off Blur menus and popups, then right-click in Files. Turn on Floating windows show only the wallpaper and drag a floating window over another.
5. **Animations and blur:** turn it off. Glassy windows should keep their blur, and the Blur row should say so. Turn it back on.
6. **Reset:** press Reset blur to Omarchy's. `~/.config/hypr/omarchy-control-blur.lua` and its line in `hyprland.lua` should be gone, and the blur should look as it did in step 2.
7. **An app:** in Desktop, add a Don't blur window rule for an app's class, and check that app is no longer frosted. Remove the rule.

## Displays page

Stop at anything surprising. Every layout change here is a preview that undoes itself unless you press Keep.

1. **Selection:** with two displays connected, click the one the window is not on. The inspector, the Screen heading, and the brightness row should all name it, and the desktop's focus should not move.
2. **Brightness:** with an external display selected, move Screen brightness. Only that display should change. A monitor without DDC/CI should show the row as unavailable, with the reason.
3. **Scale:** select the display the window is not on. Before the recovery check, the Scale row should say why it cannot change it right away. After it, choosing a scale should mark it Changed and show Changes not applied, with nothing moving yet.
4. **Drag:** drag a display next to another. Its edge should meet the other's. Preview layout, then let the countdown run out. The previous layout should come back, and the page should say Hyprland reports the layout from before the preview.
5. **Unplug:** stage a change for an external display, then unplug its cable. The page should say its changes were dropped, keep any others, and select a display that is still connected.

## Repeating the update check

This passed on November 6, 2026, and only needs a machine on the older version. `pacman` skips an identical version, so a locally built package has to go first.

1. Remove the local package with `sudo pacman -R omarchy-control`.
2. Install the older release with the curl line from the README, adding `| bash -s -- --version 0.1.0` in place of `| bash`.
3. Open About, then use Check for updates, Install update, and Restart now. About should then show the latest version.

To record a passing write as verified, add it to `docs/live-evidence.json` with `"status": "verified"` and what you did, then run `bin/coverage`. `tools/nested-check.py --record` does this for the nested checks.
