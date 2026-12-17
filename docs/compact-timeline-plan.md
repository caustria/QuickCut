# Implemented plan: compact timeline with staged handle drags

This records the initial implementation. Compact is now the default on launch;
see [Compact timeline implementation](compact-timeline-implementation.md)
for the current interaction and later refinements.

Implementation brief for QuickCut (Qt 6 / QML + C++, Linux and Windows).
Base: `master` at `ad84746`. Work on a new branch off `master`, for example
`feat/compact-timeline`. This plan is in the repo; update it if the design changes.

## Goal

Add a **compact** timeline view where the kept clips sit back to back with no
dimmed footage between them. A handle drag is **staged**:

1. **Press a handle.** That side of the clip "bumps out". The footage the clip
   could grow back into appears, greyed, between the handle and the
   neighbouring clips. The neighbours on that side shift outward to make room.
   The other side of the clip doesn't move.
2. **Drag.** The handle trims into, or back out of, the greyed footage, as
   footage mode does today.
3. **Release.** The greyed footage disappears and the bar closes back up to
   compact.

| | Footage view (today) | Compact view (new) |
| --- | --- | --- |
| Idle bar | Each video laid out whole; cut footage dimmed between clips | Clips touching, in play order; no cut footage shown |
| Bar length | End of the last clip's video (`footageEnd`) | The edit's length (`timeline.duration`) |
| Press a handle | Nothing moves | That side bumps out to show the reachable footage, greyed |
| Drag | Edge moves over the dimmed footage | Same, over the bumped-out footage |
| Release | Nothing else moves | The bump closes; later clips shift; the bar rescales to the new length |

Accepted for now (from the request): with every clip touching, boundaries are
hard to see, and there's no marker for where footage was removed.

## Decisions (defaults; change before handing off if wanted)

1. **Compact is a view toggle, not a replacement.** The footage view stays
   the default in the first version, so its tests and behaviour stay as they
   are. Making compact the default later is a one-line change.
2. **Toggle with `C`.** It's free (the single letters in use are Z, F, S, X,
   D, V and Q). Toggling zooms back out, because a zoom range is stored in
   bar positions and those differ between the two views.
3. **Session-only.** QuickCut has no preference storage today (no
   `QSettings`). A view preference doesn't belong in the project file, which
   external tools also read and which rejects any version other than 1. So
   the choice isn't saved anywhere for now. Saving it with `QSettings` can be
   a follow-up.
4. **Staging starts on press,** as requested. A plain click on a handle
   briefly shows and hides the bump. Double-click-to-join never flickers: the
   handles on the line between two split pieces have nothing to reveal (see
   "What gets revealed").
5. **No animation in the first version.** The bump appears and closes
   instantly. The pixel-comparison fuzz test is much simpler that way.
   Animation is an optional last step.
6. **Data and edit logic don't change.** `Timeline` (`timeline.cpp`) already
   stores clips back to back, and `moveEdge` already clamps a handle to the
   footage it can reach. All of this work is in `EditBar.qml`, plus small
   additions to `Main.qml`.

## How it works today (what the plan builds on)

- `Timeline::clipList()` gives each clip `{source, in, out, start, end}`, with
  `start`/`end` back to back along the edit (`timeline.cpp:9-26`). Playback,
  export, keyboard trims (`Ctrl+Space`), cut/paste and save all use that time
  and don't depend on the bar.
- `EditBar.qml` maps edit time to bar position through a small set of
  functions:
  - `layoutOf(list)` (66-76): where each clip sits, as `{start, end, origin,
    source}` in "track seconds". `origin` is where the clip's video would
    start on the bar.
  - `trackTime` / `sequenceTime` (220-230): edit time to bar position, and back.
  - `footageEnd` (84): the bar's length when not zoomed.
  - `positions` (154-174): what is actually drawn. In Trim mode it is
    `area.frozen` (the layout taken at press), with the dragged clip drawn
    from its frozen `origin` plus its live `in`/`out`. So only the dragged
    edge moves, and its frames hold still.
  - `runs` / `cuts` (183-207): one filmstrip per video stretch, with the cut
    footage dimmed on top.
  - `viewport` (113-126): the visible window and its scale. During a trim it
    holds the length it had at press.
- Commit `2969d73` replaced an older compact (back-to-back) bar with the
  footage view. Its diff is a useful reference for compact Move mode and
  per-clip filmstrips. That older bar had no staging: a trim stretched over
  the neighbours.

