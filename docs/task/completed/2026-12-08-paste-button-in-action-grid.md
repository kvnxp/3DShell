# Task: Show Paste button in the action grid while a copy/move is staged

- Date: 2026-12-08
- Requested by: user
- Status: completed

## Tasks
- [x] Expose staged clipboard state from ActionsPanel (HasStaged/PasteStaged statics)
- [x] Extract shared paste/move staged-entries helper (remove COPY/MOVE duplication)
- [x] Draw a Paste button below the 2x2 action grid when something is staged
- [x] Handle touch on the Paste button: paste into current dir, refresh listing
- [x] Build the project to verify
- [x] Move this task file to docs/task/completed/