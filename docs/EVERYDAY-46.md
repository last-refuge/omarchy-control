# Everyday settings on Omarchy 4.6

These settings use the same catalog and validation in the window and in the CLI.
Use `get` to see live values and choices. A `plan` checks a proposed value
without running the writer. Use `history` to check the result of a change and
whether it can be undone.

## Appearance → Icons

| Control | What it changes |
| --- | --- |
| **Icon pack** (`appearance.icons`) | The desktop icon theme used by apps, including file and folder icons. A fixed pack can persist across desktop theme changes. |
| **Omarchy icon set** (`appearance.omarchy_icons`) | Omarchy's app artwork. Templates take their colors from the active desktop theme. Original uses the apps' own artwork. |
| **Launcher integration** | Whether Control uses desktop pack icons in the launcher. Individual app overrides can take precedence. |

Choose Papercraft, Original or an installed user set. A user's same-named
set can replace individual built-in icons. Omarchy redraws templates when
the theme changes. Switching sets leaves Control's desktop pack, launcher
integration and per-app overrides untouched. Those choices can mask a
redrawn icon, and an open app may cache the previous image.

Search for **Install an Omarchy icon set** for the guided Git workflow.
Review the source before installing. Update and removal also use Omarchy's
tools. A successful selection verifies the name reported by Omarchy.
Reopening an app or checking the launcher confirms its actual artwork.
Undo requires the previous set to remain available. Profiles skip sets.

## System & maintenance → Language and time

**Regional formats** (`system.formats`) changes date, number, currency, paper
and measurement conventions independently of language and time zone. The
picker reads the installed locale registry through Omarchy and shows a
sample beside each region. **Follow language** restores inherited formats.

Applying a choice can prompt for authorization to generate a locale.
Omarchy updates the session environment and can restart its shell. Reopen
existing apps to pick up the new formats. Control leaves custom or linked
region files alone. Profiles skip this machine's format selection.

**Omarchy edition** (`system.edition`) reports the regional edition.
Switching edition is a separate guided action. On 4.6 the Global DNS
choices include Google and Cloudflare, the China edition offers AliDNS,
and both support DHCP. An existing provider can still be reported after
an edition change. Review the current edition before requesting a change.

## Input & accessibility

**Default touchpad gestures** (`input.gestures`) controls the stock three-
and four-finger gestures. Omarchy reads this flag before loading the
usual Control module. Disabling gestures inserts a marked assignment
immediately above the stock import in `hyprland.lua`. Enabling gestures
removes that line. Control checks the file and Hyprland's reload result.
A personal assignment stays in place. Custom gestures in `input.lua` may
still be active. Try a swipe on the device to confirm its behavior.

**Keyboard top row** (`input.keyboard.toprow`) reports the preferred
function or media key mode. On supported keyboards, use the dedicated
actions to run Omarchy's administrator workflow. Some changes take effect
at the next boot. A keyboard that manages Fn lock in firmware may only
support switching it on the keyboard itself.

## Power & session

**Battery charge limit** (`power.charge_limit`) uses the hardware's own
limit. Where the kernel exposes the active threshold, Battery shows the
actual percentage. The limit applies to supported system batteries.
A peripheral or an absent cell does not count as a system battery.

| Choice | Behavior |
| --- | --- |
| `on` | Enable the hardware limit. |
| `off` | Allow full charging. |
| `once` | Allow one full charge. Omarchy's battery service restores the limit on full charge or unplugging. Keep the service running. |

A verified top-up means the helper reports `once`. Check the limit again
after charging or unplugging. Control cannot promise future reactivation.
Charge actions have no automatic undo and are never replayed by profiles.
When batteries disagree, a limit is unsupported or a read fails, Control
declines to apply a change. A failed write can affect some batteries.
Inspect their state before retrying.

The battery summary reports current charge separately from health
(full capacity divided by design capacity). Full capacity in watt-hours
requires an energy reading. When available, the chart shows the shell's
last saved charge for each of 24 hourly intervals. Missing hours stay
blank. Screen-on time sums reported intervals only. The shell saves
periodically, so its live power panel can have fresher information.
Last-sleep drain requires an unplugged sleep of at least five minutes and
a valid reading from the sleep hook. For additional details or missing
history use **Open Omarchy power panel**.

## Read-only checks

```sh
omarchy-control get appearance.omarchy_icons --api-version 1
omarchy-control get system.formats --api-version 1
omarchy-control get system.edition --api-version 1
omarchy-control get network.dns --api-version 1
omarchy-control get input.gestures --api-version 1
omarchy-control get input.keyboard.toprow --api-version 1
omarchy-control get power.charge_limit --api-version 1
omarchy-control system battery --api-version 1
```

On December 16, 2026, the development build read three available icon sets,
55 format rows plus Follow language, the Global edition and three DNS
choices on Omarchy 4.6.1-1. The keyboard reported unsupported top-row
control. UPower confirmed an enabled limit, and the kernel reported the
same 90% threshold. Control's battery query separated a peripheral from
the system battery and read 24 hourly samples. These were read-only checks.

Before release, test theme recoloring with per-app overrides, locale
generation and cancellation, the China edition, actual keyboard and
touchpad changes, and battery reactivation after AC changes and resume.
Use a disposable configuration for changes and check that undo preserves
unrelated edits. See the [support plan](OMARCHY-4.6-PLAN.md) for the
complete release checks.
