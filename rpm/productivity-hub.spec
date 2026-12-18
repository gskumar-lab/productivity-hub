Name:           productivity-hub
Version:        0.7.0
Release:        1%{?dist}
Summary:        Unified keyboard-driven productivity hub

License:        MIT
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  gcc-c++
BuildRequires:  make
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-qtdeclarative-devel

Requires:       qt6-qtbase
Requires:       qt6-qtdeclarative
Recommends:     git
Recommends:     xdg-desktop-portal
Recommends:     libnotify

%description
Manage Markdown notes, quick notes, daily routines with streaks and Pomodoro,
native todo.txt tasks, checklists, timers, and reminders with Git sync.

%prep
%setup -q

%build
mkdir -p build
cd build
if command -v qmake6 >/dev/null 2>&1; then
    qmake6 ../productivity-hub.pro PREFIX=%{_prefix}
else
    qmake-qt6 ../productivity-hub.pro PREFIX=%{_prefix}
fi
%make_build

%install
rm -rf $RPM_BUILD_ROOT
install -Dm755 build/%{name} %{buildroot}%{_bindir}/%{name}
install -Dm644 pkgbuild/%{name}.desktop %{buildroot}%{_datadir}/applications/%{name}.desktop
install -Dm644 pkgbuild/%{name}.svg %{buildroot}%{_datadir}/icons/hicolor/scalable/apps/%{name}.svg

%files
%license LICENSE
%doc README.md
%{_bindir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/scalable/apps/%{name}.svg

%changelog
* Fri Dec 18 2026 G S Kumar <gskumar25792@gmail.com> - 0.7.0-1
- Persistent timers & --timer-worker daemon, UX polish (Ctrl+K Command Palette, persistent window/zoom, Undo toast, Tasks sort, Notes word count, unified buttons), and Task reminder status/badges

* Fri Dec 18 2026 G S Kumar <gskumar25792@gmail.com> - 0.6.0-1
- Timers fixes & UX: Pomodoro reset phase fix, wall-clock drift resistance, transition-only status writes, quick chips, +1m/+5m, Clear Finished, Copy Laps, Auto-next

* Fri Dec 18 2026 G S Kumar <gskumar25792@gmail.com> - 0.5.0-1
- Enhanced Reminders (date+time, recurring schedules, presets, edit/+10m, history/recovery, in-app alert), TimePickerPopup, and optional Task reminders

* Tue Dec 15 2026 G S Kumar <gskumar25792@gmail.com> - 0.4.0-1
- Consistent Due buttons, priority coloring & dropdowns, dependency checker/installer, and UI polish

* Tue Dec 15 2026 G S Kumar <gskumar25792@gmail.com> - 0.3.0-1
- Add Daily Overview dashboard, resizable Notes SplitView, full-screen reading mode, and editor scrolling

* Mon Dec 14 2026 G S Kumar <gskumar25792@gmail.com> - 0.2.0-1
- Reliability, security, UI/UX, tray, date picker, and background sync improvements

* Wed Dec 02 2026 G S Kumar <gskumar25792@gmail.com> - 0.1.0-1
- Initial release
