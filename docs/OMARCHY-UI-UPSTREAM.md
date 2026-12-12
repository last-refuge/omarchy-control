# Omarchy UI integration

Control uses the [Omarchy UI Qt Quick kit](https://github.com/omacom/omarchy-ui) for the application, tests and screenshot tool. All three include `omarchy-control-sources.pri` and use Qt Quick Controls with the Basic style. The Git submodule at `third_party/omarchy-ui` pins [9d853ab](https://github.com/omacom/omarchy-ui/tree/9d853abd78c1f34fb9fa6de6b03cc3ca550266cf). The application embeds the kit and ships its MIT notice.

## Where changes belong

- The kit follows the active palette, font, shell overrides, reduced motion and Hyprland rounding. [AppTheme.qml](../src/AppTheme.qml) adapts those values to Control. [ThemePreviewSource](../src/theme.h) supplies wallpaper tracking, inactive theme thumbnails and contrast helpers.
- Use `Omarchy.Theme` for design tokens and `Omarchy.Ui` for components. Keep native Qt input where Control needs model roles, keyboard navigation, icon delegates, signed sliders or switches that can display an unknown value. Only show a changed setting once the backend confirms it.
- Control owns dialog focus, cancellation, scrollable lists and navigation. It uses wrapping subtitles and timed banners for feedback. Check keyboard focus, right-to-left layouts and narrow windows when changing these components.
- The kit reads process-wide theme paths. Set a synthetic home and runtime directory before loading QML in tests. Configurable live roots and asynchronous compositor reads remain separate upstream topics.

## Updating the kit

1. Start with the [source checkout](../README.md#development). Use `git submodule update --init` for a normal build. To evaluate a newer revision, run `git submodule update --remote third_party/omarchy-ui` and review `git diff --submodule=log`.
2. Build and run `bin/test`, `tools/package-check.sh`, `python3 -I tools/i18n-report.py` and `python3 -I tools/cli-coverage.py --json`. Review the actual pages with light and dark palettes, sharp and rounded corners, and both wide and narrow windows.
3. Record the gitlink and update the [package recipe](../packaging/omarchy-pkgs/README.md) with the matching revision and verified archive checksum. CI and release builds check out the submodule automatically.

To regenerate the README images from the repository root on Arch Linux, use a fresh temporary desktop.

```sh
mkdir -p build/screens
(cd build/screens && qmake6 ../../tools/screens/screens.pro && make -j"$(nproc)")
fixture=$(mktemp -d)
tools/make-sandbox.sh "$fixture/desktop"
build/screens/screens "$fixture/desktop" docs/screens overview appearance sound displays about
```

## Merged upstream fixes

All eight changes below landed in Omarchy UI on November 26, 2026. The [original investigation](https://github.com/last-refuge/omarchy-control/blob/2dbf57819d291bb3dfe08285c013245319ed8eba/docs/OMARCHY-UI-UPSTREAM.md) preserves the reproduction steps and separate API proposals.

| Order | Fix | Regression check | Upstream PR |
| --- | --- | --- | --- |
| 1 | Resolve partial themes from defaults | A live full-to-partial switch publishes and settles on the same palette as a cold load. Cover both motion settings. | [#1](https://github.com/omacom/omarchy-ui/pull/1) |
| 2 | Select the clicked row in both dropdowns | A stationary click selects its row. Enter still selects the keyboard's highlighted row. | [#2](https://github.com/omacom/omarchy-ui/pull/2) |
| 3 | Preserve caller-owned values in both dropdowns | A selection request keeps the caller's binding and displays the confirmed value. Existing callers still get automatic selection. | [#3](https://github.com/omacom/omarchy-ui/pull/3) |
| 4 | Watch the first theme being created | Populate the directories of an initially empty home in stages. The running app picks up the first palette and override. | [#4](https://github.com/omacom/omarchy-ui/pull/4) |
| 5 | Refresh options after a Hyprland reconnect | A later event-socket connection refreshes rounding even if Hyprland sends no configuration event. | [#5](https://github.com/omacom/omarchy-ui/pull/5) |
| 6 | Give body-only toasts an accessible name and layout | A body-only toast exposes its message to assistive technology and takes one text row. Titled toasts retain their layout. | [#6](https://github.com/omacom/omarchy-ui/pull/6) |
| 7 | Mirror Heading actions in RTL | Trailing actions sit on the right in LTR and on the left in RTL. Both layouts give the labels their remaining space. | [#7](https://github.com/omacom/omarchy-ui/pull/7) |
| 8 | Ship the MIT notice in the Arch package | Inspect the built package for `usr/share/licenses/omarchy-ui/LICENSE`. | [#8](https://github.com/omacom/omarchy-ui/pull/8) |
