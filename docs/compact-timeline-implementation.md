# Compact timeline implementation notes

This accompanies the [implemented compact timeline plan](compact-timeline-plan.md).
Compact is the default on each launch. **C** switches to footage view and
back, resetting zoom without writing a preference or editing the project.

- The staged handle reveals its reachable source range on press. A true split
  does not bump or reload its existing filmstrip.
- A drag uses normal one-to-one motion where the pointer has enough room. If
  the full reveal would be out of reach, motion outward from the initial grab
  is scaled so the bar edge reaches the clip's full restore limit. Motion
  inward from the grab still uses the normal scale. Zoomed drags stay
  one-to-one in both directions for fine adjustment.
- While holding a staged handle, **Home** on the left or **End** on the right
  restores all reachable footage on that side. Continued dragging adjusts from
  that restored edge.
- Release closes the staging and keeps the usual one-gesture undo. The first
  version has no transition animation and does not add cut markers or change
  playback, export, or the project format.
