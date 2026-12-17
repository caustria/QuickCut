# Plan: `.qcut` as the project file extension

**Status: implemented.** QuickCut (Qt 6 / QML + C++, Windows and Linux)
uses `.qcut` as the default name for new editable projects.

## Behavior

| Action | Result |
| --- | --- |
| Save a new project (Ctrl+Shift+S) | Suggests `<video>.qcut` |
| Open (Ctrl+Alt+O or command line) | Accepts the current and compatibility extensions, ignoring case |
| Save an open project | Writes in place without changing the extension |
| Save Project As (Ctrl+Alt+Shift+S) | Suggests the current folder and base name with `.qcut`; a differently named copy leaves the original alone |
| Enter the compatibility extension in Save / Save As | Keeps it without silently changing the path |
| Enter a name with no extension | Windows adds `.qcut`; if the Linux file picker returns an extensionless name, QuickCut offers the `.qcut` name in a second dialog so you can confirm the exact destination |
| Enter an unsupported suffix | Shows an error and writes nothing |

**Compatibility:** QuickCut still opens and saves `.omacut` files shipped with
0.2.0 and earlier, without prompts or migration. Those older builds do not
recognize the new extension by name, so save a copy with the previous
extension or update both machines. Both extensions store the same version-1
JSON: `format` is always `"omacut"`, even in a `.qcut` file. Videos are
referenced, not copied or re-encoded.

## Implementation

- `projectfile` owns the default suffix, supported glob list, and
  case-insensitive path check. The backend checks both opening and saving
  after platform dialogs; startup uses the same check to route its
  argument. Project serialization is unchanged.
- Save As replaces only the last extension in the suggested name, retaining
  the directory, other dots, and the complete base name.
- The Windows picker advertises both types, defaults an extensionless save
  to `.qcut`, and validates the returned filename. MP4 behavior is unchanged.
- The Linux portal picker advertises both types with case-insensitive
  globs written as bracket pairs, because portal globs are case-sensitive.
  The backend supplies the Save dialog's suggested name. If the first
  response is still extensionless after any native defaults, QuickCut
  suggests `.qcut` in one follow-up dialog. Nothing is written until the selected path has a supported
  suffix and that exact path is confirmed.
- Keep scratch names, portal request tokens, CMake targets, test file names,
  and environment variables unchanged.

## Verification

- Check both extensions (including mixed case), rejection of unrelated
  extensions, default and dotted Save As names, and in-place saving.
- Save one edit under both names, compare JSON bytes, reopen and compare
  clips. Check that portable relative source paths can cross Windows and
  Linux.
- Open projects through the CLI on both OSes. Open a copy of the same bytes
  in QuickCut 0.2.0 using the compatibility name.
- Check the native Windows picker and Linux portal filters and Save As
  behavior. Run the Windows test script and Linux `bin/test`.
- Sweep the README, agent guide, review notes, project plans and next
  release notes so `.qcut` is the default name in instructions and examples.
  Only compatibility notes, the JSON value, upstream attribution, and
  unchanged internal identifiers need the previous name.

## Follow-ups, out of scope here

- **File associations:** Linux would need shared-mime-info registration and
  a desktop file `MimeType=`; Windows would need the installer or an opt-in
  script to register `.qcut`. Consider also registering the compatibility
  extension. Do not change a user's default handler without permission.
- **Drag and drop:** the drop path still opens videos, not projects.
- **Schema and internal names:** keep unchanged for existing integrations
  and cleanup. Do not republish 0.2.0 or mutate installed versions as part
  of this change.
