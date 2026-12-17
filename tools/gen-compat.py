#!/usr/bin/env python3
"""Records which Omarchy command each typed setting's write was reviewed against.

Run tools/gen-compat.py --sources build/omarchy-audit after unpacking official
omarchy-{4.5.0,4.6.0,4.6.1}/bin trees there. Preserve original LF bytes.
Use --check to compare without writing. Never pin all installed files blindly.
"""
import argparse, hashlib, json, os
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--sources", type=Path, required=True)
parser.add_argument("--check", action="store_true")
args = parser.parse_args()


def digest(version, binary):
    path = args.sources / ("omarchy-" + version) / "bin" / binary
    return hashlib.sha256(path.read_bytes()).hexdigest()

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
inventory = json.loads(Path(ROOT, "docs/inventory-2026-11-05.json").read_text(encoding="utf-8"))
routes = sorted(((c["route"], c["binary"]) for c in inventory["commands"]), key=lambda r: -len(r[0]))
settings = json.loads(Path(ROOT, "src/data/settings.json").read_text(encoding="utf-8"))

out = {"omarchy": "4.5.0-3", "hyprland": "0.56", "reviewedHyprland": ["0.57.2"], "settings": {}, "commands": {}}
for entry in settings:
    write = entry.get("write") or {}
    if write.get("kind") != "cmd":
        continue
    text = " ".join(part for part in write["argv"] if "{" not in part)
    binary = next((b for route, b in routes if (text + " ").startswith(route + " ")), None)
    if not binary:
        continue
    out["settings"][entry["id"]] = binary
    out["commands"][binary] = digest("4.5.0", binary)
# Settings resting on how several commands behave together, not on one setter. The icon
# pack relies on what omarchy-theme-set-gnome writes, on omarchy-theme-set running hooks
# after that, and on omarchy-hook running the owned hook.
for setting, binaries in {"appearance.icons": ["omarchy-hook", "omarchy-theme-set", "omarchy-theme-set-gnome"]}.items():
    out["settings"][setting] = binaries
    for binary in binaries:
        out["commands"][binary] = digest("4.5.0", binary)
# Non-setting adapters include profile restores, device helpers and private debug
# collection. Profile themes are installed from Git the way
# omarchy-theme-install does, into the same folder under the same name; the bar's layout
# written the way omarchy-bar commits shell.json; and plugins switched with Omarchy's own
# commands (docs/MY-OMARCHY.md).
out["adapters"] = {}
for adapter, binaries in {"profile.themes": ["omarchy-theme-install"],
                          "profile.bar": ["omarchy-bar", "omarchy-shell-config"],
                          "profile.plugins": ["omarchy-plugin-disable", "omarchy-plugin-enable", "omarchy-plugin-list"],
                          "audio.input.default": ["omarchy-audio-input-set-default"],
                          "audio.output.default": ["omarchy-audio-output-set-default"],
                          "audio.output.routing": ["omarchy-audio-output-sink"],
                          "bluetooth.power": ["omarchy-bluetooth-power"],
                          "diagnostics.export": ["omarchy-debug"],
                          "plugins.enabled": ["omarchy-plugin-enable", "omarchy-plugin-disable", "omarchy-plugin-list", "omarchy-shell"],
                          "plugins.clone": ["omarchy-plugin-clone", "omarchy-plugin-catalog", "omarchy-plugin-enable", "omarchy-plugin-list", "omarchy-shell"],
                          "plugins.remove": ["omarchy-plugin-remove", "omarchy-plugin-list", "omarchy-shell"],
                          "plugins.recover": ["omarchy-shell"],
                          "widgets.move": ["omarchy-bar", "omarchy-shell"],
                          "widgets.option": ["omarchy-bar", "omarchy-shell"],
                          "preferences.crash-mutes": ["omarchy-crash-mute", "omarchy-toggle", "omarchy-toggle-enabled"],
                          "dock.pin": ["omarchy-dock", "omarchy-shell-config"],
                          "bluetooth.device": ["omarchy-bluetooth-device", "omarchy-bluetooth-power"]}.items():
    out["adapters"][adapter] = binaries
    for binary in binaries:
        out["commands"][binary] = digest("4.5.0", binary)

# Browser/editor are pinned for readback only on 4.6. SettingsEngine performs
# the narrow writes without invoking their installation or MIME setup paths.
# Direct monitor-scaling stays blocked in favor of the physical preview.
modern = {"appearance.omarchy_icons": "icons-set", "system.formats": "region-formats",
          "power.charge_limit": "battery-limit"}
for setting, name in modern.items():
    out["settings"][setting] = "omarchy-" + name
features = {"camera", "camera-tuning", "audio-mv7plus", "agent-account-threshold",
            "agent-account-state", "default-agent", "agent-launcher",
            "agent-account-dispatch", "agent-instructions", "refresh-dock"}
reviewed = set("""
audio-output-sink bar bluetooth-power brightness-display debug default-browser default-editor default-terminal
display-text-size dns dock font-set hyprland-corners hyprland-window-transparency
hyprland-workspace-layout-default language plugin-remove shell shell-config
theme-bg-set theme-set theme-set-gnome toggle-animations toggle-nightlight
toggle-touchpad toggle-touchscreen weather-location
""".split())

# These dependencies apply only to the corresponding 4.6 entry point. In
# particular, do not require a 4.5 machine to have any new delegated commands.
delegates = {
    "bar": ["shell-config"],
    "dock": ["shell-config"],
    "debug": ["battery-status"],
    "default-browser": ["cmd-default-browser"],
    "icons-set": ["theme-set-icons", "icons-list", "icons-current"],
    "region-formats": ["locale-session"],
    "camera": ["camera-tuning"],
    "agent-account-threshold": ["agent-account-state"],
    "default-agent": ["agent-launcher", "agent-account-dispatch", "agent-instructions"],
    "refresh-dock": ["dock", "shell-config"],
    "language": ["locale-session", "font-set"],
    "theme-bg-set": ["theme-bg-boot-intro", "shell"],
    "theme-set": ["theme-set-icons", "theme-set-gnome", "shell"],
    "toggle-animations": ["hyprland-animations-off"],
    "toggle-nightlight": ["runs-hyprsunset"],
    "toggle-touchpad": ["device-touchpad", "toggle-input-device"],
    "toggle-touchscreen": ["device-touchscreen", "toggle-input-device"],
}
out["delegates46"] = {"omarchy-" + key: ["omarchy-" + name for name in names]
                      for key, names in delegates.items()}
out["reviewed46"] = {}
for name in sorted(reviewed.union(features, modern.values(), *delegates.values())):
    binary = "omarchy-" + name
    out["reviewed46"][binary] = sorted({digest(v, binary) for v in ("4.6.0", "4.6.1")})

destination = Path(ROOT, "src/data/compat.json")
content = json.dumps(out, indent=1, sort_keys=True) + "\n"
if args.check:
    if destination.read_text(encoding="utf-8") != content:
        parser.error("compat.json does not match the reviewed sources and catalog")
else:
    destination.write_bytes(content.encode("utf-8"))
print(f"{len(out['settings'])} settings, {len(out['commands'])} baseline commands, {len(reviewed)} reviewed changes")
