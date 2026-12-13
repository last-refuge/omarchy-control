#!/usr/bin/env python3
"""Applies the 4.5->4.6 stale-source rename map (plan §1.9) to workflows.json.

Menu ids (dotted, not "omarchy ...") are renamed or dropped per the mapping table.
Command sources (starting "omarchy ") that still resolve are kept untouched, since
only the menu ids are stale. Deduplicates the resulting sources list.
"""
import json, os, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PATH = ROOT + "/src/data/workflows.json"

# menu id -> 4.6 replacement (None = drop, no replacement)
MAP = {
    "about": "system.about",
    "appearance.unlock": None,
    "setup.config.git": "setup.git",
    "setup.direct-boot": None,
    "setup.monitors": None,
    "setup.keybindings": "setup.keyboard.keybindings",
    "setup.typing.input": "setup.keyboard.input-methods",
    "setup.typing.keyboard": "setup.keyboard.inputs",
    "setup.reset": "remove.factory-reset",
    "update.config.plymouth": None,
    "update.password.drive": "update.password",
    "update.password.user": "update.password",
    "update.timezone": "setup.region.timezone",
    "learn.arch": None,
    "learn.bash": None,
    "learn.neovim": None,
    "learn.tmux-keybindings": None,
    "install.service.chromium-account": None,
    "install.service.spotify": None,
    # install.ai.* -> desktop/cli split
    "install.ai.amp": "install.ai.desktop.amp",
    "install.ai.chatgpt": "install.ai.desktop.chatgpt",
    "install.ai.claude": "install.ai.desktop.claude",
    "install.ai.grok-bot": "install.ai.desktop.grok-bot",
    "install.ai.hermes": "install.ai.desktop.hermes",
    "install.ai.lm-studio": "install.ai.desktop.lm-studio",
    "install.ai.ollama": "install.ai.cli.ollama",
    "install.ai.openclaw": "install.ai.desktop.openclaw",
    "install.ai.perplexity": "install.ai.desktop.perplexity",
    "install.ai.t3-code": "install.ai.desktop.t3-code",
    # remove.ai.* -> desktop/cli split
    "remove.ai.amp": "remove.ai.desktop.amp",
    "remove.ai.chatgpt": "remove.ai.desktop.chatgpt",
    "remove.ai.claude": "remove.ai.desktop.claude",
    "remove.ai.grok-bot": "remove.ai.desktop.grok-bot",
    "remove.ai.hermes": "remove.ai.desktop.hermes",
    "remove.ai.lm-studio": "remove.ai.desktop.lm-studio",
    "remove.ai.ollama": "remove.ai.cli.ollama",
    "remove.ai.openclaw": "remove.ai.desktop.openclaw",
    "remove.ai.perplexity": "remove.ai.desktop.perplexity",
    "remove.ai.t3-code": "remove.ai.desktop.t3-code",
}

# wildcard: setup.default.agent.* -> drop the menu row (omarchy default agent still exists)
# install.service.* -> keep (still exists with new set)
def transform(src):
    if src in MAP:
        return MAP[src]
    # wildcard: setup.default.agent.<tool> -> drop menu row, keep omarchy default agent command
    if src.startswith("setup.default.agent."):
        return None
    return src  # command sources (omarchy ...) and untouched menu ids kept as-is

data = json.load(open(PATH))
changed = 0
for w in data:
    srcs = w.get("sources", [])
    new = []
    seen = set()
    for s in srcs:
        r = transform(s)
        if r is None:
            continue
        if r not in seen:
            seen.add(r)
            new.append(r)
    if new != srcs:
        changed += 1
        w["sources"] = new

json.dump(data, open(PATH, "w"), indent=1, sort_keys=False)
open(PATH, "a").write("\n")
print(f"rewrote {changed} of {len(data)} workflows")