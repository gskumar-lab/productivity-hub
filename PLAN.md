# `productivity-hub` — Complete Rewrite Plan for Omarchy Productivity Suite

A native C++17 / Qt 6 Quick rewrite of `~/.productivity-suite` built according to the `omarchy-app` skill and the `~/Work/theming` Omarchy design system, providing **100% feature and data parity** across all 7 existing scripts (`prod-hub`, `prod-notes`, `prod-timers`, `prod-routine`, `prod-tasks`, `prod-reminders`, `prod-notify`, and `lib/core.sh`).

---

## 1. Project Identity & Standards (`omarchy-app` Skill)

- **Project Path:** `~/Work/productivity-hub` (Git repository initialized)
- **Binary / Package / Wayland `app_id` / Icon / Desktop ID:** `productivity-hub`
- **Display Name:** `Productivity Hub`
- **Build System:** `qmake6` + `make` (`productivity-hub.pro`, `bin/build`, `bin/test`, `bin/install` via `makepkg -fsi`)
- **Framework:** `QGuiApplication` (never `QApplication`), Qt 6 Quick + Material Dark (`Material.theme`, `Material.accent`, `Material.roundedScale: theme.radius`), `QtDBus`, `QtTest`
- **Design System (`~/Work/theming`):**
  - Live `Theme` watching `~/.local/state/omarchy/current/theme/colors.toml` (with ancestor watching & symlink re-arming, fallback `#FFD60A`)
  - Hyprland corner rounding via `hyprctl -j getoption decoration:rounding` (`theme.radius`, capped at `Math.min(4, theme.radius)` on small elements)
  - WCAG relative-luminance `accentForeground` (`black` / `white`)
  - Semantic tokens (`background`, `darkBackground`, `darkerBackground`, `cardBackground`/`panel`, `foreground`, `muted`, `border`, `selection`, `green`, `red`, `yellow`, `blue`)
  - `Style.js` 4px/8px spacing scale (`fs()`, `dp()`, `padXXS()`–`padXXL()`) + persisted font zoom (`Ctrl +`, `Ctrl -`, `Ctrl 0`)
- **Internationalization (`Translator`):**
  - Watches `~/.config/omarchy/language` live
  - Compiled `src/i18n/<code>.json` catalogs (`en.json` plurals + desktop translations, `da.json`, etc.) with `pt-BR` -> `pt` -> `en` fallback, CLDR plural rules, `QLocale::setDefault()`, and `LayoutMirroring` for RTL languages
  - `.desktop` file includes translated `Name[code]` and `Comment[code]`
- **Keyboard-First Conventions:**
  - `?` toggles shortcut cheat-sheet overlay (`HelpOverlay.qml`)
  - `Q` quits (guarded when a text input or modal is active, and confirms if an active timer/stopwatch or unsaved note edit is in progress)
  - `Space` triggers primary action in the active module (guarded when typing or a button has focus)
  - `Ctrl+Z` / `Ctrl+Shift+Z` undo/redo where applicable
  - `1`–`6` or `Ctrl+1`–`Ctrl+6` switch workspaces; `Esc` closes overlays/dialogs
- **File Dialogs & Folder Selection:** `FilePicker` / `PortalFilePicker` over `org.freedesktop.portal.FileChooser` D-Bus (supporting both file selection and `directory: true` folder selection for choosing the data directory in Settings; never `QFileDialog`)
- **Data Safety:** Atomic writes (write temp file in same directory, then rename). Never corrupt or discard existing user data.

---

## 1b. Sane Architectural & UX Decisions

1. **Zero External Core Dependencies (Self-Contained):**
   - **No `tuxedo` dependency:** `TasksModel` implements the full `todo.txt` specification natively in C++ (`(A-Z)` priorities, creation/completion dates, `+projects`, `@contexts`, `due:YYYY-MM-DD`, `t:YYYY-MM-DD` threshold dates, `rec:` recurrence advancement on completion, natural-language date parsing, `done.txt` archiving, and `inbox.txt` auto-merge).
   - **No `fzf` / `fuzzel` / `glow` / `bat` / `rg` / `wl-copy` / `xclip` dependencies:** All search, filtering, Markdown rendering/editing, checklist sorting, and Wayland clipboard operations (`QGuiApplication::clipboard()`) are implemented natively in C++/QML.
   - **Optional integrations only:** `git` (for sync), `crontab` (for scheduled reminder jobs), `$EDITOR` (optional "Edit externally" button), and `paplay`/`pw-play` fallback (`QtMultimedia` primary for audio alerts) are detected cleanly; any missing optional tool is reported clearly in the UI (`NotificationBanner`) instead of failing silently.
2. **User-Configurable Data Folder (in Settings):**
   - Users can set and switch the root data folder directly inside **Settings** (via `PortalFilePicker` folder chooser or path field) without editing config files or restarting the app.
   - **Resolution Precedence:** (1) `--data-dir <path>` CLI override / unit-test temp path -> (2) explicit `SUITE_ROOT` / `PRODUCTIVITY_HUB_DATA_DIR` environment override -> (3) user-configured path persisted in `QSettings` (`dataDir`) -> (4) default `~/.productivity-suite` (auto-initializing subdirectories `data/{notes,routine,Todo/checklists/active,timers}` and `state/reminders` on first use or folder switch without touching existing files).
   - Switching the data folder in Settings validates writability, stops/flushes pending writes, updates `CorePaths`, and live-reloads every model (`NotesModel`, `RoutineModel`, `TasksModel`, `TimersModel`, `RemindersModel`, `GitSync`).