The trim pipeline already does most of what staging needs. If `frozen` is a
*staged* layout (compact, with a gap opened next to the dragged edge),
`positions`, `moveEdge(..., free - frozen[i].origin)` and the playhead/hint
placement all work without changes. The new work is: building the staged
layout, choosing the staged view, and drawing the greyed reveal.

## Design

### Compact layout

`layoutOf(list)` in compact mode places clip `j` at the running total of the
lengths before it:

```
start_j  = sum of (out - in) for clips before j
end_j    = start_j + (out_j - in_j)
origin_j = start_j - in_j
```

Compute it from `in`/`out`, not from `clip.start`. Move mode calls
`layoutOf(order)` with a reordered list whose `start` values are out of date.

With this layout `trackTime` and `sequenceTime` simply return their input, so
scrubbing, split, join, the playhead, `revealClips`, `settleView`,
`toggleZoom` and `moveTarget` keep working without changes.

Rename `footageEnd` to `trackEnd` (or add one): in compact mode it is the sum
of the clip lengths. Use it in `viewport`, `toggleZoom` and Move mode's clamp
(line 169).

### What gets revealed

Press on clip `i`. The reachable source range matches `moveEdge`'s own clamp
(`timeline.cpp:163-180`), so the greyed area is exactly where the handle can
go:

- **Left handle:** source `[lo, in_i]`, where `lo = prev.out` if the clip
  before carries on from it (same source, later in the video, within 1 ms),
  else `0`.
- **Right handle:** source `[out_i, hi]`, where `hi = next.in` if the next
  clip carries on from this one, else the source's length.

`revealLen = in_i - lo` (left) or `hi - out_i` (right). It can be 0: the clip
already starts at its video's start, or it touches a piece of the same take.
The two handles on a split line always get 0, so join never bumps. With 0,
staging changes nothing on screen.

### Staged layout (track seconds)

Start from the compact layout and open a gap of `revealLen` next to the
pressed edge:

- **Left handle:** clips before `i` stay put. Clip `i` and everything after
  shift by `+revealLen`. The reveal spans `[C_i, C_i + revealLen]`, where
  `C_i` is clip `i`'s compact start.
- **Right handle:** clips up to `i` stay put. Everything after `i` shifts by
  `+revealLen`. The reveal spans `[C_i + len_i, C_i + len_i + revealLen]`.

Each shifted clip's `origin` shifts by the same amount. Clip `i`'s origin
lines its source up with the reveal: the reveal is that clip's own footage, so
`origin_i + lo` (left) or `origin_i + out_i` (right) is where the reveal
starts.

Store this as `area.frozen` at press. Also store `area.reveal = { source,
origin, from, to }` (source seconds) for drawing.

### Staged view (what's on screen during the drag)

The pressed edge should stay under the pointer. Only the bumped side should
move. Let:

- `base` = `pxPerSec` at press (compact scale, or the zoom's scale)
- `edgeX` = the pressed edge's x on screen at press
- `E` = the pressed edge's position in the staged layout
- `space` = `edgeX` (left handle) or `width - edgeX` (right handle)

**Zoomed:** keep the zoom's scale (`s = base`) and anchor `E` at `edgeX`. A
long reveal runs off the bar, as cut footage outside a zoom does today. This
keeps zoom useful for fine trims.

**Not zoomed:** fit the reveal into the space on its side, never zooming in:

```
revealPx = min(revealLen * base, max(space, 0.4 * width))
s        = revealPx / revealLen            // <= base
anchorX  = left ? max(edgeX, revealPx) : min(edgeX, width - revealPx)
```

- Usual case: the reveal fits at the current scale (`s = base`,
  `anchorX = edgeX`). Nothing on the other side moves, and the neighbours on
  the bumped side slide outward, partly off the bar.
- Long reveal: the bar zooms out around the pressed edge, so all the reachable
  footage is in reach.
- Handle near the bar's end (for example the first clip's left handle, where
  `space` is about 0): the edge moves inward so the reveal gets at least 40%
  of the bar. The drag then applies an offset (`anchorX - edgeX`) so the
  pointer still moves the handle one-for-one. This is the same idea as Move
  mode's `grabOffset`.

The view is `{ start: E - anchorX / s, len: width / s }`. Freeze it at press,
as `viewport` already freezes the trim length today. Feed it into `viewport`
when `trimming && compact`. `windowStart` may be negative; `filmOf` already
clamps to the view. The 0.4 is a starting value to tune.

### Drawing

- **Idle and Move in compact mode:** no `runs`, no `cuts`. Every clip draws
  its own `Film`, as clips already do in Move mode (line 352).
