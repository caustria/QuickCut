# OmaCut editable project files: review handoff

**Upstream base:** `d222d31079f3dc28052739dc248fc044237b6880` from
[omacom/omacut](https://github.com/omacom/omacut). Feature branch: `project-files`.
This is a small Omarchy-first fork; no account, network service, project database,
or media import/export redesign.

## Review map

- `src/projectfile.{h,cpp}`: versioned JSON with ordered clips, source indexes,
  and in/out values in source seconds. Source paths are relative within the
  project folder or absolute outside it. Writes use Qt's atomic QSaveFile.
- `src/backend.cpp`: validate the project and probe its sources off the UI
  thread before changing the active timeline. Load failure is non-destructive.
  Keep the project-save snapshot separate from the exported clip snapshot.
  Refuse to export over a source while a named project is active.
- `src/Main.qml`, `src/portalfilepicker.cpp`: separate project commands in the
  File menu, shortcuts, and dirty-state prompts. Keep Ctrl+S for MP4 export.
- `tests/omacut_tests.cpp`: two-video persistence, corrupt/missing media,
  separate project picker, and QML shortcut/dirty-state regressions.

## Build and test

Install the upstream Qt 6, CMake, and FFmpeg dependencies on Omarchy. Run:

```sh
bin/build
bin/test
```

To focus on the new cases and the keyboard integration:

```sh
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software build/omacut_tests \
  projectReopensAndKeepsCuts badProjectKeepsCurrentEdit \
  projectPickerSeparatesSaveFromExport qmlProjectShortcutsAndDirtyPrompt
```

Manual Wayland check: open two videos, split and reorder them, save from File,
quit and reopen the project. Check the first preview frame, source order,
trim points, normal MP4 export, and Save As. Move a referenced source away and
attempt to open the project while another edit is loaded. It should show the
missing path and leave the active edit in place. Try saving with footage beside
the project, and move the containing folder to check relative paths. Do not use
irreplaceable footage for testing.

## Scope limits

No autosave, recovery journal, media embedding, missing-media relink UI, recent
projects, saved playhead or zoom, or undo history across sessions. Paths outside
the project folder remain absolute. The format cannot recover edits from a
closed upstream session or reconstitute cuts from an exported MP4. Keep the
upstream Omarchy package if desired; run the fork’s build directly for testing.
The repository has not been published and does not include user footage.

## Cloud verification

Built on Debian 13 with GCC 14.2 and Qt 6.8.2 using FFmpeg and Qt's offscreen
software backend. The project tests use generated video samples, not user
footage. Also compared the failing offscreen regression cases against the
upstream base in the same environment (with the same Qt 6.8-compatible
QDragEnterEvent test argument): both synthetic drag/drop tests, the
quit-during-export test, and the portal daemon test failed on upstream too.
The environment cannot open the D-Bus daemon socket. This does not replace a
native Omarchy/Wayland test of the real portal dialogs.

## Astra High review follow-up

The independent review was on `6583fa4`. This branch adds five regression tests
covering all seven reported cases:

- Refuse to export to a named project's source path even when that file has
  been moved. Check again before committing an export and never reload an
  export over an open project.
- Discard a stale project-picker selection, not the current edit. If the edit
  changed while the picker was open, the user can choose Open Project again.
- Defer quit while probing, hide unavailable actions, and disable the File
  menu during confirmations so open and quit prompts cannot stack.
- Reject save when media still referenced by the edit is missing or
  unreadable; the prior project and unsaved edit are preserved.
- Resolve relative footage against the target of a project symlink and
  preserve the symlink when writing. Filenames starting with a colon remain
  local filesystem paths.

These tests still do not substitute for the native Wayland file-picker check.
