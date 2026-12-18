# Productivity Hub

![Productivity Hub](screenshot.png)

<details>
<summary>More Screenshots (Notes, Routine, Tasks, Timers, Reminders, Settings)</summary>

| Notes | Routine |
|---|---|
| ![Notes](screenshots/notes.png) | ![Routine](screenshots/routine.png) |

| Tasks | Timers |
|---|---|
| ![Tasks](screenshots/tasks.png) | ![Timers](screenshots/timers.png) |

| Reminders | Settings |
|---|---|
| ![Reminders](screenshots/reminders.png) | ![Settings](screenshots/settings.png) |

</details>

**Productivity Hub** is an all-in-one desktop productivity app for Linux. It keeps your **notes, daily habits, tasks, checklists, timers, and reminders** in one fast, keyboard-friendly window—stored as simple plain-text and Markdown files that you own and can optionally sync with Git.

---

## Install & Run

```sh
git clone https://github.com/gskumar-lab/productivity-hub.git
cd productivity-hub
./bin/check-deps --install   # optional: check/install Qt 6 & runtime dependencies
./bin/build
./bin/install
```

`./bin/install` automatically handles dependencies and packaging for **Arch / Omarchy**, **Ubuntu / Debian / Mint**, **Fedora / RHEL / openSUSE**, and other Linux distros.

Once installed, open **Productivity Hub** from your app launcher or run:

```sh
productivity-hub
```

> **Tip:** All your data is stored in `~/.productivity-suite` by default (you can pick any folder you want inside **Settings**).

---

## What's Inside

### 0. Daily Overview / Dashboard (`0`, Optional on Startup)
- **At-a-Glance Summary:** See today's routine progress, pending/overdue tasks, active timers, upcoming reminders (with **Task** badges), and recent quick notes in one place.
- **Quick Actions & Status:** Capture a **+ Quick Note** or **+ Quick Reminder** from the header, check off routine items or tasks, start a Pomodoro/timer, or check system dependencies from the top-right status button.
- **Always Show Option:** Toggle **Always show** in the bottom-right corner (or in **Settings**) to open the Overview automatically whenever you launch the app.

### 1. Notes (`1`)
- **Vault:** Organize Markdown (`.md`) notes in folders. Switch between **Edit** (scrollable monospace Markdown), **Preview** (formatted view), or **Split** (resizable side-by-side) with a live word/line/character count and unsaved status footer. Prompts before discarding unsaved changes.
- **Full-Screen Reading Mode:** Click **Full Screen** (or press `F11`) on any note to read distraction-free; press `Esc` or `F11` to exit.
- **Quick Notes:** Capture fast timestamped thoughts with one click (or `Ctrl + Shift + N` from anywhere in the app) and copy any note to your clipboard.
- **Search & Tags:** Search across *all* Markdown notes and Quick Notes by keyword, or browse notes by `#tag`.

### 2. Routine (`2`)
- **Daily Habits:** Track tasks that repeat every day (`@Daily`), weekdays (`@Weekday`), weekends (`@Weekend`), or specific days (`@Mon`–`@Sun`).
- **Streaks & History:** Automatically rolls over each day, builds consecutive-day streaks, and lets you inspect the last 30 days of completed, missed, and skipped items.
- **Routine Pomodoro:** Press `P` (or click **Pomodoro**) to pick any remaining routine task and start a focused work/break timer for it.

### 3. Tasks & Checklists (`3`)
- **Tasks (`todo.txt`):** Add tasks with a **Priority** dropdown (`(A)`–`(F)` with priority coloring), a **Due** button & calendar picker, an optional **Remind** button with a **Due Time** picker, `+projects`, `@contexts`, and `rec:1w` recurrence. Active task reminders show as a live clickable status button (`🔔`) right on the task row, and task completions offer a 5-second **Undo** toast.
- **Sort, Filter & Archive:** Filter by Pending, Due Today, Overdue, or Completed, sort by **Priority**, **Due Date**, or **Recent**, click project/context chips to narrow down, and archive finished tasks.
- **Checklists:** Create reusable checklist templates (like packing or release checklists), check items off, and export any unchecked items directly to your Tasks list.

