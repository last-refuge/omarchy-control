# Upgrading to Omarchy UI

Omarchy UI ships inside the same `omarchy-control` package. Upgrade in place to keep your preferences. Leave your existing menu integration, history, and My Omarchy profiles where they are. You don't need to restore a profile or install a separate UI package.

## Choose your upgrade method

Open **About** and look under **Updates**. If you see **Check for updates**, follow the GitHub steps. If you see **Update Omarchy**, use the package repository steps. If you run Control from a Git checkout, follow the source instructions.

[Version 0.7.0](https://github.com/last-refuge/omarchy-control/releases/tag/v0.7.0) is the first release with Omarchy UI. If you use 0.6.0, you can upgrade directly. Package repositories may offer the new version later than GitHub.

### GitHub release or curl installer

1. Check the [latest release](https://github.com/last-refuge/omarchy-control/releases/latest) for the new interface and a package for your architecture.
2. In **About**, choose **Check for updates**, then **Install update**.
3. Review the package in the terminal. Enter your password if `sudo` asks and confirm the installation.
4. Return to Control and choose **Restart now**. Open **About** to confirm the installed version.

For the terminal route, check availability with `omarchy-control update`. When a new version is available, run `omarchy-control update install`. After installation, quit Control with **Ctrl+Q**, then run `omarchy-control open`.

### Package repository

If **About** names a package repository, use **Update Omarchy** or your usual system update. The repository may publish later than GitHub. The GitHub updater declines to replace a repository-managed copy. Once the system update finishes, quit Control with **Ctrl+Q** and reopen it.

### Existing source checkout

Save any local work first. From the repository root, switch to `main`, pull the changes, and fetch the exact UI kit revision used by Control.

```sh
git switch main
git pull --ff-only
git submodule update --init third_party/omarchy-ui
bin/build
```

Quit any running copy with **Ctrl+Q** before launching `build/omarchy-control open`. Otherwise the existing process can handle the launch request and show the old window. If you maintain your own installed package from source, use `bin/install` to build and install it.

For a first checkout, follow the [build instructions](../README.md#development). You can try the local binary without replacing your installed package.

## Troubleshooting

- **The old window still appears.** Closing the window can leave Control in the tray. Use **Quit** in the tray menu or **Ctrl+Q**, then reopen the updated copy. For a packaged install, compare `omarchy-control --version` with **About**. A development build can share a version number with a release.
- **The build reports that Omarchy UI is missing.** Run `git submodule update --init third_party/omarchy-ui` in the checkout. GitHub source archives omit the kit, so use a recursive clone if you downloaded a source ZIP.
- **The update fails verification.** Leave the existing installation in place. Retry **Check for updates** and **Install update**. If verification still fails, report the version and error on the [issue tracker](https://github.com/last-refuge/omarchy-control/issues).