3. **Resilience & Concurrency:**
   - All writes are atomic (`QSaveFile` or sibling temp + rename) and `QFileSystemWatcher` debounces external edits (e.g., from `$EDITOR` or `git pull --rebase`).
   - All subprocesses (`git`, `hyprctl`, `crontab`) run asynchronously or with bounded timeouts so the QML UI never freezes.
   - `GitSync` supports automatic local-wins conflict resolution during background autosync **and** interactive conflict inspection/resolution (`Keep Local` / `Use Remote` / `Abort`) when manually syncing in the UI.

---

## 1c. Step-by-Step Git Workflow

Development proceeds strictly **one phase/step at a time** with clean Git hygiene:
1. **Scaffold & Ignore First:** Commit `.gitignore` before any source or build files so `/build/`, `/pkgbuild/pkg/`, `/pkgbuild/src/`, and `*.pkg.tar.*` are never tracked.
2. **Focused Sequential Commits:** Each phase (or cohesive sub-step within a phase) lands as its own commit on `main` (or short-lived feature branch fast-forward merged to `main`) with a short, imperative commit message following `omarchy-app` conventions (e.g., `"Scaffold productivity-hub shell and Omarchy theme"`, `"Implement native todo.txt task engine"`, `"Add detached quick reminder daemon"`).
3. **Pre-Commit Verification Gate:** Before **every** commit:
   - Run `./bin/build` (zero compiler errors; clean release build)
   - Run `./bin/test` (all Qt Test cases passing offscreen)
   - Run `git diff --check` (no whitespace/conflict markers) and verify `git status` contains no build artifacts or untracked scratch files
4. **Plan & Verification Tracking:** Update the checklist in `PLAN.md` as each phase finishes; run the offscreen QML harness (`QT_QPA_PLATFORM=offscreen QT_FORCE_STDERR_LOGGING=1`) and `bin/install` (`makepkg -fsi`) once UI phases are complete.

---

## 1d. Multi-Distribution Support & Portability

Target coverage across the major Linux distribution families (**Arch**, **Debian/Ubuntu**, **Fedora/RHEL**, **openSUSE**, plus generic source installs):

- **Packaging Targets:**
  - **Arch Linux / Omarchy / Manjaro / EndeavourOS:** `pkgbuild/PKGBUILD`, `productivity-hub.desktop`, `productivity-hub.svg` (`bin/install` via `makepkg -fsi`).
  - **Debian / Ubuntu / Linux Mint / Pop!_OS:** `debian/{control,rules,changelog,build-deb.sh}` producing `.deb` packages (`libqt6core6t64 | libqt6core6` transition-safe dependencies + all required `qml6-module-*` packages).
  - **Fedora / RHEL / Rocky / Alma / openSUSE:** `rpm/{productivity-hub.spec,build-rpm.sh}` producing `.rpm` packages (handling `qmake6` vs `qmake-qt6` and `qt6-qtbase`/`qt6-qtdeclarative` naming).
  - **Generic / Source (`PREFIX`):** `productivity-hub.pro` `INSTALLS` target (`make install`) + `bin/build` / `bin/test` auto-detecting `qmake6` or `qmake-qt6` so Void, Alpine, NixOS, Gentoo, etc. build cleanly.
- **Qt 6.2 / 6.4+ API Compatibility:**
  - Target baseline Qt 6.2/6.4 APIs (so Ubuntu 22.04 LTS, Debian 12 Bookworm, Ubuntu 24.04 LTS, Fedora, and Arch all compile and run cleanly without Qt 6.6+ only QML/C++ APIs).
  - Use `Number.toLocaleString(Qt.locale())` for locale formatting and guard/avoid version-restricted Material attached properties (`Material.roundedScale` handled safely or via explicit container `radius` fallback if running on < Qt 6.5).
- **Desktop Environment, Display Server & Notification Portability:**
  - **Wayland & X11:** Runs on Hyprland, Sway, GNOME, KDE Plasma, Xfce, i3, etc. `Theme` falls back gracefully to default `#FFD60A` / `radius: 0` when Omarchy or `hyprctl` is absent.
  - **Notifications & Audio:** Primary D-Bus `org.freedesktop.Notifications` + `notify-send` fallback (works on `mako`, `dunst`, `swaync`, GNOME, KDE, Xfce); audio checks `complete.oga` / freedesktop sound paths across distros with `paplay` -> `pw-play` -> `mpv` -> bell fallback.
  - **Terminal Launcher:** Honors `$TERMINAL`, falling back cleanly across `xdg-terminal-exec`, `foot`, `kitty`, `alacritty`, `ghostty`, `gnome-terminal`, `konsole`, `xfce4-terminal`, or `xterm` when launching optional `$EDITOR`.
  - **File/Folder Chooser:** Uses `org.freedesktop.portal.FileChooser` (`PortalFilePicker`) with clean manual path fallback if no portal backend is running.
- **Automated CI Verification (`.github/workflows/ci.yml`):**
  - Ubuntu LTS build + `bin/test` + `.deb` package build + `dpkg-deb` install & offscreen smoke test (`productivity-hub check --json` + QML startup).
  - Fedora container / RPM build verification (`rpmbuild`) + Arch `PKGBUILD` lint/check.

---

## 2. User-Configurable Data Directory & Format Compatibility

By default `productivity-hub` points to `~/.productivity-suite` (or any folder the user picks in **Settings**), honoring `--data-dir`, `SUITE_ROOT`, and module-specific env overrides (`NOTES_DIR`, `ROUTINE_DIR`, `TODO_DIR`, `TODO_FILE`, `TIMERS_DATA_DIR`, `TERMINAL` with cross-distro fallback, and `EDITOR` defaulting to `vim`/`nano`/`vi`). It preserves **every existing file format** inside `<DataRoot>/` so existing vaults, tasks, routines, presets, and git remotes work out-of-the-box:

