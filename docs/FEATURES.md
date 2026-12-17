# Omarchy 4.6 device, agent and hardware checks

**Apps & defaults → Agents and models**, **Sound & devices → Device controls** and
**Advanced → Rollcall** appear when their helpers are installed. Use Refresh or
Run checks to query them. Opening a page does not start camera capture, discover
network peers, download models or inspect subscription identities.

The unversioned `features` command shares the window's provider. Inspect a
section first, then pass a listed key and a value within the reported bounds.
For a list of options, the number is its zero-based position.

```sh
omarchy-control features models --json
omarchy-control features accounts --json
omarchy-control features accounts set codex 90 --dry-run --json
omarchy-control features camera --json
omarchy-control features camera set gamma 1.25 --dry-run --json
omarchy-control features mv7plus --json
omarchy-control features mv7plus set gain_db 12.5 --dry-run --json
omarchy-control features rollcall --json
```

Remove `--dry-run` to apply after reviewing the plan. Add `--yes` when
`data.requiresConfirmation` is true. A plan can be refused if a helper has
changed or configuration files are unsafe. A successful plan does not guarantee
that the device will still be available at apply time.

- **Models** reports installed models, hardware fit, unit state, the recommended
  recipe and catalog alternatives. The agent command list checks executable
  availability on PATH, excluding account dispatchers. It cannot confirm that
  a runtime is healthy or signed in. Paired rows are cached and can be stale.
  Only IDs in `data.selectable` can be used with `features models set default <id>`.
  The recipe must be a text model. A paired ID takes the form `host/recipe`.
  This operation selects the local agent and model without a download or launch.
  Omarchy also calls the launcher, account dispatcher and shared instructions
  helpers. The local branch skips dispatch and may create the shared instructions
  file or a launcher. Verification covers the two default preferences. Use
  Omarchy's Agents panel for installation, updates, removal, sharing and pairing.
  Refreshing runs the stock model listing, which updates its own cache.
- **Accounts** shows alert thresholds for Claude, Codex and Grok, from 50 to
  100 percent. Omarchy clears the corresponding usage alert when changing its
  threshold. You still choose whether to switch accounts. Control discards
  account metadata and does not copy the registry into journal backups.
- **Camera** reads the tuned camera's configuration. Saving brightness, gamma,
  contrast, saturation, warmth or tint may restart the relay. Readback covers
  saved settings. Check the image in a camera app.
- **MV7+** reads the connected microphone's hardware settings. Missing responses
  are omitted and marked partial. Gain, limiter and compressor require manual
  level. Turn on reverb to adjust its type, intensity and monitoring.
  `features mv7plus set preset neutral` and `features mv7plus set preset factory`
  both unmute the microphone. Review the effect before confirming.
- **Rollcall** is read-only and runs all ten stock checks. Success means a valid
  report was returned. Look at `data.failed`, `data.skipped` and each check's
  result to determine hardware health. The report is not automatically exported.

With `--json`, errors include `error.code` and `error.message`, with exit code 1.
Inspect `data.partial` on reads. A committed write returns `verified: true`
after fresh readback. These operations have no automatic undo. A partial write
may already have changed state. Inspect the section again before retrying.
