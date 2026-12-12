#!/usr/bin/env python3
"""Generate docs/inventory-2026-12-09.json from live 4.6 data.

Reads omarchy commands, menu metadata, and package versions to produce a
read-only planning baseline with the same schema as inventory-2026-11-05.json.
"""
import json
import os
import re
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).parent.parent
DOCS = ROOT / "docs"

# Omarchy stock packages (include in inventory)
OMARCHY_PACKAGES = {
    "omarchy", "omarchy-settings", "omarchy-nvim", "omarchy-boot",
    "omarchy-boot-secure", "omarchy-speedtest", "omarchy-screensaver",
    "omarchy-power-profiles-daemon", "quickshell", "hyprland",
}

# Third-party packages to exclude
EXCLUDED_PACKAGES = {"omarchy-control", "omarchy-local-ai", "omarchy-task-manager"}


def run(cmd, *args):
    """Run command and return stdout, or empty string on failure."""
    try:
        result = subprocess.run(
            [cmd] + list(args),
            capture_output=True,
            text=True,
            check=False,
            timeout=30,
        )
        return result.stdout.strip() if result.returncode == 0 else ""
    except (subprocess.TimeoutExpired, FileNotFoundError):
        return ""


def parse_version_output(output):
    """Parse 'package version' lines into dict."""
    versions = {}
    for line in output.strip().split("\n"):
        if line and " " in line:
            pkg, ver = line.split(" ", 1)
            versions[pkg] = ver
    return versions


def load_menu_entries():
    """Parse omarchy-menu.jsonc and extract entries."""
    menu_paths = [
        Path("/usr/share/omarchy/default/omarchy/omarchy-menu.jsonc"),
        Path.home() / ".config/omarchy/extensions/omarchy-menu.jsonc",
    ]

    for path in menu_paths:
        if not path.exists():
            continue

        content = path.read_text()
        # Strip JSONC comments (handle both // and /* */)
        lines = []
        in_block_comment = False
        for line in content.split("\n"):
            stripped = line.strip()
            if in_block_comment:
                if "*/" in stripped:
                    in_block_comment = False
                    stripped = stripped.split("*/", 1)[1] if "*/" in stripped else ""
                else:
                    continue
            elif stripped.startswith("/*"):
                if "*/" in stripped[2:]:
                    stripped = stripped.split("*/", 1)[1]
                else:
                    in_block_comment = True
                    continue
            # Remove single-line comments (but not // inside strings)
            result = []
            in_string = False
            i = 0
            while i < len(stripped):
                if stripped[i] == '"' and (i == 0 or stripped[i-1] != '\\'):
                    in_string = not in_string
                elif not in_string and stripped[i:i+2] == "//":
                    break
                result.append(stripped[i])
                i += 1
            line = "".join(result).rstrip()
            if line:
                lines.append(line)

        cleaned = "\n".join(lines)

        # Remove trailing commas before } or ]
        cleaned = re.sub(r",(\s*[}\]])", r"\1", cleaned)

        try:
            data = json.loads(cleaned)
        except json.JSONDecodeError as e:
            print(f"Warning: failed to parse {path}: {e}", file=sys.stderr)
            continue

        # 4.6 format: nested object with dotted keys; 4.5 format: flat menu array
        entries = []
        if "menu" in data and isinstance(data["menu"], list):
            # 4.5 format
            for item in data.get("menu", []):
                if isinstance(item, dict) and "id" in item:
                    entry = {"id": item["id"], "source_line": item.get("source_line")}
                    for key in ["icon", "label", "aliases", "provider", "action", "when"]:
                        if key in item:
                            entry[key] = item[key]
                    entries.append(entry)
        else:
            # 4.6 format: flatten nested dict
            def flatten(d, prefix=""):
                result = []
                for k, v in d.items():
                    full_key = f"{prefix}.{k}" if prefix else k
                    if isinstance(v, dict) and not any(x in v for x in ['id', 'label', 'icon', 'action', 'provider']):
                        result.extend(flatten(v, full_key))
                    else:
                        result.append((full_key, v))
                return result

            for key, val in flatten(data):
                if isinstance(val, dict):
                    entry = {"id": key, "source_line": None}
                    for k, v in val.items():
                        entry[k] = v
                    entries.append(entry)
            return entries

        return entries

    return []