| Domain | Path (relative to `<DataRoot>`) | Format & Behavior |
|---|---|---|
| Root & Autosync Flag | `.autosync` | Empty sentinel file indicating autosync is enabled |
| Notes Vault | `data/notes/**/*.md` | Markdown notes in nested folders (`# Title\n\nTags: \nDate: YYYY-MM-DD\n`) |
| Quick Notes | `data/notes/quick-notes.txt` | Line-delimited `YYYY-MM-DD HH:MM:SS - <note>` |
| Routine | `data/routine/` | `master.txt`, `todo.txt`, `done.txt`, `skip.txt`, `last_run.txt` (`YYYY-MM-DD`), `history.log` (`YYYY-MM-DD DONE\|MISSED\|SKIPPED <task>`) |
| Tasks (`todo.txt`) | `data/Todo/` | `todo.txt`, `done.txt`, `inbox.txt` (standard `todo.txt` + `due:YYYY-MM-DD`, `t:YYYY-MM-DD`, `rec:...`, `+project`, `@context`, `(A-Z)`, `x YYYY-MM-DD ...`) |
| Checklists | `data/Todo/checklists/` | Templates `*.txt` (`[ ] item` / `[x] item`) and `active/<name>_YYYYMMDD_HHMM.txt` |
| Timer Presets | `data/timers/presets.txt` | Pipe-delimited `<name>\|<seconds>` |
| Timer Status | `state/timer.status` & `/tmp/qtimer.status` | Single-line status string while timer/stopwatch is running; removed on stop/exit |
| Active Reminders | `state/reminders/reminder_*.job` | 4-line job file: `start_epoch`, `duration_secs`, `pid`, `message` |
| Logs & Lock | `state/{hub.log,sync.log,sync.lock}` | Timestamped `[YYYY-MM-DD HH:MM:SS]` logs and advisory lock |

---

## 3. Complete Feature Parity Matrix

### Module 1 — Hub, Navigation, Options, Logs & Help (`prod-hub`)
- **Unified Workspace Shell:** Left rail / top tab bar switching cleanly between:
  1. **Notes** (Vault + Quick Notes)
  2. **Routine** (Daily Habit Tracker + Integrated Pomodoro + Streaks & History)
  3. **Tasks** (`todo.txt` Manager + Checklists)
  4. **Timers** (Countdown, Stopwatch, Pomodoro, Presets)
  5. **Reminders** (Active Reminder Daemons + Quick Scheduler)
  6. **Sync & System** (Git Sync, Options, Cron Toggles, Logs)
- **Single-Instance D-Bus Activation (`org.omarchy.productivity_hub`):** Launching with flags (`--notes`, `--tasks`, `--routine`, etc.) focuses an existing window on that tab/dialog or opens a new window if none is running.
- **Settings & Options Parity:**
  - **Data Folder Setting:** View current `<DataRoot>`, choose a new folder via `PortalFilePicker` (or enter path), validate/initialize folder layout, and live-reload all modules without restart
  - Toggle Autosync (`.autosync` create/remove + notification)
  - Toggle Master Cron (`# PRODUCTIVITY_HUB_MASTER_CRON` `0 */4 * * *` with `/tmp/crontab_backup_<ts>.bak`)
  - Run Master Check Now
  - Force Git Sync Now
  - Live `hub.log` & `sync.log` viewer with auto-scroll, search/filter, and clear/refresh
  - Full Shortcut & CLI Reference (`?` overlay + all 7 module help manuals: Hub Overview, Notes, Timers, Routine, Tasks, Reminders, Master Notify)

### Module 2 — Integrated Notetaker & Quick Notes (`prod-notes`)
- **Markdown Vault (`data/notes/**/*.md`):**
  - Folder tree / filterable note list (sorted newest/reverse like `sort -r`)
  - **Create Note (`Ctrl+N`):** Title input, folder picker (existing folders or type new folder path, `mkdir -p`), slugifies title to `<slug>.md`, initializes `# <Title>\n\nTags: \nDate: YYYY-MM-DD\n`, opens editor
  - **Read & Edit (`Enter` / `Ctrl+E`):** Clean rendered Markdown reader + split/toggle Markdown editor with live preview, plus optional "Open in `$EDITOR`" action (launches `$TERMINAL -e $EDITOR`) and `QFileSystemWatcher` reload on external edits
  - **Full-Text Search (`Ctrl+F` / `/`):** Live grep/ripgrep-style line search across all `.md` files showing `file:line: match`, jumps straight to matching line in reader/editor
  - **Tag Browser (`#`):** Scans all `.md` files for inline `#tag` tokens (`(^|\s)#[a-zA-Z0-9_-]+`), lists tags sorted by frequency count, filters notes containing selected tag
  - **Delete Note (`Ctrl+D`):** Confirmation dialog before removing file; triggers autosync
- **Quick Notes (`data/notes/quick-notes.txt`):**
  - **Quick Capture (`productivity-hub --quicknote` or `Ctrl+Shift+N`):** Fast single-line prompt appending `YYYY-MM-DD HH:MM:SS - <note>`, notification + autosync
  - **Quick Notes Browser:** Reverse-chronological searchable list; `Enter` copies clean note text (stripping `YYYY-MM-DD HH:MM:SS - ` prefix) to Wayland clipboard (`QGuiApplication::clipboard()`); `Ctrl+E` edits; `Ctrl+D` deletes line with confirmation

