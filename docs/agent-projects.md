# Let an agent build your edit

A QuickCut project is a small JSON file: the videos to use, and the clips to
play from them, in order. Nothing about it needs the app, so a coding agent
(Claude Code, Codex, Cursor, or a script you wrote) can write one before you
ever open QuickCut. Tell the agent what you want, for example "put the intro
first, drop the false starts, keep each answer under a minute", and it writes
a `.qcut` file. Open that file, and your footage is already in order and
roughly cut. You do the fine trimming by hand, then export.

```
your footage  ──>  agent writes edit.qcut  ──>  quickcut edit.qcut  ──>  trim, Ctrl+S
```

The file stores references and timestamps only. The agent never touches or
re-encodes your footage, and it can't damage it.

## The workflow

1. **Put the project file and the footage in one folder.** Keep the videos
   beside the project file or in a subfolder such as `media/`. Then the
   project can use short relative paths and still work after you move the
   folder or open it on another computer.
2. **Ask the agent for the edit.** Point it at this page and the folder, and
   describe what to keep, what to drop, and the order. The
   [prompt below](#a-prompt-to-start-from) is a good place to start.
3. **Open it.** Run `quickcut edit.qcut` (on Windows,
   `quickcut.exe edit.qcut`), or press **Ctrl+Alt+O** in QuickCut and pick
   the file.
4. **Finish it by hand.** Trim, split, reorder and remove clips as usual. Then
   **Ctrl+Shift+S** saves your changes back into the same file, and
   **Ctrl+S** exports the MP4.

The format QuickCut saves is the format the agent writes, so the edit can go
back and forth: after you save, the agent can read your version and keep
working from it. QuickCut doesn't reload a file that changes on disk. Reopen
it with **Ctrl+Alt+O** after the agent rewrites it, and save your own changes
first, so neither of you overwrites the other.

## The file format

```json
{
  "format": "omacut",
  "version": 1,
  "sources": [
    "media/interview.mp4",
    "media/b-roll.mov"
  ],
  "clips": [
    { "source": 0, "in": 12.5,  "out": 48.0 },
    { "source": 1, "in": 0.0,   "out": 6.25 },
    { "source": 0, "in": 95.2,  "out": 140.75 }
  ]
}
```

This plays seconds 12.5–48 of the interview, then the first 6.25 seconds of
the b-roll, then seconds 95.2–140.75 of the interview.

| Field | Meaning |
| --- | --- |
| `format` | Always the string `"omacut"`, even in a `.qcut` file. |
| `version` | Always the number `1`. |
| `sources` | Paths to the videos, one entry per file. |
| `clips` | The edit, in playback order. Each clip plays one range of one source. |
| `clips[].source` | Which video the clip comes from: a whole-number index into `sources`, counting from 0. |
| `clips[].in`, `clips[].out` | Where the clip starts and ends, in seconds from the start of that video, as a video player shows it. Decimals are fine. |

### Rules QuickCut checks when it opens the file

If any rule fails, QuickCut shows an error and keeps whatever you had open.

- There must be at least one source and at least one clip.
- `in` must be 0 or more, `out` must be greater than `in`, and `out` must not
  run past the end of the video.
  - QuickCut takes a video's length from its first video stream, falling back
    to the container's. Use the same value: see
    [Getting the timings](#getting-the-timings).
- Every source must exist and be a video ffmpeg can read, even if no clip uses
  it. Leave unused files out of `sources`.
- Clips can come from any source in any order, overlap each other, and use the
  same footage more than once.
- **Relative paths** are resolved from the project file's folder. Use forward
  slashes and stay inside that folder: `media/a.mp4` works, but
  `../a.mp4` doesn't.
  - On Windows, a relative path must match the capitalization on disk exactly.
- **Absolute paths** work too, but only on the system they were written for:
  `/home/me/a.mp4` on Linux, `C:/Users/me/a.mp4` on Windows. Network paths
  like `//server/share` aren't accepted.
- Write the project as `.qcut` and keep it under 4 MB. Older `.omacut` files still open and save in place, with the same JSON. QuickCut 0.2.0 and earlier only recognize the older extension by name.

When QuickCut saves the file, it changes the paths of videos inside the
project folder to relative ones. It doesn't store the playhead, zoom,
selection, clipboard or undo history.

## Getting the timings

The length of each video, as QuickCut measures it:

```bash
ffprobe -v error -select_streams v:0 -show_entries stream=duration:format=duration -of json video.mp4
```

Use `streams[0].duration` if it's there, otherwise `format.duration`. Keep
every `out` at or below it.

Ways an agent can choose cut points:

- **From your instructions:** "the first 30 seconds of each clip", "b-roll
  between every answer", "order the takes by filename".
- **From what's said in the footage:** a speech-to-text tool with timestamps,
  such as Whisper, gives the start and end time of every line. The agent can
  then keep the lines you asked for, drop false starts and repeated takes, and
  put the answers in your order.
- **From silence:** ffmpeg prints where the audio goes quiet, which is a quick
  way to cut dead air:

  ```bash
  ffmpeg -hide_banner -i video.mp4 -af silencedetect=noise=-35dB:d=0.6 -f null - 2>&1 | grep silence_
  ```

- **From scene changes:** ffmpeg can also find hard cuts, which helps split
  long screen recordings or camera dumps into pieces:

  ```bash
  ffmpeg -hide_banner -i video.mp4 -vf "select='gt(scene,0.3)',showinfo" -f null - 2>&1 | grep pts_time
  ```

Leave a little room around speech, for example 0.2 seconds before and after
each line. Trimming a clip shorter in QuickCut is easier than recovering a
word that was cut off.

## A prompt to start from

Paste this into your agent and replace the last paragraph with what you want.

```text
Write a QuickCut project file for the videos in this folder. The format is
documented at https://github.com/caustria/QuickCut/blob/master/docs/agent-projects.md.
Follow it exactly:

- Save the result as edit.qcut in this folder, as JSON with "format":
  "omacut", "version": 1, "sources" and "clips".
- Use relative paths with forward slashes for the sources, and list only the
  videos the clips use.
- Get each video's length with ffprobe (first video stream, else the container)
  and keep every clip's "out" at or below it, with "in" less than "out".
- Put the clips in the order they should play.
- Don't modify, move, or re-encode any video.
- When you're done, list each clip with its source file and times, and say why
  you cut where you did.

What I want: <describe the order, what to keep, what to cut>
```

## If QuickCut won't open the file

| Message | Fix |
| --- | --- |
| Invalid or unsupported QuickCut project. | The JSON doesn't parse, or `format`, `version`, `sources` or `clips` is missing or misspelled. |
| Invalid clip in project. | A clip is missing `source`, `in` or `out`, or `source` isn't a whole number. |
| Invalid source or trim range in project. | There are no sources or no clips, `source` is out of range, `in` is negative, or `out` isn't greater than `in`. |
| A project clip extends past the end of … | `out` is longer than the video. Measure it with the ffprobe command above. |
| Missing project video: … | The path is wrong, or the file isn't beside the project where the path says. |
| Could not open project video … | ffmpeg can't read that file, or it has no video stream. |
| A relative source leaves the project folder: … | Move the video into the project folder, or use an absolute path. |
| A source uses a path from another computer: … | It's a Windows path opened on Linux, or the other way round. Use a relative path. |
| A project source has a different filename on this computer: … | Windows only: match the capitalization of the file and folder names on disk. |
