# QuickCut verification notes

QuickCut is a maintained fork of [OmaCut](https://github.com/omacom/omacut).
It keeps the existing MP4 export workflow and adds versioned `.qcut`
project saves; `.omacut` projects from 0.2.0 still open and save in place.
Projects store source references and cuts, not footage or undo history. See
the README for the Windows build and synced-folder layout.

## Regression tests

- Portable projects: save, move, reopen and re-export a generated two-source
  project with nested Unicode media; reject escaping relative paths and
  foreign absolute paths. Windows tests cover mismatched input casing,
  nested long paths, different drives and missing case-sensitive media.
- Windows export: verify keyboard isolation and quality selection, the
  filter-file path on a 120-cut edit, output audio and duration, and cleanup
  after cancellation. A sharing-locked destination keeps its old bytes and
  the encoded MP4 survives, including when a sibling recovery name is taken.
- Deployment: stage a fresh Windows build and check FFmpeg with the
  development PATH removed. Only delete a superseded deployment when its
  contents match its generated inventory. Keep modified deployments intact.

Run `bin/test` on Linux and `bin/build-windows.ps1 -Test` on Windows with the
arguments in the README. The tests generate their own media by default.
For a real cross-OS exchange, set `QUICKCUT_EXCHANGE_INPUT` and
`QUICKCUT_EXCHANGE_OUTPUT` to paths in the same folder, run
`portableProjectExchange` on one platform, and then move that folder and
use its output as the input on the other. A fixture has two sources and
three clips. With `QUICKCUT_EXCHANGE_EDIT=1`, the test changes the middle
clip to 0.15–0.75 seconds before saving.

For desktop smoke testing, use disposable footage: open an edit, choose a
quality and cancel the Save dialog, resume editing, and export to a new
MP4. On a Linux desktop also check the installed system portal; the automated
D-Bus test uses a fake portal in its own private test session.

The full Debian 13 / Qt 6.8 suite passed with 118 cases and three
Windows-only skips. A separate project exchange passed on Windows, then
Linux (editing the middle trim), then Windows again (reopening and exporting).

## Performance scope

On generated Linux H.264 fixtures using four logical CPUs, the thumbnail
thread limits reduced median batch time from 648 to 430 ms and summed peak
RSS from 292 to 150 MiB with byte-identical JPEGs. One Windows fixture did not
show a speedup from the same cap. In the low-core Linux large-export tests,
the decoder budgets reduced peak RSS by 17–28% with byte-identical exports.
Neither measurement is a whole-app speedup. Windows file-based filter
graphs avoid the process command-length cap without changing encoder
settings, and project path checks run on save or open, not during playback.
