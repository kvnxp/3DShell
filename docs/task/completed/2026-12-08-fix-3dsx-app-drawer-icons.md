# Task: Fix 3dsx app drawer icons (IconCache)

- Date: 2026-12-08
- Requested by: user
- Status: completed

## Tasks
- [x] Strip `sdmc:` prefix + use PATH_UTF16 for FSUSER opens (root cause: every open failed)
- [x] Port verified SMDH decode from smdh.cpp (sequential read, tex3ds 3x2 layout, ABGR bytes)
- [x] Fix cache file round-trip size (64x64x4, not 48x48x4)
- [x] Add in-memory cache so per-frame Draw/OnFrame calls don't reallocate GPU textures
- [x] Use applicationTitles[1] for the name (match smdh.cpp)
- [x] Fix IconCache::Clear (recursive delete + free textures)
- [x] Verify it compiles with the Makefile (DEVKITARM)