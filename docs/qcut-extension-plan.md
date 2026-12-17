# Plan: `.qcut` as the project file extension

Implementation brief for QuickCut (Qt 6 / QML + C++, Linux and Windows).
Base: `master` at `ad84746`. Work on a new branch off `master`, for example
`feat/qcut-extension`. This plan is in the repo; update it if the design changes.

> **Working tree note:** `README.md` has uncommitted edits (a new "Let an
> agent rough-cut it for you" section), and `docs/agent-projects.md` is new and
> untracked. Both mention `.omacut`. Keep those edits; check with the owner
> whether they land before or with this branch, and update their `.omacut`
> mentions as described below.

## Background

`.omacut` is QuickCut's own project format, shipped in QuickCut 0.2.0. It is
not a standard and doesn't come from upstream OmaCut, which only exports MP4.
Anyone who saved a project with this fork may have `.omacut` files, so the
change must not break them.

## Goal

| | Today | After |
| --- | --- | --- |
| New project, Save (`Ctrl+Shift+S`) | Suggests `<video>.omacut` | Suggests `<video>.qcut` |
| Open (`Ctrl+Alt+O`, command line) | `.omacut` only | `.qcut` and `.omacut` |
| Save on an opened `.omacut` | Saves in place | Unchanged: saves in place, stays `.omacut` |
| Save As (`Ctrl+Alt+Shift+S`) | Suggests the current name | Suggests the current name with `.qcut` |
| Typing a `.omacut` name in Save / Save As | Allowed | Still allowed (for sharing with older installs) |
| File contents | `"format": "omacut", "version": 1` | **Unchanged** |

The same behaviour applies to every build: Windows, Arch/Omarchy, and other
Linux builds.

## Decisions (defaults; change before handing off if wanted)

1. **Only the file extension changes. The JSON stays byte-for-byte the same.**
   `"format": "omacut"` and `"version": 1` stay as they are in
   `projectfile.cpp` (`read` line 137, `write` line 243). External tools that
   read or write the JSON (the Quest splice script, agents following
   `docs/agent-projects.md`) keep working. A `.qcut` file and a `.omacut` file
   with the same contents are the same project.
2. **One place lists the extensions.** Add to `projectfile.h`/`.cpp`:
   - `projectfile::defaultSuffix` = `"qcut"`
   - `projectfile::isProjectPath(path)`: true for `.qcut` or `.omacut`,
     ignoring case

   Every check below uses these instead of the `"omacut"` literals spread
   across four files today.
3. **Existing projects stay `.omacut` unless the person chooses otherwise.**
   Save never renames a file. Save As offers a `.qcut` copy, and the original
   `.omacut` stays on disk untouched.
4. **No automatic migration, prompt or warning** when opening a `.omacut`.
   It's a supported extension, not a legacy one to nag about.
5. **Internal names stay as they are.** These aren't project files, and
   renaming them risks breaking cleanup of files left by older builds:
   - scratch files `.omacut-frame-*.png` (`backend.cpp:686`) and
     `*.omacut-part.mp4`
   - the portal request token `omacut_…` (`portalfilepicker.cpp:158`)
   - CMake target names, `tests/omacut_tests.cpp`, and the `OMACUT_*` test
     environment variables
6. **Double-click / file association is a separate packaging step**, not part
   of this branch (see "Follow-up: file association").

## Where `.omacut` is used today

| File | Line | What it does | Change |
| --- | --- | --- | --- |
| `src/backend.cpp` | 461-463 | `saveProject` rejects any suffix but `omacut`, error "Choose a local .omacut file that is not a source video." | Use `isProjectPath`. New message: "Choose a local .qcut or .omacut file that is not a source video." |
| `src/backend.cpp` | 507-516 | `saveProjectDialog`: new project suggests `<video>.omacut`; Save As suggests `m_projectUrl` as is | New project: `<video>.qcut`. Save As: the current project's folder and base name with `.qcut`. Plain Save with a project URL still calls `saveProject(m_projectUrl)` in place |
| `src/main.cpp` | 84 | Command-line argument opened as a project if its suffix is `omacut`, otherwise as a video | Use `isProjectPath` |
| `src/windowsfilepicker.cpp` | 40, 49, 55, 75-76 | One `suffix` for the filter, the default suffix and the post-dialog check; filter "QuickCut projects (*.omacut)" | Projects: filter "QuickCut projects (*.qcut *.omacut)", `setDefaultSuffix("qcut")`, accept either extension after the dialog. New failure message for projects: "Choose a filename ending in .qcut or .omacut." MP4 handling unchanged |
| `src/portalfilepicker.cpp` | 152-155 | Project filter `*.omacut`, used for open (198) and save (208) | Both patterns, `*.qcut` first, in the one "QuickCut project" filter. Save's `current_name` comes from the suggested URL, which is already `.qcut` |
| `src/i18n/en.json` | 96, 116 | The two strings above | Replace with the new strings. Add "Choose a filename ending in .qcut or .omacut.". No other catalog has these keys, so only `en.json` changes. `catalogsMatchTheCode` requires `en.json` to match the code exactly |
| `README.md` | 19, 39, 41, 142-145 (with the uncommitted edits) | Usage, project-files section, shared-folder section | See "Docs" |
| `REVIEW.md` | 4 | "adds versioned `.omacut`" | See "Docs" |
| `docs/agent-projects.md` (untracked) | 8, 12, 27-28, 91, 143-144 | Agent guide | See "Docs" |

Not affected:
- `projectfile::read` doesn't check the extension (only `saveProject` does),
  so `loadProject` already opens any name once it's routed there.
- Window titles use the file name as it is.

## Implementation steps

1. **Constants and helper.** Add `defaultSuffix` and `isProjectPath` to
   `src/projectfile.h`/`.cpp`, next to the existing `read`/`write`.
   `main.cpp`, `backend.cpp` and both pickers already have access to this
   code (all source files go into the `omacut_core` library).
2. **Backend.**
   - `saveProject`: use `isProjectPath` plus the existing `isVideoPath`
     check, with the new error string.
   - `saveProjectDialog`:
     - Plain Save with a project URL: unchanged (in place).
     - Save As with a project URL: suggest
       `QFileInfo(project).dir().filePath(completeBaseName + ".qcut")`.
     - No project yet: `<video base name>.qcut`.
3. **Command line.** In `main.cpp:84`, call `isProjectPath`.
4. **Windows picker.**
   - Projects: the new filter, default suffix `qcut`, and accept either
     extension in the `finished` handler.
   - Keep the existing rule of "no silent rename": a name with any other
     suffix (for example `edit.json`) still fails with a message, rather than
     having `.qcut` added.
   - Check how `QFileDialog::setDefaultSuffix` behaves when the person types
     `edit.omacut`. It should keep it as is, because the name already has a
     suffix.
5. **Portal picker (Linux).** Put both patterns in `projectFilter()`.
6. **Strings.** Update `src/i18n/en.json`.
7. **Docs** (below).
8. **Tests** (below).
9. **Final docs pass: `.qcut` everywhere** (last, after the code and tests
   pass; see "Final step: revise docs to say `.qcut`").

## Docs

- `README.md`, "Project files (this fork)":
  - `Ctrl+Shift+S` saves a `.qcut` file.
  - QuickCut still opens and saves `.omacut` projects from 0.2.0, and saving
    one keeps it `.omacut`.
  - Save As makes a `.qcut` copy.
  - The contents are the same JSON either way.
  - Compatibility note: QuickCut 0.2.0 and older don't recognise `.qcut` by
    name. When moving a project between machines, update QuickCut on both,
    or keep saving as `.omacut` (type that extension in Save As) until you
    do.
- `README.md` command-line examples, the agent section's `quickcut
  edit.omacut`, and the shared-folder section: use `.qcut`, and say `.omacut`
  works the same. Keep the JSON example's `"format": "omacut"`, and add a line
  saying that `format` stays `"omacut"` whatever the extension is.
- `REVIEW.md:4`: "versioned `.qcut` project files (`.omacut` from 0.2.0 still
  opens)".
- `docs/agent-projects.md`:
  - Write `edit.qcut`.
  - The extension rule becomes "`.qcut` (or `.omacut`), under 4 MB".
  - `format` is always `"omacut"`.
  - Update the paste-in prompt (lines 143-144) to save `edit.qcut`, with the
    JSON keys unchanged.
- Release notes for the next version: the new default extension, and the
  compatibility note above.

## Tests (`tests/omacut_tests.cpp`)

Existing tests use `.omacut` names in about 25 places. **Leave most of them
as they are**: they now cover the legacy extension for free. Change only what
checks the default:

- Line 1382: the suggested save name becomes `clip.qcut`.

Add:

1. **`projectExtensionsAreRecognised`.** `isProjectPath` is true for `a.qcut`,
   `a.QCUT`, `a.omacut` and `a.OmaCut`, and false for `a.json`, `a.mp4`,
   `a.qcut.mp4` and `qcut`.
2. **`projectSavesAndReopensAsQcut`.** Save to `edit.qcut`, then read the file
   back as JSON. `format` is `"omacut"`, `version` is 1, and the bytes equal
   what saving the same edit to `edit.omacut` writes. Reopen the file and the
   clips match. Model it on the save/reopen test around line 822.
3. **`legacyProjectSavesInPlace`.** Open an `.omacut`, edit, and do a plain
   Save. The same path is written, no `.qcut` appears beside it, and the
   project URL still ends in `.omacut`.
4. **`saveAsSuggestsQcut`.** After opening `edit.omacut`, Save As suggests
   `edit.qcut` in the same folder (use the fake picker's `projectSaveUrl`, as
   at line 1382). With no project, it suggests `<video>.qcut`.
5. **`saveRejectsOtherExtensions`.** `saveProject` on `edit.json` fails with
   the new error text and writes nothing.
6. **Command line.** Either move the `main.cpp` argument routing into a small
   function that a test can call, or rely on test 1 plus a manual check.

Manual checks, on Windows and on Linux (portal picker):

- Create, save, close, and double-check the name ends in `.qcut`. Reopen it
  through Open Project and through `quickcut edit.qcut`.
- Open a 0.2.0 `.omacut`, edit, Save: the file updates in place. Save As:
  `.qcut` is offered and the original is untouched. Save As, typing
  `copy.omacut`: accepted.
- The Open Project dialog lists both extensions.
- Open a `.qcut` written on the other OS (shared folder with relative paths).
- Copy a `.qcut` and rename it to `.omacut`: QuickCut 0.2.0 opens it, which
  confirms the JSON hasn't changed.

Run `bin/test` on Linux and the Windows build/test as for previous releases.

## Final step: revise docs to say `.qcut`

Do this last, once the code and tests are in. Every doc should call the
project file type `.qcut`: in prose, file names, examples, commands, the agent
prompt, headings and release notes. A reader should come away knowing that
QuickCut projects are `.qcut` files.

Files to sweep:
- `README.md`, including the agent section and the shared-folder section
- `REVIEW.md`
- everything in `docs/`, including `docs/agent-projects.md` and these plan
  files
- the release notes for the next version
- code comments that describe the file type, for example in `projectfile.h`,
  `backend.cpp` and the pickers

Only two kinds of `.omacut` mention stay:
1. **The JSON value `"format": "omacut"`** in examples and format tables.
   It must stay, because QuickCut and external tools check it. Add a short
   note next to it the first time it appears in each doc:
   "`format` is always `"omacut"`, even in a `.qcut` file."
2. **One compatibility note per doc where it matters** (README "Project files"
   and `docs/agent-projects.md`): `.omacut` files from QuickCut 0.2.0 still
   open, and save in place. Keep it to a sentence or two, not a section.

Leave internal identifiers that only look like the file type alone. Examples:
`tests/omacut_tests.cpp`, the `omacut_core` / `omacut_tests` CMake targets,
`OMACUT_*` environment variables, and scratch names like
`.omacut-part.mp4`.

Check: `git grep -n -i "omacut" -- '*.md'` should show only the JSON
`format` value, the compatibility notes, and internal identifiers. Review
each remaining hit.

## Follow-up: file association (separate packaging step)

Not part of this branch. Recorded here so it isn't lost:

- **Linux:** add a shared-mime-info XML (for example
  `application/x-quickcut-project`, globs `*.qcut` and `*.omacut`) to the
  package. Add that type to `MimeType=` in `pkgbuild/quickcut.desktop`.
  `Exec=quickcut %f` already passes the file. The Arch package must install
  the XML and update the MIME database.
- **Windows:** the Windows build is a local, unsigned deployment with no
  installer (`bin/build-windows.ps1`). Double-click support needs either an
  installer that registers `.qcut` (and optionally `.omacut`) under the user's
  file associations, or a small opt-in registration script. Either way it
  runs `quickcut.exe "%1"`, which `main.cpp` already handles.

## Out of scope

- Opening a project by dragging it onto the window. Today a dropped
  `.omacut` is handed to the video loader and fails. A `.qcut` would do the
  same. Routing dropped project files to `loadProject` is a reasonable small
  follow-up.
- Changing the JSON `format` value or the version number.
- Renaming internal `omacut` identifiers (decision 5).

## Open questions

1. Should Save As on an opened `.omacut` suggest `.qcut` (planned) or keep
   `.omacut`? The plan follows the request: Save As makes a `.qcut` copy.
2. Should the Linux MIME type also claim `*.omacut`? Recommended, since
   0.2.0 users have those files.
