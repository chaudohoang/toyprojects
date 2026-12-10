# Github root

This file is tracked in `toyprojects`, so it travels to every PC with a `git pull`.

`<root>` below means **the folder `toyprojects` is cloned into** — `E:\Github` on Chau's
main PC. Everything outside `toyprojects` is described relative to `<root>`, so a PC that
clones somewhere else needs no edit here.

Two paths are genuinely machine-specific and ARE worth checking on a new PC:

- the deploy folder in the table below (`E:\PortableApps\MultiRemoteTool`)
- `C:\Program Files\...` paths inside the tool INIs, which depend on what is installed

Note this file only loads automatically for a session started inside `toyprojects`. Working
at `<root>` itself — on the upstream clones — won't pick it up.

# What lives under `<root>`

| Folder | Remote | What it is |
|---|---|---|
| `toyprojects` | `chaudohoang/toyprojects` | Chau's own repo. Dozens of small standalone tools, one folder each. |
| `YgoMaster` | `pixeltris/YgoMaster` | Upstream clone, not Chau's. |
| `Yu-Gi-Oh-Forbidden-Memories-Recompiled` | `Unchiga/…` | Upstream clone, not Chau's. |
| `YuGiOhForbiddenMemoriesRecomp` | `Unchiga/…` | Upstream clone, not Chau's. |

Only `toyprojects` is Chau's to commit and push to. The other three are upstream clones —
read them, build them, but don't push.

Unqualified "the repo" means `toyprojects\ForRadiant`. That subtree has **its own
`CLAUDE.md`, which is canonical for anything inside it** — read it before working there;
nothing in this file overrides it.

# Repo conventions

- **Build output is committed on purpose**, in `ForRadiant` and elsewhere in
  `toyprojects` (e.g. `MultiRemoteTool.exe` and the bundled `tvnviewer.exe` /
  `vncviewer.exe` are tracked). A line PC pulls a ready-to-run binary with no build step.
  **Do not propose `.gitignore` rules for `bin`/`obj`, `git rm -r --cached`, or a history
  rewrite** — that was suggested once and declined.
- When committing a code change, **rebuild first** so the committed exe matches the
  committed source, and stage both.
- `toyprojects` keeps a single `main` branch. Don't create feature branches; commit to
  `main`. (A stale `ftprecovery-no-duplicate-manifests` was deleted 2026-10-09.)

# Tools with a separate deploy folder

Some tools are *used* from a folder outside the repo, which holds its own live data. A
change isn't finished until both sides are updated, and the deploy copy's data files must
not be overwritten with the repo's.

