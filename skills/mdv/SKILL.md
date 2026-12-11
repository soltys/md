---
name: mdv
description: Show Markdown to the user rendered in mdv, the fast native Markdown viewer installed on this Windows PC. Use when the user asks to view, preview, open or show a Markdown (.md) file, or after you write or update a Markdown document they should read (a plan, README, report, notes, docs).
---

# Showing Markdown with mdv

`mdv` is a Windows Markdown viewer with a Neovim editor. It renders
GitHub-flavoured Markdown: headings, tables, task lists, code with syntax
highlighting, images (local and http/https), links, emoji and YAML front
matter.

## Open a file

```powershell
mdv path\to\file.md
```

- mdv is a GUI program: the command returns at once and the window stays
  open. Do not wait for it to exit and do not read its output.
- Each call opens a new window. To show several files, pass them in one call
  and each gets a tab: `mdv README.md docs\plan.md`. Wildcards work in any
  shell: `mdv docs\*.md`.
- Relative paths are resolved from the current directory; links and images
  inside the file are resolved relative to the file.
- mdv reloads the file by itself whenever it changes on disk. After you edit
  a file that is already open, do not open it again: the window updates.
- Open a file once, when the user should look at it, not after every edit.

## Options

- `-e`, `--edit`: open with the Neovim editor beside the preview.
- `--dark` / `--light`: force a theme (default: follow Windows).
- `--sans` / `--serif`: body font (serif is the default).
- `mdv --help` prints every option and shortcut; `mdv --version` the version.

## Notes

- mdv draws Mermaid flowcharts, sequence and class diagrams and Gantt charts itself (a button on
  the block switches to the source code). Other Mermaid types, PlantUML and
  other diagrams stay as code with a button that opens them on mermaid.live
  or kroki.io.
- HTML blocks are shown as source.
- If `mdv` is not on PATH, it is in mdv's install folder, by default
  `%LOCALAPPDATA%\soltys\mdv\mdv.exe`.
- In the window: F1 lists shortcuts, Ctrl+Shift+T shows an outline,
  Ctrl+F searches, F12 saves the whole page as a PNG.
