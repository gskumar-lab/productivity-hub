# Productivity Hub (`productivity-hub`)

![Productivity Hub](screenshot.png)

A unified, keyboard-driven Qt 6 Quick desktop app for notes, quick notes, daily routines & streaks, native `todo.txt` tasks, checklists, timers/Pomodoro, background reminders, and Git cloud sync.

Built following the Omarchy design system (`~/Work/theming`) with live theme/accent synchronization, Hyprland corner rounding, live language/locale/RTL switching, and cross-distribution packaging for Arch, Debian/Ubuntu/Mint, Fedora/RHEL, openSUSE, and source installs.

See [PLAN.md](PLAN.md) for the full architecture and feature-parity plan.

---

## Features

- **Notes & Quick Notes:** Nested Markdown vault with monospace Markdown editor, live rendered preview/split view, line-numbered full-text search (covering both vault notes and `quick-notes.txt`), inline `#tag` frequency browser, unsaved-changes protection, optional `$EDITOR` integration, and timestamped `quick-notes.txt` capture with Wayland/X11 clipboard copy.
- **Daily Routine & Streaks:** Midnight/startup rollover into `history.log`, `@Daily` / `@Weekday` / `@Weekend` / `@Mon..@Sun` scheduling, duplicate-safe completion/skip/undo, task-picker Pomodoro, top-3 analytics, consecutive-day streaks, and 30-day history drilldown.
- **Native Tasks (`todo.txt`) & Checklists:** Self-contained C++ `todo.txt` engine (zero `tuxedo` dependency) with `(A–F)` priority dropdown, integrated calendar due-date picker, `+projects`, `@contexts`, natural-language `due:` dates, `t:` threshold dates, `rec:` recurrence, `done.txt` archiving, `inbox.txt` merge, templates, active `[ ]`/`[x]` checklists, and unchecked-item export.
- **Timers, Stopwatch & Pomodoro:** Concurrent countdowns (`10m`, `1h30m`, `45s`, bare minutes), stopwatch with laps, classic/custom Pomodoro cycles, saved presets (`presets.txt`), completion audio & critical alerts, and `/tmp/qtimer.status` + `state/timer.status` updates.
- **Background Quick Reminders:** Detached worker processes that survive closing the window, write `.job` files, and fire critical notifications with `Snooze 10m` and `Dismiss` actions.
- **User-Configurable Data Folder, Background Git Sync & System Tray:** Change the data directory live in **Settings** (via `xdg-desktop-portal` folder chooser or path field; defaults to `~/.productivity-suite`), configure autosync on startup/close (detached background sync on exit so the window closes instantly) and periodic intervals (`1 min`–`2 hours`), toggle **Minimize to Tray on Close**, inspect `hub.log` / `sync.log`, and sync with Git remotes.

---

## Keyboard Shortcuts

| Key | Action |
|---|---|
| `1` – `6` | Switch workspace tab (Notes, Routine, Tasks, Timers, Reminders, Settings) |
| `?` | Toggle keyboard shortcuts overlay |
| `Ctrl +` / `Ctrl -` / `Ctrl 0` | Increase / decrease / reset UI text scale |
| `Ctrl + Shift + N` | Open Quick Note capture dialog |
| `Ctrl + S` | Save current Markdown note (Notes tab) |
| `Space` / `Enter` | Complete selected routine task (Routine tab) |
| `S` / `A` / `E` / `X` | Skip / Add / Edit / Delete routine task (Routine tab) |
| `Z` / `R` / `P` / `T` / `H` | Undo / Reorder / Pomodoro / Streaks & Analytics / History (Routine tab) |
| `Esc` | Close active overlay or dialog |
| `Q` | Quit application (confirms if a timer or Pomodoro is running) |

---

## CLI & Agent Reference

All headless commands work without a display (`QT_QPA_PLATFORM=offscreen` is set automatically). Pass `--data-dir <path>` to target any custom data directory.

| Command | Purpose |
|---|---|
| `productivity-hub` / `productivity-hub open` | Launch or raise the Productivity Hub window |
| `productivity-hub check [--json]` | Validate data directory and print summary counts |
| `productivity-hub tasks <list\|add\|done\|pri\|depri\|del\|archive> [--json]` | Manage `todo.txt` tasks headlessly |
| `productivity-hub skill install [--json]` | Install the bundled AI agent skill to `~/.agents/skills/productivity-hub/SKILL.md` |
| `productivity-hub -n \| -q \| -r \| -k \| -t \| -m \| -l` | Deep-link to Notes, Quick Note, Routine, Tasks, Timers, Reminders, or Logs |
| `productivity-hub --routine --status \| --notify \| --pomodoro` | Waybar/tmux status line, desktop alert, or Routine Pomodoro |
| `productivity-hub --tasks -rt \| -ro \| -a \| -c` | Today/overdue task notifications, quick-add, or checklists |
| `productivity-hub --reminder -a <time> <msg> \| -l \| -k <id> \| -n` | Add, list, kill, or summarize background reminders |
| `productivity-hub --notify --run \| --startup \| --toggle-cron \| --status` | Master notification dispatcher & 4-hourly cron toggle |
| `productivity-hub --sync` / `productivity-hub --autosync` | Run Git sync now or toggle `.autosync` |

---

## Building & Installing Across Linux Distros

```sh
git clone git@github.com:gskumar-lab/productivity-hub.git && cd productivity-hub
./bin/build
./bin/test
./bin/install
```

`./bin/install` automatically detects your distribution family:
- **Arch Linux / Omarchy / Manjaro / EndeavourOS:** Builds and installs via `pkgbuild/PKGBUILD` (`makepkg -fsi`).
- **Debian / Ubuntu / Linux Mint / Pop!_OS:** Builds a `.deb` package via `debian/build-deb.sh` and installs dependencies (`qt6-base-dev`, `qt6-declarative-dev`, `qml6-module-*`).
- **Fedora / RHEL / Rocky / Alma / openSUSE:** Builds an `.rpm` package via `rpm/build-rpm.sh` (`rpm/productivity-hub.spec`).
- **Other Linux distributions:** Installs binary, `.desktop`, SVG icon, and license to `/usr/local`.
