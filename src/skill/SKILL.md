---
name: prodhub
description: >
  Use prodhub headless commands to inspect or update the user's Productivity Hub
  data (notes, daily routine, todo.txt tasks, checklists, timers, and background
  reminders) without launching a GUI window.
---

# `prodhub` Agent CLI

All headless commands exit `0` on success and `1` (or `2` for usage errors) with diagnostics on stderr. Pass `--data-dir <path>` to target a specific data root (defaults to the configured Settings path or `~/.productivity-suite`).

## Inspect State

```sh
prodhub check --json
```

Returns JSON with `ok`, `data_dir`, `notes`, `quick_notes`, `routine` (`todo`, `done`, `skipped`, `percent`), `tasks` (`pending`, `today`, `overdue`, `completed`), `checklists`, `presets`, `reminders`, `autosync`, and `git_remote`.

## Manage Native `todo.txt` Tasks

```sh
prodhub tasks list [--json] [filter_terms...]
prodhub tasks add "Prepare release notes +prodhub due:tomorrow" [--json]
prodhub tasks pri 3 A [--json]
prodhub tasks depri 3 [--json]
prodhub tasks done 3 [--json]
prodhub tasks del 3 [--json]
prodhub tasks archive [--json]
```

## Quick Notes, Routine, Reminders & Sync

```sh
prodhub --quicknote "Remember to review PR #42"
prodhub --routine --status
prodhub --reminder --add 15m "Check build status"
prodhub --reminder --list
prodhub --reminder --kill 1
prodhub --sync
prodhub --autosync
prodhub --notify --run
```
