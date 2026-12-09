# Task: Analyze app drawer 3dsx icon process (folder icon shown)

- Date: 2026-12-08
- Requested by: user
- Status: completed

## Tasks
- [x] Trace icon flow: apps.h Homebrew() -> app_drawer_panel.h -> icon_cache.cpp
- [x] Compare icon_cache.cpp decode against smdh.cpp reference (hbmenu-derived)
- [x] Identify root cause of folder-icon fallback
- [x] Report findings (fix pending user decision)