### Module 3 — Daily Routine & Habit Tracker (`prod-routine`)
- **Daily Rollover Engine:**
  - On startup and across midnight (`QTimer` day-change check): compares `last_run.txt` with `TODAY` (`YYYY-MM-DD`).
  - If changed and `last_run.txt` was non-empty: appends `todo.txt` lines as `<last> MISSED <task>`, `done.txt` as `<last> DONE <task>`, `skip.txt` as `<last> SKIPPED <task>` to `history.log`; truncates `done.txt` and `skip.txt`; writes `TODAY` to `last_run.txt`; runs `sync_todo()`.
- **Smart `@` Tag Filtering (`sync_todo`):**
  - Reads `master.txt`, skips blank lines.
  - If line contains `@`, matches `@<DayShort>` (`Mon`..`Sun`), `@Daily`, `@Weekday` (Mon–Fri), or `@Weekend` (Sat–Sun) with word-boundary matching; lines without `@` always match.
  - Subtracts counts already present in `done.txt` and `skip.txt` (preserving duplicate-task multiplicity just like the `awk` implementation) to produce `todo.txt`.
- **Dashboard & Actions:**
  - Header showing `TODAY (DayShort)`, remaining count, progress bar (`(done + skip) / total` %), recently completed list (last 4 + overflow count), and skipped list (last 2 + overflow count).
  - **Shortcuts & Actions:**
    - `Enter` / `Space`: Mark selected task Done -> append to `done.txt`, `sync_todo()`, trigger autosync
    - `S`: Skip selected task -> append to `skip.txt`, `sync_todo()`, trigger autosync
    - `A`: Add new task to `master.txt` (with quick `@Daily`/`@Weekday`/`@Weekend`/`@Mon..@Sun` tag chips)
    - `E`: Edit selected task text across `master.txt`, `done.txt`, and `skip.txt` (first matching occurrence per file, matching bash `awk`)
    - `X` / `Del`: Delete task permanently across `master.txt`, `done.txt`, and `skip.txt` after confirmation
    - `Z` / `Ctrl+Z`: Undo a Done or Skipped task (picker over `done.txt` + `skip.txt`, removes first matching occurrence and re-syncs)
    - `R` / Up-Down arrows: Reorder `master.txt` directly in UI (plus optional `$EDITOR` launch)
    - `P`: Launch Integrated Routine Pomodoro for selected task (25m work / 5m break; `[q]` menu, `[c]` complete task immediately -> `done.txt` + `sync_todo()`, `[n]` skip timer, `[p]` pause/resume; on work completion shows 5-choice post-session flow: **Complete Task**, **Take 5m Break** where `[c]` also completes the task, **Work Again**, **Next Task**, **Quit Mode**)
    - `T`: **Analytics & Streaks View** — Top 3 Most Completed (`DONE`), Top 3 Most Missed (`MISSED`), Top 3 Most Skipped (`SKIPPED`), and Current Consecutive-Day Streaks (`> 1 day`, scanning `history.log` in reverse chronological order identically to the `awk` algorithm)
    - `H`: **History Log Browser** — Last 30 unique dates with `Done / Missed / Skipped` summary counts, drilling down into per-day color-coded task breakdown
- **Headless CLI Parity:**
  - `productivity-hub --routine --status` -> prints `Routine: <pct>% [<done>/<total> done, <left> left]` or `Routine: No tasks` (for Waybar/tmux)
  - `productivity-hub --routine --notify` -> dispatches desktop notification with "Open Planner" action if `todo.txt` is non-empty
  - `productivity-hub --routine --pomodoro` -> opens Routine Pomodoro view directly

### Module 4 — Native Tasks (`todo.txt`) & Checklists (`prod-tasks`)
- **Self-Contained C++ `todo.txt` Engine (No `tuxedo` Dependency):**
  - Full native implementation of the `todo.txt` format (`(A–Z)` priority, `YYYY-MM-DD` creation date, `+project`, `@context`, `due:YYYY-MM-DD`, `t:YYYY-MM-DD` threshold date, `rec:` recurrence, `x YYYY-MM-DD` completed) stored in `data/Todo/todo.txt` & `done.txt`
  - Natural-language due date helper (`today`, `tomorrow`, `+Nd`, weekdays) + calendar/manual `YYYY-MM-DD` input
  - **Task Operations:** Add task (with priority `A–Z` selector), Edit / Prepend / Append text, Set/Remove priority (`A–Z`), Toggle complete (`x YYYY-MM-DD ...` and automatic next-instance creation when `rec:` is present), Delete with confirmation, Archive completed tasks to `done.txt`
  - **Filtering & Grouping:** Filter by status (Pending / Completed / All), Overdue, Due Today, Hidden/Threshold (`t:` future), `+project` chips, `@context` chips, priority `A–Z`, and live full-text search
  - **External File & Inbox Sync:** Watches `todo.txt` and `inbox.txt` (auto-merging sibling `inbox.txt` lines cleanly) for external edits
  - **Quick Add (`productivity-hub --tasks --add`):** Compact quick-add dialog / CLI mode matching `prod-tasks --add`
  - **Full CLI Task Commands (Self-Implemented):** `productivity-hub tasks list|add|done|pri|depri|del|archive` (`--json` supported) so nothing ever needs `tuxedo` installed
