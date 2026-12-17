# Control 0.7.1 manual release checklist

Target the x86_64 Global release on Omarchy 4.6.1. Also check a machine upgraded from 4.5, including its existing Control preferences, and a 4.5 regression session. Use a spare machine or a restorable VM for installation, account, security and destructive workflow tests. Use physical hardware for display, network and power checks.

Record the Control package and checksum, Omarchy version and edition, Hyprland version, hardware, and whether this was a fresh install or upgrade. For each item, record **pass**, **fail** or **untested** with a reason. Keep any logs local and redact account, machine and network details before sharing.

## Verify the candidate first

- [ ] **Package identity.** In the release folder run `sha256sum -c SHA256SUMS`. Launch from the menu and confirm About shows 0.7.1. Check `type -a omarchy-control`, `pacman -Q omarchy-control` and `/usr/bin/omarchy-control --version`. A per-user binary or desktop entry can win over the system package even when both report 0.7.1. Quit the tray instance before switching builds.
- [ ] **Baseline.** Run `omarchy-control doctor`, `omarchy-control coverage --live` and `omarchy-control features rollcall --json`. Explain any unavailable settings, skipped devices, changed helpers and unresolved destinations. Direct scaling is intentionally guarded on 4.6. Use Arrangement. Save the stock menu, plugin and hardware differences for each installation.

## Release-critical checks

- [ ] **Clean install and upgrade.** Install the candidate in a signed-in session. On a second test system update from a published Control package with saved pins, history, profiles, dock choices and a custom skill. Check the launcher, tray and CLI after restarting and signing in again. Verify the original data survived. Repeat removal and reinstall on the disposable machine.
- [ ] **Agent integration.** Check `omarchy-control skill status` after installation and the next login. Start a fresh supported agent session, check discovery, then update or relink stock skills. Verify custom files and opt-out survive. Confirm removal restores prior links. See [lifecycle checks](AGENT-LIFECYCLE.md).
- [ ] **Display recovery.** At a physical console, connect an external monitor. Run the recovery check in Displays → Arrangement. Preview a small change and let it time out. Repeat with the initiating process closed. Both times confirm the usable picture returns on every screen and the saved layout stays unchanged. Only choose Keep after visually verifying the picture.
- [ ] **Layout migration.** On an upgraded machine, review `omarchy-control display migrate --dry-run`. Preview, cancel and check the old rules remain. Repeat and Keep a usable layout. Verify backups, other Lua settings and the saved layout across reload, logout, unplugging and changing ports. Ambiguous identities or conflicting custom rules must pause saving. See [display checks](DISPLAY-PREVIEWS.md).
- [ ] **Physical outputs.** Check mixed DPI, rotation, refresh, per-display brightness, mirror/extend and the laptop panel toggle. Confirm only the selected monitor changes brightness. Check that an unsupported output gives a reason, and disabled outputs stay disabled after other layout edits.
- [ ] **Network recovery.** Use a spare connection with local console access. Preview Ethernet or open Wi-Fi changes, cancel authorization, then exercise timeout, explicit revert and Keep. Check real connectivity and prior routing after each. Test secure Wi-Fi and Bluetooth pairing through the stock prompts. See [network checks](NETWORK-PREVIEWS.md).
- [ ] **Data protection.** Capture a profile with Neovim explicitly selected on 4.6. Confirm a conflicting restore asks before replacing it. Test a fresh-machine restore with apps and file associations, including interruption and resume. Confirm 4.5 skips incompatible dock modes and preserves its existing preferences.

## Everyday desktop and hardware

- [ ] **Window lifecycle.** Switch pages rapidly during refresh, close to tray, reopen from the launcher and quit while readings are in progress. Confirm the app stays responsive and reopening raises one window.
- [ ] **Bar clock.** With a clock that only has a horizontal format saved, move the bar to a side. Confirm the inherited stacked time matches the display. Choose another format, undo it, then move the bar back. A bar without the Omarchy clock should disable both controls.
- [ ] **Dock.** Try always, first-app, hidden and off with auto, glassy and no background on tiled and floating workspaces. Check pin order, app grid, bar-edge conflicts and reset cancellation. On 4.5 check the legacy automatic hiding switch.
- [ ] **Appearance and input.** Switch Omarchy artwork between Papercraft, Original and a custom set. Change the desktop icon theme separately. Switch themes several times quickly with Control closed. Check that the selected pack returns and the launcher, dock and file manager repaint correctly after the last change and again after login. Check fixed overrides, undo, light/dark appearance, blur, reduced motion and high DPI. Try real gestures, alternate keyboard layouts and top-row mode. Existing custom bindings and gestures must remain intact.
- [ ] **Defaults and region.** Switch browser and editor, verify in newly opened apps and undo. Check unrelated file associations survive. Test regional formats, cancellation of locale generation, Follow language, and existing language and timezone. Check long labels, a right-to-left language and fallback text.
- [ ] **Battery.** Check the actual hardware threshold, one-time top-up and reactivation after full charge or unplugging. Suspend and resume. Compare history, screen-on time and sleep drain with the power panel. Missing data should stay unknown.
- [ ] **Agents and models.** Test installed and missing runtimes, low memory, local and paired defaults, offline peers and account alert thresholds. Opening the page should not download, pair or launch an agent. Confirm the selected default on the next launch.
- [ ] **Devices.** Test audio routing, Bluetooth reconnect, camera adjustments and Shure MV7+ auto/manual restrictions. Verify actual image and sound changes, unplug during refresh, and check absence and reconnect behavior.
- [ ] **Guided actions.** On a disposable installation, test representative install/remove, hostname, boot, login, disk password, fingerprint, hibernation, firmware and snapshot workflows. Check cancellation before applying and independently confirm actual state after completion where safe. Avoid real credentials and production systems.

## Additional support claims

- [ ] **4.6.0 and China edition.** Check 4.6.0 theme changes on a real session. On a disposable China installation verify AliDNS, regional app visibility, formats and the edition switch. Record edition-specific inventory differences.
- [ ] **ARM.** Require separate hardware and package evidence before claiming ARM parity. The current release installer targets x86_64.

Record failures and untested scenarios in the [verification record](LIVE-CHECKS.md). A reproducible loss of settings, failed rollback or unsafe change should block release. List unverified hardware and regional behavior explicitly in release notes.
