# Plan: clip selection, cut, delete and paste

Implementation brief for QuickCut (Qt 6 / QML + C++, Linux and Windows).
Base: `master` at `281d5a8` (tag `quickcut-v0.1.0`). Work on a new branch off
`master`, for example `feat/clip-cut-paste`. Don't commit this plan file.

## Goal

Make rearranging a multi-clip edit fast, from the keyboard plus modifier-clicks.

| Input | Today | After |
| --- | --- | --- |
| `X` | Removes the clip under the playhead | **Cut** the target clips (see "Target" below) to an in-app clipboard |
| `D`, `Delete`, `Backspace` | Delete/Backspace remove the clip; D unbound | **Remove** the target clips, clipboard untouched |
| `V` | (unbound) | **Paste after** the selection, or after the clip under the playhead |
| `Shift+V` | (unbound) | **Paste before** the selection, or before the clip under the playhead |
| `Ctrl`+click a clip | Moves the playhead | **Toggle** that clip in the selection |
| `Shift`+click a clip | Moves the playhead | **Select the range** from the anchor clip to this one |
| `Escape` | Closes overlays | Also **clears the selection** when no overlay is open |

**Target:** the selected clips if there is a selection, otherwise the clip
under the playhead. The target is always highlighted on the timeline, so what
`X`/`D` will act on is visible before pressing them.

Today there is no selection concept. A press on a clip always scrubs
(`EditBar.qml:511-529`), and modifiers are ignored.

## Decisions (defaults; change before handing off if wanted)

1. **In-app clipboard only**, no `QClipboard`. It behaves identically on Wayland,
   X11 and Windows. It holds an ordered list of `edit::Clip`.
2. **Cut/remove of several clips is one undo step.** Clips can be non-adjacent;
   the clipboard keeps them in timeline order.
3. **Paste inserts the clipboard as one contiguous block**, as one undo step.
   - `V`: after the **last** selected clip if there's a selection, else after
     the clip under the playhead (same placement as adding a video,
     `Timeline::addSource`).
   - `Shift+V`: before the **first** selected clip, else before the clip under
     the playhead. This is how a block goes to the very start.
4. **After a paste, the pasted block becomes the selection**, and the playhead
   moves to its first clip's start. `V` again then lands after that block
   (copies stay in order), and `X` immediately re-cuts it if it landed wrong.