### 4. Timers (`4`)
- **Countdowns, Stopwatch & Pomodoro:** Run multiple timers at once (`10m`, `1h30m`, `45s`, or one-click quick chips `1m`–`1h`), extend running timers (`+1m` / `+5m`), track & copy stopwatch laps, or run custom Pomodoro sessions with an **Auto-next** cycle toggle.
- **Separated Active & Recent + Background Persistence:** Active timers (sorted soonest-first) and finished **Recent Timers** are kept in separate scrollable panels, persisted across restarts, and handed off to a single shared background daemon when you close the app.
- **Saved Presets:** Save your favorite timer durations for one-click reuse.

### 5. Reminders (`5`)
- **Flexible Scheduling & Pickers:** Schedule reminders with relative durations (`15m`, `2h`), clock times (`14:30`, `tomorrow 9am`), exact dates (`YYYY-MM-DD HH:mm`), recurring schedules (`daily 09:00`, `weekdays 18:00`, `every 1h`), or visual **Date** & **Time** pickers and one-click preset chips.
- **Manage & Recover:** Differentiates **Task** reminders from general reminders, shows exact fire times, lets you extend (`+10m`) or **Edit** active reminders, and lets you inspect or re-run **Recent & Missed** reminders after reboots.
- **Runs in the Background:** Reminders keep running even if you close the window, and trigger desktop + in-app alerts with **Snooze 10m** and **Dismiss** buttons.

### 6. Settings (`6`)
- **Data Folder & Appearance:** Choose where your notes, tasks, and routines are stored, adjust UI text zoom (window size and zoom persist across restarts), and toggle **Always show Overview on startup**.
- **Notifications & Cron:** Toggle **Sound Alerts**, send a **Test Notification**, run a **Master Check**, and enable **Master Cron** on an Hourly, Every 2h, Every 4h, or Daily 09:00 schedule.
- **Git Cloud Sync:** Connect a Git repository to back up and sync your data across devices. You can enable **Sync on startup & close** (close-sync runs in the background so the app exits instantly) and optionally set a periodic sync interval (**1 min – 2 hours**).
- **System Tray:** Enable **Minimize to Tray on Close** to hide the window to your system tray instead of quitting; the tray menu includes **Quick Note**, **Quick Reminder**, **Sync Now**, and live timer tooltips.
- **Dependency Check & Installer:** Inspect required/optional tools (`git`, `notify-send`, `crontab`, clipboard/audio utilities) right from **Settings** (or the top bar) and install missing packages across Arch/Omarchy, Debian/Ubuntu, Fedora/RHEL, and openSUSE.
- **Built-in Guide & Logs:** Browse the in-app manual or inspect sync/activity logs.

---

## Keyboard Shortcuts

| Shortcut | What it does |
|---|---|
| `Ctrl + K` | Open the Command Palette (jump to tabs, notes, timer presets, or actions) |
| `0` – `6` | Switch between Overview (`0`) and workspace tabs (`1`–`6`) |
| `?` | Show or hide the keyboard shortcuts cheat sheet |
| `Ctrl + Shift + N` | Open the Quick Note popup from any tab |
| `Ctrl + S` | Save the current Markdown note (in Notes) |
| `F11` | Toggle full-screen reading mode (in Notes) |
| `Ctrl +` / `Ctrl -` / `Ctrl 0` | Make UI text larger / smaller / reset to 100% |
| `Space` / `Enter` | Complete the selected task (in Routine) |
| `S` / `A` / `E` / `X` | Skip / Add / Edit / Delete task (in Routine) |
| `Z` / `R` / `P` / `T` / `H` | Undo / Reorder / Pomodoro / Streaks / History (in Routine) |
| `Esc` | Close the current popup or dialog |
| `Q` | Quit the app |

---

## Optional Terminal Commands

You can also use `productivity-hub` from the command line or in scripts:

```sh
productivity-hub -q "Call the dentist"                 # Save a quick note
productivity-hub tasks list                            # List pending tasks
productivity-hub tasks add "Pay rent due:tomorrow"     # Add a task
productivity-hub --reminder -a 20m "Check the oven"    # Set a 20-minute reminder
productivity-hub check                                 # Show a quick status summary
productivity-hub --sync                                # Sync with Git now
```

---

## Running Tests (For Contributors)

```sh
./bin/test
```