- **Staged trim:** one run covering the reveal plus the dragged clip's
  footage (`[origin + lo, origin + out]` for left, `[origin + in, origin + hi]`
  for right), and one greyed `cut` over the part of that run outside the clip's
  live `in`/`out`. Hide the dragged clip's own `Film` while staged, so the run
  is the only strip under it. Frames that a drag uncovers are then already
  laid out, and nothing reloads mid-drag.
- **Generalise `runs`.** Give each run a `from` (where its strip starts on the
  bar) instead of assuming it starts at `origin`. In the footage view
  `from = origin`, so nothing changes there. In a staged compact trim
  `from = origin + lo` (left) or `origin + in` (right). Update the run
  delegate's `x` and `filmOf` call, and the `cuts` loop's starting point, to
  use it.
- **First-frame bleed.** In compact mode a clip's first frame slot can start
  before its `in` and show removed footage, now that no dimmed cut sits under
  it. Clamp the per-clip frame time to the clip's `in`, as the pre-`2969d73`
  bar did (`Math.max(time, in)`). Add a `minTime` to `Film`, defaulting to
  `-Infinity`.

### Pointer handling (`area`)

- **Press on a handle (compact):** build the staged layout and view as above.
  Set `frozen`, `reveal`, the staged view and the drag offset. Compute
  `dragStartPlayhead` against the staged layout, not `trackTime` (which uses
  the compact layout). Add a helper that maps an edit time through a given
  positions list. Everything else stays as it is (`beginGesture`, `scrubClip`).
- **Drag:** `free = windowStart + (mouse.x + offset) / s`, then the existing
  `moveEdge(clipIndex, leftEdge, snap(free) - frozen[clipIndex].origin)`.
- **Snap:** the existing snap targets are the other clips' frozen edges and the
  playhead. On the bumped side, the neighbour's edge sits at the far end of the
  reveal, so "restore all of it" already snaps. Also add the pressed edge's
  own starting position, so it's easy to drop the handle back where it was.
- **Release / cancel / double-click:** unchanged. Staging is derived from
  `mode === Trim`, so going back to Idle closes the bump. Release already sets
  the playhead from `clipStart(clipIndex)` and calls `settleView()`.
- **Playhead visibility** (line 392-393) checks `trackTime(playheadSec)`
  against the window. In a staged trim the window is in staged positions, so
  skip that check in Trim mode. The playhead is drawn at the dragged edge then
  anyway.

### What the person sees on release

The bar returns to the compact layout at the compact (or zoomed) scale. That
behaviour follows from "return to compact":

- **Right-handle trim:** the clip's start and everything before it stay put.
  The later clips close up against the new end. The bar rescales, because the
  edit's length changed.
- **Left-handle trim:** the clips before stay put, so the clip's start returns
  to where it was pressed. The clip grows or shrinks on its right, and the
  later clips shift.
- **Zoomed:** `zoomRange` is frozen, so after a trim the content under the
  zoom shifts by the length change. `settleView()` zooms out if no clip is
  left in view. A possible refinement is to shift `zoomRange` so the trimmed
  clip's unchanged edge stays still.

## Implementation steps

Each step leaves the app working, so it can be built and checked in order.

1. **Toggle and compact layout.**
   - `EditBar.qml`: add `property bool compact`. Add the compact branch of
     `layoutOf`, and `trackEnd`. Turn `runs`/`cuts` off when compact. Give
     every clip its own `Film` (with `minTime`) when compact.
   - `Main.qml`:
     - Add `property bool compactTimeline: false` and bind it to the bar.
     - Add a `Shortcut` on `C` (`enabled: win.editing`) that flips it and
       sets `editBar.zoomed = false`.
     - Add a status-line tag next to "zoomed".
     - Add a hotkey overlay row (`{ keys: "C", action: qsTr("Compact
       timeline") }`).
   - `src/i18n/en.json`: add `"compact"` and `"Compact timeline"`.
     `catalogsMatchTheCode` requires every `qsTr` string in `en.json`. Other
     catalogs fall back to English, so they can be filled in later.
   - At this point, trimming in compact mode draws the clip over its
     neighbour, like the old bar.
2. **Staged layout and view.** Add the reveal range, `stagedLayout(i, left)`,
   the staged view, the drag offset, and the `viewport` branch. Compute
   `dragStartPlayhead` against the staged layout. Skip the playhead-visibility
   check in Trim mode.
3. **Reveal drawing.** Add `from` to `runs` and make the generalised
   `runs`/`cuts` produce the staged run and greyed cut. Hide the dragged
   clip's own film while staged.