def count_plugin_manifests():
    """Count packaged and user plugin manifests."""
    packaged = 0
    user = 0

    # Packaged plugins in shell/plugins
    plugin_dir = Path("/usr/share/omarchy/shell/plugins")
    if plugin_dir.exists():
        packaged = len(list(plugin_dir.glob("**/manifest.json")))

    # User plugins
    user_dir = Path.home() / ".config/omarchy/plugins"
    if user_dir.exists():
        user = len(list(user_dir.glob("*/plugin.json")))

    return packaged, user


def count_locale_definitions():
    """Count locale definition files."""
    locale_paths = [
        Path("/usr/share/omarchy/default/locale"),
        Path.home() / ".config/omarchy/locale",
    ]

    count = 0
    for locale_dir in locale_paths:
        if locale_dir.exists():
            count += len(list(locale_dir.glob("*.json")))
            count += len(list(locale_dir.glob("*.jsonc")))
    return count


def main():
    # Get versions
    pacman_out = run("pacman", "-Q", *OMARCHY_PACKAGES)
    versions = parse_version_output(pacman_out)

    # Get commands
    commands_json = run("omarchy", "commands", "--json")
    commands_all_json = run("omarchy", "commands", "--json", "--all")

    try:
        commands_data = json.loads(commands_json)
        commands_all_data = json.loads(commands_all_json)
    except json.JSONDecodeError:
        print("Error: could not parse omarchy commands output", file=sys.stderr)
        sys.exit(1)

    public_commands = commands_data["commands"]
    all_commands = commands_all_data["commands"]

    # Count groups
    public_groups = len({cmd["group"] for cmd in public_commands})
    all_groups = len({cmd["group"] for cmd in all_commands})
    group_counts = {}
    for cmd in all_commands:
        group = cmd["group"]
        group_counts[group] = group_counts.get(group, 0) + 1

    # Get menu entries
    menu_entries = load_menu_entries()

    # Count plugins and locales
    packaged_plugins, user_plugins = count_plugin_manifests()
    locale_count = count_locale_definitions()

    # Build inventory
    inventory = {
        "schema_version": 1,
        "captured_at": datetime.now(timezone.utc).isoformat(),
        "purpose": "Read-only planning baseline. Catalog entries are evidence, not approved executable actions, settings counts, or implemented features.",
        "collection_commands": [
            "omarchy version",
            "omarchy commands --json",
            "omarchy commands --json --all",
            "pacman -Q <selected-package>",
            "Read packaged menu/config/plugin metadata; check selected tools on PATH",
        ],
        "privacy": "No personal configuration contents, credentials, device identifiers, connection names, or account data are included. User plugin presence is recorded as a count only.",
        "versions": versions,
        "counts": {
            "public_commands": len(public_commands),
            "public_command_groups": public_groups,
            "all_commands": len(all_commands),
            "hidden_commands": len(all_commands) - len(public_commands),
            "all_command_groups": all_groups,
            "static_menu_entries": len(menu_entries),
            "packaged_plugin_manifests": packaged_plugins,
            "user_plugin_manifests": user_plugins,
            "locale_definitions": locale_count,
        },
        "command_group_counts": group_counts,
        "commands": all_commands,
        "menu_entries": menu_entries,
    }

    # Write inventory
    output_path = DOCS / "inventory-2026-12-09.json"
    output_path.write_text(json.dumps(inventory, indent=2, ensure_ascii=False) + "\n")

    print(f"Wrote {output_path}")
    print(f"  {len(public_commands)} public commands ({public_groups} groups)")
    print(f"  {len(all_commands)} all commands ({all_groups} groups)")
    print(f"  {len(menu_entries)} menu entries")
    print(f"  {packaged_plugins} packaged + {user_plugins} user plugin manifests")
    print(f"  {locale_count} locale definitions")


if __name__ == "__main__":
    main()