| Tool | Deploy folder | Diverges from the repo copy by |
|---|---|---|
| `toyprojects\MultiRemoteTool` | `E:\PortableApps\MultiRemoteTool` | Has a `Radmin` platform the repo lacks; its own contact CSVs (real hosts); its own `settings.txt` ordering. |
| `toyprojects\QuickLauncher` (was `GameLauncher`) | `D:\PortableApps\QuickLauncher` on this PC **and on all 8 others**: desktops `i5-2500`, `i5-3470`, `i5-3570`, `i5-4670`, `i3-9100f`, laptops `tp550ld`, `vpcca15fg`, `victus16` — reached as `\\<pc>\D\PortableApps\QuickLauncher` | Nothing: the folder holds only `Quick Launcher.exe` + `.exe.config` (data is in each PC's `%APPDATA%\QuickLauncher`). The desktop shortcut here points to it. To deploy, close the running copy here (single instance), copy the two files from `bin\Release\net48` to every PC, check the hash, start it again here. Copies on the other PCs are not running-checked: a running copy there locks the exe and the copy fails. |
| `toyprojects\CameraViewer` | `D:\PortableApps\CameraViewer` on this PC **and on the same 8 PCs as QuickLauncher** (`\\<pc>\D\PortableApps\CameraViewer`) | Each PC has its own `cameras.ini`, which holds the NVR `viewer` password (base64), and `camera-viewer.log`. Neither is in git. Never overwrite either. To deploy, `robocopy bin\Release\net48 <dst> /E /XF *.pdb camera-viewer.log cameras.ini CameraViewer.old.exe /R:2 /W:2`. A running copy locks the exe (robocopy ERROR 32). Don't kill it: rename `CameraViewer.exe` to `CameraViewer.old.exe` (Windows allows renaming a running exe, also over SMB), copy the new exe in, and delete the leftover `.old.exe` on the next deploy. First start from D: takes ~20 s while libvlc scans its plugins. |
| `toyprojects\DevWorkspace\python\phim-tool` | `D:\PortableApps\phim-tool` on this PC **and on the same 8 PCs as QuickLauncher** (`\\<pc>\D\PortableApps\phim-tool`, all already set up with ffmpeg) | Has `ffmpeg\ffmpeg.exe` (110 MB, git-ignored: over GitHub's 100 MB limit) and, on each PC, its own `hang_doi.json` (the download queue) and `links.txt`. Started via `PhimTool.exe`, a csc-built launcher with `phim.ico` (QuickLauncher scans it) that runs `pythonw lay_link_tap_ui.pyw`. To deploy, copy the `.py`/`.pyw` files, `sites\`, `PhimTool.exe` and `phim.ico` to the D: copy here, then from there to every PC: `robocopy D:\PortableApps\phim-tool \\<pc>\D\PortableApps\phim-tool /E /XD ffmpeg __pycache__ /XF hang_doi.json links.txt phim-tool-loi.log *.pyc /R:2 /W:2`, then compare MD5s. Never overwrite `hang_doi.json`, `links.txt`, `phim-tool-loi.log` or `ffmpeg\`. Editing while the GUI runs is safe: changes apply on next launch. |
| `toyprojects\DevWorkspace\python\thuyet-minh-phim` (was `<root>\thuyet-minh-phim` until 2026-11-28) | `D:\PortableApps\ThuyetMinhPhim` on this PC **and on the same 8 PCs as QuickLauncher** (`\\<pc>\D\PortableApps\ThuyetMinhPhim`, each already has its own `data\` with the VieNeu model) | It is the PyInstaller portable build, not the source. Its `data\` holds the live `config.json`, the TTS `cache\` and the VieNeu model (`data\models\vieneu`, ~520 MB). Build with `installer\build.ps1`, which writes `dist\portable\ThuyetMinhPhim`. To deploy, close the running app, then `robocopy dist\portable\ThuyetMinhPhim D:\PortableApps\ThuyetMinhPhim /E /XD data`, so the live `data\` is never overwritten. Then from there to every PC the same way (`robocopy D:\PortableApps\ThuyetMinhPhim \\<pc>\D\PortableApps\ThuyetMinhPhim /E /XD data`) and compare the exe's MD5. A rebuild re-stamps every file, so this re-copies ~1.2 GB per PC (8 PCs in parallel took over 10 min). Check with `ThuyetMinhPhim.exe --selftest`, which writes `data\selftest.txt` (8 `[OK]` lines). Start it with `UseShellExecute=false` in tests. |

| `toyprojects\YtFeedTool` | `D:\PortableApps\YtFeedTool` on this PC **and on the same 8 PCs as QuickLauncher** (`\<pc>\D\PortableApps\YtFeedTool`) | Each folder has its own `settings.txt` and `topics.json` (not in git, never overwrite). This PC gets the framework-dependent publish (see the project README). The other PCs get a **self-contained** single-file exe (~69 MB: their .NET runtime can't be checked, `C$` is denied), published to a scratch folder, not `-o` inside the repo, since a self-contained publish fills `bin\Release\...\win-x64` with the runtime. Copy only `YtFeedTool.exe`/`.pdb`, rename a running exe to `YtFeedTool.old.exe` first, and compare hashes. Every PC's Zen has the same 21 spaces; routing rules (`zen-space-routing.jsonlz4`) can be written remotely with `Zen.WriteRouting` while Zen is closed there (`parent.lock` not locked). |
| `toyprojects\Yu-Gi-Oh-Forbidden-Memories-Recompiled Mods\best-deck` | `<game>\mods\best-deck` in every YFM Re-Decomp folder of buildid `ebe530a3` (BOTG V4): `F:\Games\yfm-redecomp3` here, `E:\Games\yfm-redecomp3` on i3-9100f / i5-2500 / i5-3470 / i5-3570 / i5-4670, `D:\Games\yfm-redecomp3` on tp550ld / vpcca15fg, `E:\GGG\yfm-redecomp3` on victus16 | Nothing (mod.json + the `.o` files; settings and `last-change.txt` live in each game's user dir). Build with `best-deck\build.ps1 -Test`, then `tools\deploy_all_pcs.ps1` (finds the folders, copies, checks hashes; `-WhatIf` to look first). Only with the game closed: VersionSwitcher renames the played version to `...\yfm-redecomp` until it exits, and a stray `yfm-redecompN` blocks the rename back — the script never creates game folders. The Android APK is separate: `tools\add_mod_to_apk.py`. |

Sync the exe, the INIs and bundled viewers; leave `contacts_*.csv` alone on each side.

**`MultiRemoteTool` gotcha:** running the app rewrites `settings.txt` (it saves the
selected platform as the first entry in `LoadedPlatforms`). After launching it to test,
check `git status` and `git checkout --` that file if the change wasn't intentional.

# Work log

Keep a running log in `WORKLOG.md`, next to this file at the root of `toyprojects`, newest
day first, one section per working day (`## YYYY-MM-DD`).

Append to it without being asked, whenever a piece of work concludes — a feature shipped,
a bug diagnosed, something ruled out. Record what changed and where (commit hashes, file
paths) plus anything expensive to rediscover: why something is built the way it is, what
was investigated and eliminated, measurements taken, traps for next time. Skip what git
already says well — this is the reasoning that commit messages don't carry. A few lines
per item. If a day produced nothing substantive, say so rather than leaving the day out.

`WORKLOG.md` is tracked and pushed, so the other PC sees the latest work on `git pull`.
**Commit it with the work it describes**, not as a separate housekeeping commit — then the
log and the code it refers to arrive together.
