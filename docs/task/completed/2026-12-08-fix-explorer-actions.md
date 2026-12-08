# Task: Fix File Explorer actions panel bugs

- Date: 2026-12-08
- Requested by: user
- Status: completed

## Tasks
- [x] Guard empty-directory OOB in panel RENAME/COPY/MOVE and Options::Delete (plus explorer KEY_A/KEY_Y)
- [x] Replace duplicate PASTE cell with CANCEL; fix COPY/MOVE labels; clear opposite flag when staging
- [x] Prevent same-directory copy/move no-op (fs.cpp same-path guard) and multi-paste OOB index
- [x] Fix multi-select copy: stop destroying selection on first press; make KEY_B snapshot consistent with KEY_A
- [x] Close panel with X
- [x] Route panel PROPERTIES/DELETE through owner OpenDialog; fix touch-bar section on dialog return
- [x] RecalcStorageSize in ListingChanged lambda; remove duplicate call
- [x] Remove dead ShowMoreOptions/HideMoreOptions/more_options_shown_
- [x] Panel navigation: use KEY_UP/KEY_DOWN/KEY_LEFT/KEY_RIGHT (dpad + circle pad)
- [x] RENAME: strip surrogates via SafeUtf16ToUtf8
- [x] Build the project to verify
- [x] Move this task file to docs/task/completed/