4. **Snap and polish.** Add the pressed edge's starting position as a snap
   target. Check the hint tooltip and the × button during staging (the ×
   already hides outside Idle).
5. **Docs.** Add the `C` hotkey to the README, and one sentence on the compact
   view and how handle drags bump out.
6. **Optional: animation.** Animate the bump opening and closing (about 120
   ms) with an `animate` property that tests turn off.

## Tests (`tests/omacut_tests.cpp`)

Existing footage-view tests stay unchanged, because compact is off by default:
`qmlTrimKeepsTheTimelineScale`, `qmlTrackRefitsAfterRemovingClips`,
`qmlSplitPiecesTrimApart`, `qmlMovingAPieceKeepsTheCut`,
`qmlTimelineViewDependsOnlyOnTheEdit`. New tests, modelled on
`qmlSplitPiecesTrimApart` (real mouse press/move/release on the bar) and
using `clipPlace`, `itemsNamed(editBar, "cut")` and the `positions` and
`windowStart`/`windowEnd` properties:

1. **`qmlCompactTimelineClosesGaps`.** Split a 20 s clip and trim the pieces
   apart with `timeline.setClip`. In compact mode, the clips touch, no `cut`
   items exist, and `windowEnd` equals `timeline.duration`. Toggling back
   restores the footage layout. `C` toggles the view and zooms out.
2. **`qmlCompactHandleBumpsOutOnPress`.** Press a right handle without
   moving. The clips after it have shifted right by the reveal width (in
   pixels at the staged scale), the clips before haven't moved, one `cut`
   covers the reveal, and the pressed edge's x is unchanged. Release, and the
   layout equals the compact layout again. Then the same for a left handle.
3. **`qmlCompactDragRestoresFootage`.** Trim a clip's start to 5 s, then
   press its left handle and drag into the reveal. The clip's `in` goes down,
   and on release the clips touch again.
4. **`qmlCompactSplitLineDoesNotBump`.** Press either handle on a split line.
   Nothing shifts, and double-click still joins.
5. **`qmlCompactEdgeHandleMakesRoom`.** Press the first clip's left handle
   (with `in > 0`): the edge moves inward so the reveal is at least 40% of the
   bar, and a drag of N px moves the edge N px. Same for the last clip's
   right handle.
6. **`qmlCompactZoomedKeepsScale`.** Zoom (`Z`), press a handle whose reveal
   is longer than the view, and check that `pxPerSec` is unchanged.
7. **Fuzz.** Add a compact row to
   `qmlTimelineViewDependsOnlyOnTheEdit_data` that turns compact on before the
   random edits. Keep "matches a fresh editor down to the pixel", "covered end
   to end", and "nothing in the filmstrip reloads or moves during a drag" (the
   staged view is frozen from press to release). Skip "trimming a clip shorter
   moves no other clip" for that row, since compact closes up on release.
   Check that it still holds *during* the drag on the side that didn't bump.

Run `bin/test` (Linux) and the Windows build script as for previous releases,
and do a manual pass with a long real recording to tune the 0.4 reveal share.

## Edge cases to check

- A reveal of 0 (clip at its video's start, or touching a piece of the same
  take): staging does nothing, and the trim only shrinks.
- A source much longer than the edit (a 5 s clip from a 1 h video): not
  zoomed, the bar zooms out around the edge. Zoomed, the reveal runs off the
  bar.
- One clip in the edit: both handles bump. There are no neighbours to shift.
- A clip from a reordered later section of the same video (the clip before is
  later in the source): `lo = 0`, and the reveal shows footage the other clip
  also uses. `moveEdge` already allows that overlap.
- A press while a probe or overlay is open: the bar is disabled. No change.
- Playback during a drag: already blocked by `interacting`.
- Very short clips (under 4 px wide in compact mode): handle hit-testing
  already shares the width (`hitTest`). Check that the edge picked between two
  touching clips is the expected one, since the two sides now behave
  differently.

## Out of scope

- Markers at real cuts, or other ways of telling cuts from splits (accepted
  for now; `timeline.continues(i)` can drive one later).
- Saving the view choice (`QSettings` follow-up).
- Making compact the default.
- Translations of the two new strings beyond English.

## Open questions

1. Should compact be the default once it has been tried?
2. Is 40% the right minimum share of the bar for a reveal at the bar's end?
3. After a left-handle trim the clip's start jumps back to where it was
   pressed. Is that acceptable, or should the release keep the dragged edge
   under the pointer (only possible while zoomed, by shifting `zoomRange`)?
