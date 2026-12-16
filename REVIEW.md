# QuickCut editable project files: review handoff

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

## Second Astra High review and performance pass

The read-only review of `6816363` independently confirmed all seven original
fixes. The follow-up extends the stale-picker guard to **Open Video** (not Add
Video) and keeps relative media paths portable when the project and its
footage are accessed through a directory symlink.

Two measured hotspots were addressed without changing playback or export
quality:

- **Timeline updates:** cache QML's derived clip list until the edit changes.
  Astra measured 74 identical list constructions per drag update with 12
  clips and 614 with 120 clips. Each now constructs the list once after a
  mutation and shares it across reads. A separate C++ hot-path replay on
  cloud Qt 6.8.2 dropped from 0.328 to 0.007 ms/update (12 clips) and from
  25.15 to 0.11 ms/update (120 clips), with identical checksums. The replay
  times the list path, not rendering or end-to-end laptop UI performance.
- **Project open:** reuse successful ffprobe results for repeated references to
  the same resolved file, only within that open. The regression fixture has
  four entries (including an alias) pointing to two files and checks that
  there are two real ffprobe calls per open, with all four indexes retained.
  Every clip is still validated and each reopen re-probes the files.

Native Omarchy portal behavior and performance on the target laptop remain
unmeasured. Verify on the laptop with a real video, an old project, a new
project, and a larger multi-clip edit before replacing the packaged app.

## Additional performance round 1: filmstrip and zoom

- Each background thumbnail decode now uses one FFmpeg decoder thread and
  one filter thread, while keeping three concurrent jobs. Astra's four-CPU
  replay of large 1080p H.264 projects reduced thumbnail batch completion
  from 648 to 430 ms and peak summed RSS from 292 to 150 MiB; the compared
  JPEGs were byte-identical. These flags do not affect preview or export.
- Zoom computes bounds and sampling density as one snapshot. On a generated
  120-clip edit, real offscreen QML first-zoom image requests fell from 708
  to five (the sixth frame was already cached), and repeat zooms went from
  703 requests and three FFmpeg launches to zero. The zoomed trim and
  underlying media quality are unchanged.
- Duplicate source indexes share thumbnail identity within a project open,
  but keep separate timeline and playback indexes. Initial requests for 12
  entries backed by six files fell from 12 to six. Each reopen uses fresh keys.

## Additional performance round 2: scrubbing

Playhead and trim feedback are immediate. Paused preview seeks now retain
only the latest queued position while one request is in flight. A matching
video frame advances the queue, or a 125 ms fallback for backends that do
not report suitable timestamps. Release flushes the final position; the
queue is cleared on cancellation and when loading another edit.

With 60 Hz input over identical 1.5 s sweeps of generated 1080p H.264, the
120-clip offscreen benchmark on two cloud CPUs went from 1–2 distinct
preview frames to 6–9, with the longest freeze falling from 813–815 ms to
310–445 ms. On four CPUs it went from 2 frames to 16–17. All 12 adaptive
sweeps (1080p and 720p) ended at the same requested position, paused, with
the same within-one-frame preview as the pre-change runs. This measures
preview smoothness, not export speed or laptop hardware decoding.

## Additional performance round 3: export memory and preview checks

The final review also found that clicking a clip's remove button could
leave the deleted clip in the preview. The removal now ends the pointer
interaction before mutating the timeline, and a real QML regression test
checks the remaining source and position. A separate test covers releasing
a scrub across two sources while the original source is still loading.

For exports with at least 12 segments on machines with up to four logical
CPUs, each FFmpeg video input gets a small decoder-thread budget. Shorter
edits and larger CPUs keep FFmpeg's defaults, and encoder parameters and
export quality are unchanged. In three alternating cloud runs per mode,
median peak RSS for 12 generated cuts was:

| Logical CPUs | Fixture | Default | Budgeted |
| --- | --- | ---: | ---: |
| 2 | Same-source 1080p | 1,156 MiB | 830 MiB |
| 2 | Mixed-size, audio plus silence | 1,140 MiB | 944 MiB |
| 4 | Same-source 1080p | 1,241 MiB | 985 MiB |
| 4 | Mixed-size, audio plus silence | 1,287 MiB | 1,039 MiB |

The bench used the actual final command builder under CPU affinity. Each
fixture's default and budgeted MP4s were byte-identical. Wall time ranged
from about 7% faster to 1.4% slower in these runs; use the change for memory
headroom, not a guarantee of faster exports.

## Windows port verification

The Windows port was built and staged locally as x64 Release with MSVC 2022,
Qt 6.10.3, and FFmpeg 9.1. Three Astra High reviews (base audit, port
correctness, and final performance/regression pass) informed the changes.
The deployed app opened a transferred project without Qt or FFmpeg on PATH.

- Windows native test run: 107 passed, 0 failed, 11 POSIX-only cases skipped.
  Windows-specific cases covered Unicode overwrite, failed/aborted export
  preservation, a 120-cut export using a filter file, non-overlapping picker
  requests, different-drive paths, and case-mismatched decoy media.
- Linux cloud: the suite before the Windows-only final command/staging tweaks
  had the same four failures as the public base under the same sandbox
  (two synthetic drops, quit-during-export UI, and an unavailable D-Bus test
  socket). Focused project, export, catalog, and picker tests passed.
- A generated two-source project with nested Unicode filenames moved from
  Windows to Linux. A trim changed on Linux, and Windows reopened and exported
  the Linux-written version with the new trim intact. Both sides wrote the
  same v1 relative source strings. The test used moved local copies, not a
  particular sync provider or the Omarchy laptop.
- The previous small-machine tuning is retained. A Windows four-logical-CPU
  thumbnail sample gave identical JPEGs, but this particular fixture did
  not run faster with the inherited cap (median 758 ms uncapped and 793 ms
  capped). No new Windows-wide speedup is claimed. The filter-file fallback
  fixes an export launch limit without changing encoding quality.
