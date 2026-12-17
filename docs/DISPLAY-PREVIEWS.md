# Durable display previews

API v1 provides complete output discovery and full-layout previews with an
independent watchdog. The existing single-output `display preview <output> <x>
<y>` interface remains available for old scripts.

```sh
omarchy-control display status
omarchy-control display check --dry-run
omarchy-control display check --yes
omarchy-control display layout /absolute/layout.json --dry-run
omarchy-control display layout /absolute/layout.json --yes
omarchy-control display migrate --dry-run
omarchy-control display migrate --yes
omarchy-control display preview status [token]
omarchy-control display preview revert <token>
omarchy-control display preview keep <token> --yes
```

Discovery awaits bounded monitor and compositor-version reads. A failed source
remains unknown; an empty output array is a known empty inventory. No command
above proves physical visibility. The recovery check briefly moves one enabled
output eight pixels, observes it, then verifies the watchdog's timed restoration.
Its pass applies only to the reported Hyprland version.

The layout file is a UTF-8 JSON array, one row per reported output. `output` is
required. Omitted mutable fields inherit fresh reported state. Supported fields
are `mode`, `x`, `y`, `scale`, `transform`, `enabled`, `mirrorOf` and `vrr`.
Coordinates are integers in -131072..131072, transform is 0..7, and enabled scales
are 0.25..8. Modes must be offered or currently in use. Scales normalize to valid
mode divisions. At least one output stays enabled. Unknown keys, duplicate outputs,
missing outputs, invalid types and stale supplied identity fields are refused.
Full rows from `display status` can be reused; descriptive fields are read-only.

```json
[
  {"output":"eDP-1","x":0,"y":0,"scale":1.25,"enabled":true},
  {"output":"DP-1","x":1536,"y":0,"scale":1,"enabled":true}
]
```

A real start requires `--yes` and a passed recovery check. The timer is armed
before the first output change, with an absolute receipt deadline and a monotonic
watchdog window of at most 15 seconds. Start returns `outcome: preview` only after
reported geometry matches. The calling process can exit. A later CLI process or
the GUI can adopt the same token. The preview countdown uses the original deadline.

Keep requires the person's confirmation that the preview is visible and usable.
An agent must not infer that from a successful geometry read. Keep's `--yes`
acknowledges that confirmation and persistence to the files listed in the layout
dry run under `filesOnKeep`. The
watchdog checks reported hardware identity, session/version, geometry and original
file fingerprints before saving. It performs persistence itself, then verifies
file bytes and reported geometry before recording `kept`. Another caller cannot
reuse a reverted or expired token to keep a different layout.

## Where Keep saves a layout

On **Omarchy 4.6**, use **Displays → Arrangement** for mode, position, scale and
rotation. Scale changes join the preview so the timer can restore the whole
layout. Control matches each active output to Omarchy's physical identity
in `$XDG_STATE_HOME/omarchy/monitors/workspaces` (default state root
`~/.local/state`). It checks the reported description and respects Omarchy's
numbered suffixes for identical monitors. Keep replaces the active monitors'
rows in the adjacent `settings` file in one atomic write. Disconnected and inactive rows
stay in place. Control then requests a GTK scale refresh for new applications.
An ordinary layout change leaves `monitors.lua`, `hyprland.lua` and the Control module untouched.

Check `display status` for `physicalLayout` and `layoutConflict`. An ambiguous
identity, modified Control module, existing Control monitor rules, custom panel
persistence or unrecognized state pauses saving. A changed
workspace assignment, panel file or Hyprland configuration during preview
prevents Keep from replacing the newer settings.

On laptops with an active external monitor, **Mirror or extend** opens Omarchy's
display panel. Use **Laptop display on or off** for the separate laptop toggle.
These are Omarchy workflows outside the timed preview. Mirrored layouts pause
arrangement until extended. A disabled laptop panel can remain off while the
other displays are arranged. Omarchy's 4.6.1 monitor file has no field for
enablement, mirroring or variable refresh. Control rejects changes to those
fields in a physical layout and checks reported mirroring and variable refresh
during preview and recovery. Use **Screen brightness** for the selected display
where the backlight or DDC/CI helper is available.

On **Omarchy 4.5**, Keep continues to save the layout in Control's Hyprland
module and can install its marked import. The 4.6 panel state is unused.

## Migrating an existing Control layout

On 4.6, open **Displays → Arrangement** or inspect `display status`. When
`migrationAvailable` is true, the ordinary editor remains locked until migration.
Every legacy rule must match an active, extended display's connector, mode,
position, scale and rotation. Reconnect any missing displays first. Custom
modules, unresolved identities, conflicting rules, unsupported fields and
missing or out-of-order imports block migration. Control never executes Lua
to examine the old configuration.

1. Review `display migrate --dry-run`. It lists the current layout, both
   destinations in `filesOnKeep` and whether the recovery check has passed in
   `migrationReady`. If necessary, run the recovery check above.
2. Select **Preview migration** or use `display migrate --yes`. This previews
   only the current layout. Restore or timeout leaves both settings files alone.
3. Confirm the layout is usable and the old connector rules should be replaced.
   Choose **Keep** or use `display preview keep <token> --yes`. The watchdog
   captures both files, writes the physical monitor settings first and then
   removes only the monitor rules in `omarchy-control.lua`. Other choices,
   bindings, window rules and the module import remain in place.

The receipt records `migrateLayout`, `filesOnKeep` and the transaction. Before
images of existing files are kept as `<token>.before-module` and
`<token>.before-settings` alongside the receipt until pruning. The watchdog
can recover interrupted writes. A committed migration has no automatic undo.

## Recovery

Receipts live in the private `display-previews` directory below Control's state
root. Runtime plans, control files and results live under
`$XDG_RUNTIME_DIR/omarchy-control`. Tokens bind the Hyprland instance signature,
reported identity, original layout, requested layout, deadline and configuration
fingerprints. A shared change lock excludes competing writers; unresolved previews
also exclude coordinated changes and profile restore leases. Unrelated read-only
discovery remains available. Terminal receipts/results are retained, with 100
historical terminal records and a 256-receipt enumeration limit.

Timeout or explicit revert restores original-identity outputs that remain present,
then verifies reported geometry and an enabled output. If Keep began writing,
private before-file captures and pre-recorded after hashes allow guarded recovery
of interrupted persistence too. Later edits are preserved. Capture accepts regular,
owned, singly linked persistence files of at most 256 KiB each. An unavailable read,
changed output, failed write or inability to restore safely yields `restore_failed`
and retains the plan for retry/review. A fallback enabled output is never called a
verified restoration of the original arrangement. A different session cannot keep
or revert an old token. Historical receipts describe recorded outcomes, not current
physical appearance or a guarantee that files have remained unchanged.

`tools/display-preview-check.py` runs the production CLI and real detached
watchdog against a stateful fixture compositor in an explicitly enabled Docker
lab. Qt tests also cover caller exit, GUI adoption, expiry, partial persistence
recovery, ignored writes, hand edits and legacy watchdog behavior. These checks
exercise protocol and filesystem behavior. Real Hyprland, driver recovery,
hot-plugging and physical usability remain separate release evidence.