5. **After a cut/remove, the playhead goes to the start of the clip that now
   sits where the first removed clip was** (or the edit's end). With no
   selection, keep today's behavior: the playhead stays where it is and
   `resync()` re-shows the frame.
6. **The clipboard persists after a paste** (paste again for another copy). It's
   cleared when the edit is replaced: a new video (`Timeline::reset`) or a
   project open (`Timeline::restore`). Adding a video doesn't clear it. Undo/redo
   don't touch it.
7. **The selection is cleared by any change to the clip list** (split, trim,
   move, join, remove, add, undo, redo, reset, restore), by a plain click, and
   by `Escape`. The exceptions are cut/remove, which clear it themselves, and
   paste, which sets it to the pasted block. Indices shift on edits, so
   remapping a stale selection isn't worth the risk.
8. **The edit can never end up empty.** If the target is every clip, cut and
   remove do nothing and show "Keep at least one clip.". The clipboard is left
   unchanged in that case.
9. **Modifier clicks only change the selection.** Ctrl/Shift+press doesn't move
   the playhead, start a scrub, start the hold-to-move timer, or start a handle
   trim (even on a handle). Ctrl/Shift+double-click doesn't split/join.
   Plain clicks, drags, handle trims, hold-to-move and the × behave exactly as
   today, and clear the selection.
10. **Out of scope** (follow-ups, don't build): copy without removing (`C`),
    keyboard-only selection (for example Shift+`[`/`]`), moving a selected block
    with `Alt+[`/`]` or by dragging, rubber-band selection. With a selection,
    `Alt+[`/`]` and drag-move keep acting on a single clip as today, and clear
    the selection like any edit.

## Where things live

- Clip model with undo: `src/timeline.h`, `src/timeline.cpp`. Shared by the real
  `Backend` and the QML tests' stand-in `ShortcutBackend`
  (`tests/omacut_tests.cpp:157`). Put the selection **and** the clipboard here,
  so both get them and the logic is unit-testable in C++.
- Every clip-list change goes through `Timeline::notifyClipsChanged()`
  (`apply`, `undo`, `redo`, `reset`, `restore`). That's the one place to clear
  the selection.
- Keyboard shortcuts: `src/Main.qml`. Current X/Delete/Backspace at line 403,
  `moveClipBy` at line 206 (model for repositioning the playhead), `showNotice`
  at line 61, Escape at ~line 548. After any edit,
  `Connections { target: win.timeline }` (line 752) calls `resync()`.
- Mouse handling: `src/EditBar.qml` `MouseArea { id: area }` (line 399):
  `hitTest` 444, `onPressed` 511, `onReleased` 531, `onDoubleClicked` 566. The
  clip delegate Repeater is at 296 and its accent frame at 321.
- Help overlay rows: `Main.qml` ~1166. Strings: `src/i18n/en.json` plus 49
  locales. Tests fail on unused en.json keys, on `qsTr` strings missing from
  en.json, and on locale keys en.json lacks. Plurals use the en.json
  `{"one": ..., "other": ...}` form with `qsTr("...%n...", "", n)`.

## Step 1: Timeline selection and clipboard (C++)

In `src/timeline.h` / `.cpp`:

**Selection**
- Add `QList<int> m_selection` (sorted, unique, valid indices) and
  `int m_anchor = -1`.
- `Q_PROPERTY(QList<int> selection READ selection NOTIFY selectionChanged)`.
  Use a separate `selectionChanged` signal. Don't emit `changed()` for
  selection-only changes: `changed` invalidates the clip-list cache, triggers
  `resync()`, and redraws.
- `Q_INVOKABLE void toggleSelected(int index, int implicitIndex)`: if the
  selection is empty, seed it with `implicitIndex` (the clip under the playhead,
  which is the visible target) when that index is valid. Then toggle `index`
  and set `m_anchor = index`. So Ctrl+clicking a second clip selects both the
  highlighted one and the clicked one.
- `Q_INVOKABLE void selectRange(int index, int implicitIndex)`: from
  `m_anchor` (or `implicitIndex` if there's no anchor) to `index` inclusive,
  this replaces the selection. Keep the anchor as is.
- `Q_INVOKABLE void clearSelection()`, plus `setSelection(QList<int>)` for
  internal use and tests (sanitize: sort, dedupe, drop out-of-range indices).
- `Q_INVOKABLE QList<int> targetsAt(double t) const`: the selection if
  non-empty, else `{clipAt(t)}` (empty if there are no clips).
- In `notifyClipsChanged()`, clear the selection and anchor, and emit
  `selectionChanged` if it wasn't already empty.

**Clipboard**
- Add `QList<edit::Clip> m_clipboard`,
  `Q_PROPERTY(int clipboardCount READ clipboardCount NOTIFY clipboardChanged)`.
- `Q_INVOKABLE bool cutClips(const QList<int> &indices)`: sanitize the indices.
  If they're empty or cover every clip, return false. Otherwise copy those clips
  in order to the clipboard, remove them in **one** `apply(next)`, emit
  `clipboardChanged`, and return true.
- `Q_INVOKABLE bool removeClips(const QList<int> &indices)`: the same without
  touching the clipboard. Keep `removeClip(int)`/`removeAt(double)` as they are
  (the × button and existing tests use them).
- `Q_INVOKABLE int paste(double t, bool before)`:
  - If the clipboard is empty or there are no clips, return -1.
  - Defensive check: if any clipboard clip's `source >= m_sourceDurations.size()`
    or doesn't fit inside its source duration, clear the clipboard, emit, and return -1.
  - Insertion index: with a selection, `before ? first : last + 1`. Without
    one, `before ? clipAt(t) : clipAt(t) + 1`.
  - Insert the whole block in **one** `apply(next)`. Then set the selection to
    the inserted indices (this must happen *after* `apply`, because
    `notifyClipsChanged` clears it). Return the first inserted index.
- `reset()`/`restore()`: also clear the clipboard and emit `clipboardChanged`
  if it was non-empty.

Don't change `edit::continues`, `edit::merged`, `moveEdge`, `layoutOf`, export
or the project format. Paste must not change how playback, export or trimming
treat neighbouring clips.

## Step 2: Shortcuts (QML, `src/Main.qml`)

Replace the shortcut at line 403 with the following. All use
`context: Qt.ApplicationShortcut`, `autoRepeat: false`, `enabled: win.editing`.
`win.editing` is false while a confirmation, help overlay, export quality
chooser, file dialog, probe or drag is active. That keeps dialog mnemonics
(K, O, C, Q, S, E) unambiguous, so don't widen it.

- `X`: `cutTargets()`
- `sequences: ["D", "Delete", "Backspace"]`: `removeTargets()`
- `V`: `pasteClips(false)`
- `Shift+V`: `pasteClips(true)`

Helpers, next to `moveClipBy`:

- `cutTargets()` / `removeTargets()`:
  - `var targets = timeline.targetsAt(editBar.playheadSec)`, and remember
    `hadSelection = timeline.selection.length > 0` and `first = targets[0]`.
  - Call `timeline.cutClips(targets)` / `timeline.removeClips(targets)`. If it
    returned false and `targets.length === timeline.clips.length`, call
    `showNotice(qsTr("Keep at least one clip."))`.
  - On success with `hadSelection`, call
    `seekTo(timeline.clipStart(Math.min(first, timeline.clips.length - 1)))`.
  - On a successful cut, `showNotice(qsTr("%n clip(s) cut. V pastes after, Shift+V before.", "", n))`.
- `pasteClips(before)`: if `timeline.clipboardCount === 0`, call
  `showNotice(qsTr("Nothing to paste. Press X to cut first."))`. Otherwise
  `var i = timeline.paste(editBar.playheadSec, before)`; if `i >= 0`,
  `seekTo(timeline.clipStart(i))`.
- Escape (~line 548): add a final `else if (timeline.selection.length) timeline.clearSelection()`,
  after the overlay branches so overlays still close first.

## Step 3: Modifier clicks (QML, `src/EditBar.qml`)

In `area.onPressed` (line 511), before any existing logic:

```
var mods = mouse.modifiers & (Qt.ControlModifier | Qt.ShiftModifier)
if (mods && root.durationSec > 0) {
    var hit = hitTest(mouse.x)   // a handle hit still names its clip
    if (hit.clip >= 0) {
        var implicit = root.timeline.clipAt(root.playheadSec)
        if (mods & Qt.ShiftModifier) root.timeline.selectRange(hit.clip, implicit)
        else root.timeline.toggleSelected(hit.clip, implicit)
    }
    mode = EditBar.Idle   // no scrub, no hold timer, no trim
    mouse.accepted = true
    return
}
```

- Make sure `onReleased` does nothing for this press (mode is `Idle`, and
  `scrubbed` is false, so it doesn't emit `scrubFinished`). Confirm `onCanceled`
  is harmless too.
- `onDoubleClicked` (line 566): return early if Ctrl or Shift is held.
- A plain press (no modifiers) on the track calls `root.timeline.clearSelection()`
  first, then runs the existing logic unchanged. That includes a press on the ×,
  handles, and empty track.
- Use `mouse.modifiers`, not `Qt.application.keyboardModifiers`.
  `mouse.modifiers` is accurate for synthesized test events and on both platforms.

## Step 4: Highlight the target (QML, `src/EditBar.qml`)

- Root properties, computed once rather than per delegate:
  - `readonly property int currentClip: durationSec > 0 ? timeline.clipAt(playheadSec) : -1`.
    It's an `int`, so delegates only re-evaluate when it actually changes.
    `playheadSec` updates every frame during playback.
  - `readonly property var selectedMap`: an object/array of bools built from
    `timeline.selection`. It only recomputes when the selection changes.
  - `readonly property bool hasSelection: timeline.selection.length > 0`
- In the clip delegate (line 296):
  `readonly property bool targeted: root.hasSelection ? root.selectedMap[index] === true : index === root.currentClip`.
- Look: in `EditBar.Idle` mode with more than one clip, targeted clips keep
  today's full accent frame, and other clips' frames drop to about 0.45 opacity
  (frame/handles only; leave the filmstrip at full strength). When there's an
  explicit selection, also give selected clips a subtle accent tint (for
  example a top or bottom 3px accent bar) so multi-select reads differently from
  "just the playhead's clip". With a single clip, or during Trim/Move, draw
  everything as today.
- **No `Behavior`/animations.** The pixel test compares the live editor to a
  fresh one frame by frame.
- Don't change sizes, positions, the playhead line, hit-testing, or the ×.

## Step 5: Help overlay, docs, strings

- The help overlay (`Main.qml` ~1166) replaces the single X row with compact rows:
  - `X` with `qsTr("Cut the clip or selection")`
  - `V / Shift V` with `qsTr("Paste after / before")`
  - `D` with `qsTr("Remove the clip")`. **Reuse this exact existing string**: it's
    translated in all 49 locales, and dropping it would force edits to every locale file.
  - `Ctrl / Shift click` with `qsTr("Select clips (Esc clears)")`
  - Widen the keys column if `Ctrl / Shift click` doesn't fit its 110px width.
- **The overlay must fit.** It's already long. Check it at the default 960x680
  and the minimum 640x460 window. If it overflows, switch the `Repeater` to two
  columns (for example a `Grid` with `columns: 2` of key/action pairs), not a
  scrolling view.
- `src/i18n/en.json`: add each new string. Don't add them to other locales; they
  fall back to English.
- `README.md`: rework the Hotkeys section. Replace "*X, Delete*: Remove..." with
  lines for X, D/Delete/Backspace, V, Shift+V, Escape. Add to the Editing
  section: Ctrl+click toggles a clip, Shift+click selects a range, and X/V move
  them anywhere. Also update the header comment at the top of `EditBar.qml`.

## Step 6: Tests (`tests/omacut_tests.cpp`)

**Update existing tests**

- `qmlKeysSplitAndRemoveClips` (declared line 434, body ~2735): its `X` press
  still removes (a cut removes), so add a check that `clipboardCount == 1`. Make
  the "last clip stays" check use `D`, and check that `X` on the last clip
  changes neither the clips nor the clipboard.
- `qmlExportQualityBlocksEditingKeys` (~1145) and `qmlHelpOverlayBlocksEditingKeys`
  (~3413): also press `D`, `V`, `Shift+V` (with a filled clipboard) and Escape
  where relevant, and assert nothing changed. Include the
  `setFileDialogOpen(true)` case. Also Ctrl+click a clip while the help overlay
  is up: the selection must stay empty (the overlay covers the bar).

**Timeline unit tests (new)**

- `toggleSelected` seeds the selection with the implicit clip, toggles it, and
  sets the anchor. `selectRange` works forward and backward, with and without an
  anchor. `setSelection` sanitizes its input.
- The selection is cleared by split, setClip, moveClip, joinClips, removeClip,
  addSource, undo, redo, reset and restore, and `selectionChanged` fires.
- `cutClips` on non-adjacent indices: the right clips leave, the clipboard keeps
  timeline order, it's one undo step, undo restores them all, and the clipboard
  survives the undo.
- `cutClips`/`removeClips` covering every clip return false, and nothing changes.
- `paste` after/before the playhead's clip, after/before a selection, and at the
  end. It's one undo step, the selection equals the pasted block, the return
  value is the first index, and pasting twice keeps the copies in order. An
  empty clipboard returns -1. Invalid source indices are refused.
- `reset`/`restore` clear the clipboard. `addSource` doesn't.

**QML interaction tests (new)**, using `ShortcutBackend` + `showEditor` as in
`qmlKeysSplitAndRemoveClips`. Find clip centers from the bar's `positions` and
`xForTime`.

- Split a 20 s placeholder into 5 clips. `QTest::mouseClick(..., Qt::ControlModifier, ...)`
  on clips 1 and 3 selects {playhead clip, 1, 3}. Check `playheadSec` didn't
  move and no scrub happened. Ctrl+click clip 1 again deselects it.
- Shift+click selects a range from the anchor. A plain click clears the
  selection and moves the playhead as before.
- Ctrl+click on a handle selects; it doesn't trim (the clips are unchanged).
  Ctrl+double-click doesn't split.
- Select 2 non-adjacent clips, press `X`, put the playhead in the last clip,
  press `V`: check the order, that the selection is the pasted pair, and that the
  playhead is at the pair's start. Then `Shift+V` with the playhead in clip 0
  puts another copy at the very start. `Ctrl+Z` steps back one paste or cut at a time.
- With the selection covering all clips, `X` and `D` change nothing and show
  the notice.
- `Escape` clears the selection when no overlay is open, and closes the overlay
  first when one is.
- `Delete`/`Backspace` remove the target without touching the clipboard.

**Export and project round trip (new)**, Backend with `FakeFilePicker` as in the
existing project tests: cut two clips, paste them twice so footage repeats, save
the project, reopen it, and compare the clips. Then export and compare the probed
duration with the sum of the clips.

**Randomized pixel test** `qmlTimelineViewDependsOnlyOnTheEdit` (~4856):

- Raise `random.bounded(15)` (line 4883). Add picks for: Ctrl+click and
  Shift+click on a random clip (through real mouse events on the bar), `X`, `D`,
  `V`, `Shift+V` at a random playhead, and `Escape`.
- The fresh editor must get the same selection, or the highlight differs. Next
  to the existing `fresh.bar->setProperty("playheadSec", ...)`, add
  `fresh.backend.timeline.setSelection(timeline.selection())`.
- `V`/`Shift+V` and selection cuts move the playhead on purpose. Skip the
  "playhead stays on its frame" check for those, and assert decisions 4 and 5 instead.
- Heads-up: the invariant "No clip runs into the footage of the next one picking
  up later in the same video" (~line 5042) encodes a *handle-drag* rule. A paste
  can legitimately put a 3-5 s piece right after a 0-20 s clip of the same video,
  and layout, playback and export treat that correctly as "starts the video
  over". If that invariant fires only after a paste, narrow it (for example,
  exempt pairs where the second clip doesn't carry on from the first). Don't
  change paste. If it fires for anything else, it's a real bug: stop and report it.

## Step 7: Verify on both platforms

- **Linux** (CI is Arch only, `.github/workflows/test.yml`): `bin/build && bin/test`.
  Every test must pass with no new QML warnings (any QML warning fails a test).
  Run the fuzz test longer once, as `README.md` describes.
- **Windows** (not in CI): from an x64 VS Developer PowerShell,
  `.\bin\build-windows.ps1 -QtRoot C:\Qt\6.10.3\msvc2022_64 -FFmpegBin <ffmpeg\bin> -Test -Deploy`,
  then a manual pass in `build/Windows-App/quickcut.exe`.
- Everything here is platform-neutral Qt (`Shortcut`, `MouseArea` modifiers,
  `Timeline`), so no `#ifdef` should be needed. If you add one, say why.
  `Qt.ControlModifier` is Ctrl on both Linux and Windows.

**Manual checklist (both OSes)**

1. Split a video into 5 clips. The clip under the playhead is highlighted, and
   the highlight follows playback and arrow keys smoothly.
2. Ctrl+click clips 2 and 4: three clips are highlighted (the playhead's clip
   plus 2 and 4) and the playhead didn't move. Shift+click selects a range. A
   plain click clears the selection and scrubs as before.
3. `X`: the selection leaves in one step. Move to the last clip and press `V`:
   the block lands after it, stays selected, and the playhead is at its start.
   `Shift+V` at the first clip puts a copy at the very start.
4. `Ctrl+Z`/`Ctrl+Shift+Z` step one cut/paste at a time.
5. `D`/`Delete`/`Backspace` remove the target and don't change what `V` pastes.
   Selecting every clip and pressing `X`/`D` shows "Keep at least one clip.".
6. Handle trims, hold-to-move, the ×, double-click split/join and zoom all work
   as before, with and without a selection (they clear it).
7. With the help overlay, export quality chooser, a file dialog, or a
   confirmation up, X/D/V/Shift+V/Ctrl+click do nothing, and the dialogs' letter
   keys still work.
8. Add a second video, cut clips from both videos, and paste them interleaved.
   Play through every join, export, and check the order. Save the project,
   reopen it, and check the duplicates survive.
9. Open another video, then press `V`: "Nothing to paste".
10. With ~30 clips, playback stays smooth and the help overlay fits the window.

## Regression guardrails

- Leave `S`, `Alt+[`/`]`, `[`/`]`, `Ctrl+Space`, `Ctrl+Shift+Space`, `Z`, `F`,
  the number keys, arrows, and all `Ctrl+...` shortcuts alone.
- No modifier-free mouse behavior changes beyond clearing the selection.
- Don't touch `edit.h`/`edit.cpp`, `moveEdge`, `layoutOf`, `ffmpeg.cpp`, or
  `projectfile.cpp`. Selection and clipboard are session-only and never saved.
- Keep `removeClip`/`removeAt` as they are (the × button and existing tests use them).
- No animations on the highlight. No per-delegate `clipAt` or `indexOf` calls.
- Commit only when asked, and don't add `Co-Authored-By` lines.
