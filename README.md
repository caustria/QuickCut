# QuickCut

QuickCut is a maintained fork of [OmaCut](https://github.com/omacom/omacut), a lightweight video editor for Linux, Omarchy, and Windows. It adds editable project saves and improves timeline responsiveness and export memory use on lower-spec hardware.

A dead-simple video editor. Open a video, trim either end, split it into clips and cut pieces out, add more videos and put the clips in any order, preview the result, and export. The interface follows your accent color: your theme's on Omarchy, the system one on Windows, and a light purple elsewhere.

### Download

Get the [latest QuickCut release](https://github.com/caustria/QuickCut/releases/latest) for Windows x64 or Arch Linux / Omarchy x86_64.

Built using **Qt Quick (QML)** UI with the Material style — the same Qt stack Quickshell builds on — and **ffmpeg** for the cut. The C++ side compiles to a single executable; the QML is embedded in it via Qt resources.

## Screenshots

### Arch Linux

![QuickCut on Arch Linux showing the Compact timeline with ten clips](docs/screenshots/quickcut-arch-linux.png)

### Windows

![QuickCut on Windows showing the same edit in the Compact timeline](docs/screenshots/quickcut-windows.png)

## Let an agent rough-cut it for you

> [!TIP]
> **Your footage can be in order and pre-cut before you open QuickCut.** A project file is plain JSON: which videos to use, and which seconds of each to play, in order. A coding agent like Claude Code or Codex can write one from your instructions ("intro first, drop the false starts, keep each answer under a minute"). It can also work from what's said in the footage, using a transcript with timestamps. Then you open it and only do the fine trimming.

```bash
quickcut edit.qcut     # quickcut.exe edit.qcut on Windows
```

```json
{
  "format": "omacut",
  "version": 1,
  "sources": ["media/interview.mp4", "media/b-roll.mov"],
  "clips": [
    { "source": 0, "in": 12.5, "out": 48.0 },
    { "source": 1, "in": 0.0, "out": 6.25 },
    { "source": 0, "in": 95.2, "out": 140.75 }
  ]
}
```

The project field `format` is always `"omacut"`, even in a `.qcut` file. The agent only writes timestamps; it never touches or re-encodes your videos. When you save with **Ctrl+Shift+S**, QuickCut writes the same format, so the agent can pick up your changes and keep going. The **[agent guide](docs/agent-projects.md)** has the full format, the rules QuickCut checks, ffprobe and ffmpeg commands for finding cut points, and a prompt you can paste into your agent.

## Project files (this fork)

Use **Ctrl+Shift+S** to save an editable `.qcut` file. Use **Ctrl+Alt+O** to reopen it, or pass it on the command line (`quickcut edit.qcut`). **Ctrl+Alt+Shift+S** (Save Project As) lets you save a separate copy and suggests a `.qcut` name. **Ctrl+S** still exports an MP4, just like upstream. Once a project has been saved or opened, exporting does not clear its unsaved-changes warning.

QuickCut also opens older `.omacut` projects and saves them in place without renaming. Both extensions store the same JSON. QuickCut 0.2.0 and earlier don't recognize `.qcut` by name, so update both machines before switching or type the old extension in Save Project As.

The project stores your ordered cuts and paths to the original videos; it does not copy the footage. Keep the media alongside the project (or in a subfolder) if you want to move them together. If a source is missing or a project can’t be read, the existing edit stays open. The first cut opens at its in-point. Undo history is local to the session.

See [REVIEW.md](REVIEW.md) for scope, build instructions, and the review checklist.

## Editing

The timeline starts in compact view: kept clips sit together in playback order. Press a trim handle to reveal footage you can restore, then release to close the gap. Press **C** to switch to footage view, where trimmed footage stays dimmed between clips and dragging a handle restores it without shifting other clips. Press **C** again to return to compact view. Both views play and export only the kept clips.

- **Double-click a clip** to split it there.
- **Drag a handle** to trim that clip. A trimmed clip can grow back into its video, up to either end.
- **Double-click the line** between two pieces of the same stretch of video to join them again.
- **Hold a clip, then drag it** to move it before or after the others.
- **Hover a clip** and click its **×** to remove it.
- **Click +** to add another video after the clip under the playhead.

Handles catch on neighbouring clip edges and the playhead.

Confirmations are answered from the keyboard: the arrows and Tab move between the buttons, Enter presses one, a button's underlined letter presses that one (with or without Alt), and Escape backs out.

**Ctrl+click** toggles a clip into or out of the selection. **Shift+click** selects a range. The bright frames show which clips cut and remove will affect. With no selection, they act on the clip under the playhead. Use **X**, then **V** or **Shift+V**, to move clips as a group. The clipboard stays in QuickCut and is cleared when you open a different video or project.

## Hotkeys

- *Space*: Start/stop video playback.
- *0–9*: Jump to 0%–90% of the edit.
- *Left/Right*: Move the playhead by 1 second.
- *Shift+Left/Right*: Move the playhead by 5 seconds.
- *Alt+Left/Right*: Pause and move the playhead by one video frame. Hold to move it by 0.2 seconds at a time.
- *[ / ]*: Jump to the previous / next clip edge.
- *S*: Split the clip at the playhead.
- *X*: Cut the highlighted clip or selection.
- *D / Delete / Backspace*: Remove the highlighted clip or selection without changing the clipboard.
- *V / Shift+V*: Paste the cut clips after / before the highlighted clip or selection.
- *Escape*: Close the open overlay, or clear the clip selection.
- *Alt+[ / Alt+]*: Move the clip under the playhead earlier / later.
- *Ctrl+Space*: Move the start of the clip under the playhead to the playhead.
- *Ctrl+Shift+Space*: Move the end of the clip under the playhead to the playhead.
- *Ctrl+Z / Ctrl+Shift+Z*: Undo / redo.
- *Z*: Zoom to the clip under the playhead for fine tuning (Z again zooms back out).
- *C*: Toggle the compact timeline. Kept clips sit back to back; press a trim handle to show the footage it can restore, then release to close the gap. When zoomed out, drag to the bar edge to restore footage outside the pointer's normal range. While holding the handle, Home (left) or End (right) restores all reachable footage on that side.
- *F*: Save the frame under the playhead as a PNG next to its video.
- *Ctrl+O*: Open a new file to edit.
- *Ctrl+Shift+O*: Add a video after the clip under the playhead.
- *Ctrl+S*: Export the current edit.
- *Ctrl+Alt+O*: Open a project.
- *Ctrl+Shift+S*: Save the project.
- *Ctrl+Alt+Shift+S*: Save the project as a new file.
- *Q*: Quit (asks first if the edit hasn't been exported).
- *?*: Show the hotkeys in the app.

## Install

Build on Linux and run `./build/quickcut`. To install QuickCut alongside the upstream editor, install the executable, desktop launcher, and icon to your user account:

```bash
cmake --install build --prefix "$HOME/.local"
```

Make sure `~/.local/bin` is on your PATH for the launcher. The upstream Omarchy package is not QuickCut. See the Windows section below for a native x64 build.

## Requirements

- `xdg-desktop-portal` and a portal backend for the file picker
- `ffmpeg` and `ffprobe` on your PATH (used at runtime)

Exports are always written as MP4 files, regardless of the input video's container. If a smaller size is available, QuickCut asks for Original/1080p/720p quality before opening the file save dialog; otherwise it exports at the original size. It never upscales and always preserves the aspect ratio. When clips come from different videos, the export takes the frame size of the first clip's video; clips of another shape are letterboxed into it, and videos without sound get silence.

## Build

Built with CMake:

```bash
bin/build
```

This produces `build/quickcut`.

Requirements: a C++17 compiler, `cmake`, and Qt 6 (`qt6-base`, `qt6-declarative`, `qt6-multimedia`). The Arch-based CI workflow lists the full build and test dependencies.

## Windows (x64)

Build using Qt 6 with Qt Multimedia and the MSVC x64 kit, Visual Studio Build Tools
with the C++ workload, CMake, Ninja, and a self-contained Windows FFmpeg 7.0 or newer build with `ffmpeg.exe`
and `ffprobe.exe`. In an x64 Visual Studio Developer PowerShell:

```powershell
.\bin\build-windows.ps1 -QtRoot C:\Qt\6.10.3\msvc2022_64 -FFmpegBin C:\path\to\ffmpeg\bin -Test -Deploy
```

Open `build/Windows-App/quickcut.exe`. A redeploy removes an old build only if it
matches its generated inventory. Modified or older untracked builds are kept,
and the script prints their locations. Keep the surrounding Qt files and `tools/`
directory with it. This is a local build, not a signed installer or redistributable.
The Windows app uses your preferred Windows display language and shows export quality in QuickCut before opening the native Save dialog. Very long edits use FFmpeg's `-/filter_complex` file syntax, checked during deployment.

If a Windows export finishes but can't replace an open destination, QuickCut keeps the finished MP4 and shows its location. Close the other app and move the recovered video into place; don't render again. QuickCut cleans up its scratch folder during normal operation. If QuickCut or Windows crashes, check for a hidden `.quickcut-export-*` folder next to the destination. With QuickCut and its FFmpeg process closed, check any video in that folder before manually removing the leftover folder.

The Linux build still uses the desktop
portal. The same keyboard shortcuts apply.

## Editing one project on Windows and Linux

Put the `.qcut` file at the **root of the shared project folder** and put all
source videos beside it or below it (for example, `media/`). QuickCut writes
relative paths for those sources so both machines can mount the folder anywhere.
This is still the same version-1 JSON format. Files outside the project
folder keep machine-specific absolute paths; move those sources into the shared
tree before editing, rather than expecting another machine to find them.

Use filenames valid on both platforms, preserve capitalization and the relative
layout, and make sure the sync app has downloaded the actual footage, not just
placeholders. Save and wait for sync before switching machines. Don't edit the
same project on both machines at once; QuickCut doesn't merge simultaneous edits.
Keep shared projects and footage out of the public Git checkout.

## Test

```bash
bin/test
```

Runs the Qt Test suite through `ctest`; it needs `ffmpeg` to make its sample videos. The tests run offscreen with Qt's software renderer, so no windows open and screenshots hold real pixels. Any QML warning fails the test that caused it.

`qmlTimelineViewDependsOnlyOnTheEdit` makes random edits the way a person might (splits, trims, handle drags, joins, moves, removals, added videos, zooms, undo and redo) and after each one checks the timeline against a freshly opened editor showing the same edit, down to the pixel. It also checks that the zoomed-out track is covered end to end, that trimming a clip shorter moves no other clip, and that nothing in the filmstrip reloads or moves during a drag. When it fails, it prints the edits that led there and saves both pictures to `/tmp`. Run it longer, or against a real recording, before a release:

```bash
OMACUT_FUZZ_SEEDS=50 OMACUT_FUZZ_VIDEO=~/Videos/some-recording.mp4 build/omacut_tests qmlTimelineViewDependsOnlyOnTheEdit
```

Set `OMACUT_TEST_ON_SCREEN=1` to watch the tests in real windows instead.

## Upstream updates

QuickCut keeps the upstream Git history. Fetch upstream changes and integrate them into your fork branch, then build and test on Linux before sharing them with another machine. The upstream URL is `https://github.com/omacom/omacut.git`. A shared fork remote is separate from upstream.

## License

MIT. See `LICENSE`.
