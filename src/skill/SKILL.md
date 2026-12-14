---
name: productivity-hub
description: >
  Use productivity-hub headless commands to inspect or update the user's Productivity Hub
  data (notes, daily routine, todo.txt tasks, checklists, timers, and background
  reminders) without launching a GUI window.
---

# `productivity-hub` Agent CLI

All headless commands exit `0` on success and non-zero (`1` for command/tasks errors, `2` for top-level unknown options) with diagnostics on stderr (or stdout with `--json`). Pass `--data-dir <path>` to target a specific data root (defaults to the configured Settings path or `~/.productivity-suite`).

## Inspect State

```sh
productivity-hub check --json
```

Returns JSON with `ok`, `data_dir`, `notes`, `quick_notes`, `routine` (`todo`, `done`, `skipped`, `percent`), `tasks` (`pending`, `today`, `overdue`, `completed`, `active_checklists`), `presets`, `reminders`, `autosync`, `master_cron`, and `git_remote`.

## Manage Native `todo.txt` Tasks

```sh
productivity-hub tasks list [--json] [filter_terms...]
productivity-hub tasks add "Prepare release notes +productivity-hub due:tomorrow" [--json]
productivity-hub tasks pri 3 A [--json]
productivity-hub tasks depri 3 [--json]
productivity-hub tasks done 3 [--json]
productivity-hub tasks del 3 [--json]
productivity-hub tasks archive [--json]
```

## Quick Notes, Routine, Reminders & Sync

```sh
productivity-hub --quicknote "Remember to review PR #42"
productivity-hub --routine --status
productivity-hub --reminder --add 15m "Check build status"
productivity-hub --reminder --list
productivity-hub --reminder --kill 1
productivity-hub --sync
productivity-hub --autosync
productivity-hub --notify --run
```