- **Checklists Manager (`data/Todo/checklists/`):**
  - Start new checklist from template (`checklists/*.txt` -> copies to `active/<base>_YYYYMMDD_HHMM.txt`) + create/edit templates in-app
  - Create new blank checklist (name -> `<safe_name>_YYYYMMDD_HHMM.txt`, add items inline or open in `$EDITOR`, normalizes blank lines and `[ ] ` prefixes)
  - Resume active checklist: automatically groups `[ ]` unchecked items above `[x]` checked items (preserving any non-checkbox header/comment lines after `[x]`), multi-select / keyboard toggle (`Space`/`Enter`), add/delete items inline, autosync on save/close
  - Export unchecked items to `todo.txt`: multi-select unchecked items and append each with `+checklist @<base_name>` (deriving `<base_name>` by stripping the `_YYYYMMDD_HHMM.txt` suffix cleanly so names with underscores aren't truncated) and trigger autosync
  - Delete active checklist with confirmation + autosync
- **Task Cron & Notifications:**
  - Check Today (`--reminders-today`) and Check Overdue (`--reminders-overdue`) counting non-completed (`!^x `) tasks with `due:YYYY-MM-DD`
  - Desktop notification with "Open Tasks" action
  - Toggle `# TUXEDO_WRAPPER_CRON_TODAY` and `# TUXEDO_WRAPPER_CRON_OVERDUE` (`0 */4 * * *`) in crontab with backup

### Module 5 — Timers, Stopwatch & Pomodoro (`prod-timers`)
- **Multi-Timer Workspace:** Supports running multiple concurrent timers (Countdown, Stopwatch, Pomodoro) simultaneously in cards, while CLI invocations (`productivity-hub -t countdown 15m`, etc.) activate the Timers view and immediately start the requested timer.
- **Countdown Timer:**
  - Human time parser (`10m`, `1h30m`, `45s`, bare number = minutes -> seconds)
  - Visual progress bar + large `HH:MM:SS` readout, red urgency styling when `<= 10s`
  - Controls: Pause/Resume (`P`/`Space`), Skip/Finish (`S`), Reset (`R`), Quit confirm (`Q`)
  - Completion alert: plays `/usr/share/sounds/freedesktop/stereo/complete.oga` (via `QtMultimedia` or `paplay`/`pw-play` fallback) + critical desktop notification
- **Stopwatch:**
  - Live `HH:MM:SS` counter, Pause/Resume (`P`/`Space`), Stop (`S`), Reset (`R`), plus Lap timestamps list
- **Pomodoro Engine:**
  - Classic (`25m` / `5m`) and Custom work/break intervals
  - Cycle counter (`Cycle N`), Work phase -> Post-session choice (`Take Break`, `Work Again`, `Skip/Reset`, `Stop`) -> Break phase -> Next Cycle
- **Presets (`data/timers/presets.txt`):**
  - Run preset, Create preset (name + duration), Delete preset, auto-creates defaults (`Tea (5m)|300`, `Soft-Boiled Egg (6m)|360`, `Power Nap (20m)|1200`) if missing, triggers autosync on changes
- **Status File Parity:**
  - Writes `<label>: HH:MM:SS` or `Stopwatch: HH:MM:SS` to both `/tmp/qtimer.status` and `state/timer.status` every second while active, and cleans up both files on stop/exit
- **CLI Parity:**
  - `productivity-hub --timers countdown <time>`, `productivity-hub --timers stopwatch`, `productivity-hub --timers pomodoro [<work> <break>]`, `productivity-hub --timers preset <name>`

### Module 6 — Quick Reminders Daemon (`prod-reminders`)
- **Time Parser:**
  - Bare integer -> minutes (`45` -> `45m`)
  - Suffixed -> `<n>s`, `<n>m`, `<n>h`
  - Clock/natural time -> `14:30`, `5:00pm` (using `QDateTime` / `date -d` parity, rolling forward +24h if time already passed today)
- **Persistent Background Daemon:**
  - Spawning a reminder writes `state/reminders/reminder_XXXXXX.job` (4 lines: `start_epoch`, `secs`, `pid`, `msg`) and launches a detached `productivity-hub --reminder-worker <job_file>` process (via `QProcess::startDetached` / `setsid`) so reminders fire reliably **even if the GUI window is closed**.
  - Worker polls every 5s (using monotonic/wall epoch target), plays completion sound, and sends a critical D-Bus notification (`org.freedesktop.Notifications`) with `snooze=Snooze 10m` and `dismiss=Dismiss` actions.
  - Selecting `Snooze 10m` resets `SECS=600`, updates the `.job` file in-place, and continues waiting; `Dismiss` or close removes the `.job` file.
- **In-App & CLI Management:**
  - Live-updating list of active `.job` entries (validating PID liveness and removing stale `.job` files automatically, showing `[idx] Xh Ym Zs left — <msg>`)
  - Quick-add input supporting both time entry and `k<id>` shortcut to cancel directly
  - Cancel reminder (`pkill` child + `SIGTERM` PID + remove `.job` + log + notify)
  - CLI parity: `--add <time> <msg>`, `--list`, `--kill <id>`, `--notify` (summary notification with "Open Reminders" action)

### Module 7 — Master Notifications & Cron Dispatcher (`prod-notify`)
- **Unified Dispatch (`productivity-hub --notify --run` or in-app button):**
  1. Tasks overdue check
  2. Tasks due today check
  3. Routine incomplete tasks check
  4. Active quick reminders summary check
  5. Trigger background Git sync
- **`--notify --startup`:** Delays 5s then executes `--run`.
- **Cron Environment Safety:** When invoked from `cron` (`--notify --run`, `--tasks --reminders-*`, `--routine --notify`), ensures `WAYLAND_DISPLAY` (default `wayland-1`) and `DBUS_SESSION_BUS_ADDRESS` (`unix:path=/run/user/<uid>/bus`) are populated so desktop notifications fire reliably.
- **`--notify --toggle-cron` & `--status`:** Reads/writes `# PRODUCTIVITY_HUB_MASTER_CRON` (`0 */4 * * *`) in `crontab` with `/tmp/crontab_backup_<ts>.bak`.

### Module 8 — Git Sync Engine (`lib/core.sh` `sync_data`)
- **Asynchronous C++ `GitSync` (`QObject` + `QProcess`):**
  - Advisory lock via `QLockFile` on `state/sync.lock`
  - Non-interactive env: `GIT_TERMINAL_PROMPT=0`, `GIT_ASKPASS=/bin/true`, `GIT_SSH_COMMAND="ssh -o BatchMode=yes -o ConnectTimeout=10"`, 30s timeout per network command
  - Step-by-step state machine:
    1. Initialize repo in `data/` if `.git` missing (`user.name = "Productivity Hub"`, `user.email = "hub@local"`, `.sync_keep`)
    2. Check `origin` remote; if missing, surface in-app remote URL prompt in GUI (or fail cleanly with log + critical notification in headless CLI mode so it never hangs)
    3. Checkout `main` (`git checkout -B main`), commit dirty tree (`Auto-commit: YYYY-MM-DD HH:MM:SS`)
    4. Connectivity / reachability handling (commit locally when offline and notify `"Offline Mode: Local changes committed."` without blocking on ICMP if `git fetch` fails due to network unreachability); fetch `origin main` with 30s timeout and handle initial `git push -u origin main` when remote branch doesn't exist yet
    5. Compute `ahead` / `behind` counts via `git rev-list --left-right --count main...origin/main`
    6. Fast-forward/pull `--rebase` when behind, push when ahead
    7. On divergence/conflict: attempt `git rebase origin/main`; in background autosync mode apply `--theirs .` (local preference matching `core.sh`) + `GIT_EDITOR=true git rebase --continue` + push, or abort & alert on failure; in interactive Sync UI expose conflict status + logs (`state/sync.log`)
  - Desktop notifications on sync outcomes + `hub.log` audit trail

### Module 9 — Agent CLI & Skill (`omarchy-app` Convention)
- **Headless Agent Commands (using `QT_QPA_PLATFORM=offscreen` before `QGuiApplication`):**
  - `productivity-hub open` (or bare `productivity-hub`) — opens GUI
  - `productivity-hub check [--json]` — validates data directory, prints counts (notes, quick notes, routine today/done/skipped, pending/overdue tasks, active checklists, presets, active reminders, autosync/cron/git status)
  - `productivity-hub skill install [--json]` — installs bundled `SKILL.md` for agents
  - Full legacy CLI compatibility flags: `-n/--notes`, `-q/--quicknote`, `-t/--timers`, `-r/--routine`, `-k/--tasks`, `-m/--reminder`, `-no/--notify`, `-s/--sync`, `-a/--autosync`, `-l/--logs`, `--reminder-worker`, `-h/--help`, `--version`
- **Compatibility Shim Plan (Opt-in during Install/Migration):**
  - Document optional replacement/wrapper for `~/.productivity-suite/bin/prod-hub` delegating to `productivity-hub` so existing `~/.config/hypr/bindings.lua` (`SUPER + ALT + P`, `SUPER + N`, `SUPER + H`, `SUPER + ALT + T`, etc.) and any existing cron jobs work unchanged.

---

## 4. Architecture & File Layout

```text
~/Work/productivity-hub/
├── productivity-hub.pro
├── PLAN.md
├── README.md
├── LICENSE
├── .gitignore
├── bin/
│   ├── build
│   ├── test
│   └── install
├── pkgbuild/
│   ├── PKGBUILD
│   ├── productivity-hub.desktop
│   └── productivity-hub.svg
├── debian/
│   ├── control
│   ├── rules
│   ├── changelog
│   └── build-deb.sh
├── rpm/
│   ├── productivity-hub.spec
│   └── build-rpm.sh
├── .github/
│   └── workflows/
│       └── ci.yml
├── src/
│   ├── main.cpp
│   ├── cli.h / cli.cpp                 # Headless CLI router, --json, skill install, legacy flags
│   ├── dbusactivation.h / .cpp         # Single-instance D-Bus routing & notification actions
│   ├── theme.h / theme.cpp             # Omarchy live colors.toml + hyprctl rounding + zoom
│   ├── translator.h / translator.cpp   # Live Omarchy language watcher + CLDR plurals + RTL
│   ├── settings.h / settings.cpp       # QSettings wrapper (dataDir, zoom, active tab, window state)
│   ├── filepicker.h                    # Abstract file & folder picker for tests
│   ├── portalfilepicker.h / .cpp       # xdg-desktop-portal FileChooser (files & directory: true)
│   ├── corepaths.h / corepaths.cpp     # Data root resolution (CLI/env/Settings/default) & atomic write
│   ├── gitsync.h / gitsync.cpp         # Async Git sync engine + QLockFile + sync.log
│   ├── notifier.h / notifier.cpp       # Desktop notifications (actions), audio alerts, crontab
│   ├── notesmodel.h / notesmodel.cpp   # Markdown vault, search, #tags, quick-notes.txt
│   ├── routinemodel.h / .cpp           # Rollover, @tag sync_todo, streaks, history, pomodoro
│   ├── tasksmodel.h / tasksmodel.cpp   # todo.txt parser/writer, due dates, checklists, cron
│   ├── timersmodel.h / timersmodel.cpp # Countdown, stopwatch, pomodoro, presets, status files
│   ├── remindersmodel.h / .cpp         # Time parser, .job lifecycle, detached worker daemon
│   ├── hubbackend.h / hubbackend.cpp   # Facade exposing modules, logs, master check, autosync
│   ├── resources.qrc
│   ├── skill/SKILL.md                  # Bundled agent skill for `productivity-hub skill install`
│   ├── i18n/
│   │   ├── en.json
│   │   └── da.json                     # Plus additional Omarchy languages in Phase 6
│   ├── Style.js
│   ├── Main.qml
│   ├── AccentButton.qml
│   ├── FlatButton.qml
│   ├── ChoiceButton.qml
│   ├── Chip.qml
│   ├── Field.qml
│   ├── NotesField.qml
│   ├── ConfirmDialog.qml
│   ├── HelpOverlay.qml
│   ├── NotificationBanner.qml
│   ├── NotesView.qml
│   ├── QuickNoteDialog.qml
│   ├── RoutineView.qml
│   ├── RoutineAnalyticsDialog.qml
│   ├── RoutineHistoryDialog.qml
│   ├── TasksView.qml
│   ├── ChecklistsView.qml
│   ├── TimersView.qml
│   ├── RemindersView.qml
│   └── SyncOptionsView.qml
└── tests/
    ├── productivity_hub_tests.pro
    └── productivity_hub_tests.cpp
```

*(Note: `src/` remains completely flat except `src/i18n/` and `src/skill/` as compiled resources, following `omarchy-app` conventions.)*

---

## 5. Phased Implementation Plan

### Phase 0 — Project Scaffold, Theme, Translator & Design System
- [x] Create `productivity-hub.pro` (with `INSTALLS` `PREFIX` target), `bin/{build,test,install}` (`qmake6`/`qmake-qt6` auto-detection), `.gitignore`, `LICENSE` (with Omacut/Monologue MIT attribution), `pkgbuild/{PKGBUILD,productivity-hub.desktop,productivity-hub.svg}`, `debian/{control,rules,changelog,build-deb.sh}`, `rpm/{productivity-hub.spec,build-rpm.sh}`, and `.github/workflows/ci.yml` (no `tuxedo`/`fzf`/`glow` dependencies).
- [x] Port `Theme` (`~/Work/theming/src/theme.{h,cpp}`), `Style.js`, and reusable QML primitives (`AccentButton`, `FlatButton`, `ChoiceButton`, `Chip`, `Field`, `NotesField`, `ConfirmDialog`, `HelpOverlay`, `NotificationBanner`) keeping Qt 6.2/6.4+ QML compatibility.
- [x] Implement `Translator` (`en.json`, `da.json`), `Settings` (including `dataDir` persistence), `FilePicker` / `PortalFilePicker` (file + `directory: true` folder chooser), `Main.qml` shell with navigation tabs, `?` HelpOverlay, `Q` quit guard, zoom shortcuts (`Ctrl+/- /0`), and RTL `LayoutMirroring`.
- [x] Add initial `productivity_hub_tests.cpp` covering `Theme` fallback/colors/hyprctl rounding, `Translator` fallback/plurals, and `Settings` `dataDir` persistence.
- [x] Verify & Commit: `bin/build`, `bin/test`, `git diff --check` pass -> commit Phase 0 on `main`.

### Phase 1 — Core Paths, Logging, Notifier, Crontab & Async Git Sync
- [x] Implement `CorePaths` (precedence: CLI `--data-dir` / test path -> env override -> `Settings::dataDir` -> `~/.productivity-suite`, live `setDataRoot()` reload signal, initializes subdirs safely, provides atomic write helper and `hub.log` append).
- [x] Implement `Notifier` (D-Bus `org.freedesktop.Notifications` with interactive actions + `notify-send` fallback, audio alert via `complete.oga`, crontab read/backup/toggle for master & task crons).
- [x] Implement `GitSync` (`QLockFile` on `state/sync.lock`, `QProcess` async fetch/commit/pull-rebase/push, conflict auto-resolution matching `core.sh` + interactive conflict UI support, `sync.log` streaming, missing-remote prompt flow, offline handling).
- [x] Add unit tests using `QTemporaryDir` + bare local Git remote for `CorePaths` precedence/switching, `GitSync` (init, commit, ahead/behind, rebase conflict resolution, lock contention), and `Notifier` time/crontab parsing.
- [x] Verify & Commit: `bin/build`, `bin/test`, `git diff --check` pass -> commit Phase 1.

### Phase 2 — Routine Engine & Timers Engine
- [x] Implement `RoutineModel`:
  - `checkRollover()` (`last_run.txt`, `history.log` `DONE`/`MISSED`/`SKIPPED` logging)
  - `syncTodo()` (`@Mon..@Sun`, `@Daily`, `@Weekday`, `@Weekend` + duplicate-count subtraction)
  - Complete, Skip, Add, Edit (across `master`/`done`/`skip`), Delete, Undo, Reorder `master.txt`
  - Analytics & Streaks (`topCompleted`, `topMissed`, `topSkipped`, consecutive-day streaks)
  - History Log viewer (last 30 dates + per-date detail rows)
  - Routine Pomodoro mode + `--status` / `--notify` support
- [x] Implement `TimersModel`:
  - `parseDuration()` (`1h30m`, `45s`, bare number = minutes)
  - Countdown, Stopwatch (with laps), Pomodoro (classic 25/5 + custom intervals + cycle tracking)
  - `presets.txt` load/create/delete + default presets bootstrap
  - Dual status file updates (`/tmp/qtimer.status` and `state/timer.status`) + cleanup on stop/exit
- [x] Build `RoutineView.qml`, `RoutineAnalyticsDialog.qml`, `RoutineHistoryDialog.qml`, and `TimersView.qml` with full keyboard shortcuts.
- [x] Add comprehensive unit tests for rollover, `@` tag filtering, streak calculation, duration parsing, and preset persistence.
- [x] Verify & Commit: `bin/build`, `bin/test`, `git diff --check` pass -> commit Phase 2.

### Phase 3 — Native Tasks (`todo.txt`), Checklists & Quick Reminders Daemon
- [x] Implement `TasksModel` (100% native C++, zero `tuxedo` dependency):
  - `todo.txt` parser/serializer preserving priorities `(A–Z)`, creation/completion dates, `+projects`, `@contexts`, `due:YYYY-MM-DD`, `t:YYYY-MM-DD`, `rec:` recurrence, and `x YYYY-MM-DD` completion
  - Natural-language due date parser + recurrence advancement on completion + filtering (Pending / Completed / Today / Overdue / Threshold / Project / Context / Search)
  - Add, Edit, Prepend, Append, Priority change, Toggle done, Delete, Archive to `done.txt`, plus `inbox.txt` merge & external file watcher
  - Today & Overdue reminder counts + desktop notifications + cron toggles (`# TUXEDO_WRAPPER_CRON_TODAY` / `OVERDUE`)
  - Checklists manager: templates (`checklists/*.txt`) CRUD, active checklists (`active/*_YYYYMMDD_HHMM.txt`), blank checklist creation, auto-sorting unchecked above checked, multi-toggle, export unchecked items to `todo.txt` (`+checklist @<name>`), delete active checklist
- [x] Implement `RemindersModel`:
  - Time parser (bare minutes, `Ns`/`Nm`/`Nh`, wall-clock `HH:MM` / `date -d` style with next-day rollover)
  - Detached worker (`--reminder-worker <job_file>`) writing 4-line `.job` files (`start`, `secs`, `pid`, `msg`), surviving GUI close, sending critical notification with `Snooze 10m` (600s loop) & `Dismiss` actions
  - Active `.job` discovery with PID liveness check, `k<id>` / button cancel, and `--notify` active summary
- [x] Build `TasksView.qml`, `ChecklistsView.qml`, `RemindersView.qml`, and quick-add dialogs.
- [x] Add unit tests for `todo.txt` round-tripping, natural dates, `rec:`/`t:` handling, due/overdue filtering, `inbox.txt` merge, checklist sorting & export, reminder time parsing, and `.job` lifecycle.
- [x] Verify & Commit: `bin/build`, `bin/test`, `git diff --check` pass -> commit Phase 3.

### Phase 4 — Notes Vault, Quick Notes & Sync/Settings Views
- [x] Implement `NotesModel`:
  - Recursive `.md` vault scanner, folder creation, slugifier (`slugify()`), note creation template (`# Title\n\nTags: \nDate: YYYY-MM-DD\n`)
  - Reader/Editor with Markdown preview, line-numbered full-text search across vault, `#tag` extractor & frequency counter, delete with confirmation, external `$EDITOR` launch + watcher
  - Quick Notes (`quick-notes.txt`) append, reverse search, clipboard copy (stripping timestamp), edit, delete
- [x] Build `NotesView.qml`, `QuickNoteDialog.qml`, and `SyncOptionsView.qml` (Data Folder picker via `PortalFilePicker` + live switch, Git status, remote setup, conflict actions, Force Sync, Autosync toggle, Master Cron toggle, `hub.log`/`sync.log` live tail).
- [x] Add unit tests for slugification, note creation/search/tag extraction, quick-notes parsing/deletion, and live data-folder switching across models.
- [x] Verify & Commit: `bin/build`, `bin/test`, `git diff --check` pass -> commit Phase 4.

### Phase 5 — Master CLI Router, Single-Instance D-Bus, Master Notify & Agent Skill
- [x] Implement `Cli` (`cli.{h,cpp}`) and `DBusActivation` (`dbusactivation.{h,cpp}`):
  - `productivity-hub open`, `productivity-hub check --json`, `productivity-hub skill install [--json]`, `--data-dir <path>`
  - Native task CLI subcommands (`productivity-hub tasks list|add|done|pri|depri|del|archive [--json]`)
  - Legacy routing flags: `-n/--notes`, `-q/--quicknote`, `-t/--timers`, `-r/--routine` (`--pomodoro`, `--notify`, `--status`), `-k/--tasks` (`-l`, `-a`, `-c`, `-rt`, `-ro`), `-m/--reminder` (`-a`, `-l`, `-k`, `-n`), `-no/--notify` (`--run`, `--startup`, `--toggle-cron`, `--status`), `-s/--sync`, `-a/--autosync`, `-l/--logs`
  - Bundled `src/skill/SKILL.md` for AI agents
- [x] Add CLI `--json`, native task CLI, and flag-routing tests to `productivity_hub_tests.cpp`.
- [x] Verify & Commit: `bin/build`, `bin/test`, `git diff --check` pass -> commit Phase 5.

### Phase 6 — UI Polish, Offscreen QML Harness, i18n, Packaging & Installation
- [x] Run offscreen QML interaction harness (`QT_QPA_PLATFORM=offscreen`, `QT_FORCE_STDERR_LOGGING=1`) across all tabs and dialogs, verifying zero QML warnings, keyboard navigation, focus restoration, and zoom up to 200% without clipping.
- [x] Capture README screenshot using offscreen harness with default `#FFD60A` accent and **invented sample data** (never personal data).
- [x] Add translations in `src/i18n/` (including `da.json` + key Omarchy languages) and `productivity-hub.desktop` `Name[...]` / `Comment[...]` entries; test live language switch (`omarchy language da`) and RTL layout (`ar`/`he`).
- [x] Write `README.md` (opening screenshot + shortcut table + CLI table + multi-distro install instructions for Arch/Debian/Ubuntu/Fedora/openSUSE/source + link to `PLAN.md`).
- [~] Verify multi-distro packaging & CI: `.deb` / `.rpm` / `.github/workflows/ci.yml` configured (full Ubuntu CI & Fedora RPM validation runs on GitHub Actions / target hosts).
- [ ] Run `bin/build`, `bin/test`, `git diff --check`, commit Phase 6, and run `bin/install` (`makepkg -fsi`); verify `productivity-hub` appears in the Omarchy app launcher (`Super + Space`) and inspect live window against desktop theme with `omarchy capture screenshot fullscreen save`.
