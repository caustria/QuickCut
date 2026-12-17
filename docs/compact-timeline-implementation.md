# Compact timeline implementation notes

This is the implementation companion to `docs/compact-timeline-plan.md` on
the planning branch. Footage remains the default; **C** switches views and
resets zoom, without writing a preference or editing the project.

- The staged handle reveals its reachable source range on press. A true split
  does not bump or reload its existing filmstrip.
- Dragging still moves the staged edge one for one. For an outer handle near a
  screen edge, the offset may put part of the reveal beyond the physical
  pointer range. While holding that handle, use **Home** on the left or
  **End** on the right to restore all reachable footage on that side. The
  hint shows the applicable key. The pointer is then re-anchored, so continued
  dragging adjusts from the restored edge instead of jumping back.
- Release closes the staging and keeps the usual one-gesture undo. The first
  version has no transition animation and does not add cut markers or change
  playback, export, or the project format.
