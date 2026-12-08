# Task: Fix touch edge detection in the actions panel

- Date: 2026-12-08
- Requested by: user
- Status: completed

## Tasks
- [x] Diagnose why Copy reverts to Copy after a single tap
- [x] Add edge detection to ActionsPanel::OnTouch (level-based touch fired once per frame)
- [x] Forward touch up/down unconditionally from FileExplorerScreen to the actions panel
- [x] Build and verify