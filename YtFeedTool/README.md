# YouTube Feed Tool

WPF (.NET 8) helper for feeding YouTube accounts that each live in their own **Zen Browser space**
(Zen portable at `D:\PortableApps\ZenBrowserPortable`). Kit Helper style: a floating round icon
plus an auto-hiding panel.

It only opens YouTube search tabs and switches spaces. It does not watch, like or subscribe.

- **Keywords**: topics with keyword chips, plus "Suggest trending" (YouTube autocomplete, 30 ideas: topic name
  + 6 keywords as seeds, topped up with "topic a", "topic b"... when those come up short).
- **Account topics**: which topics each account is fed.
- **Push searches**: random or every-keyword mode, pacing, which accounts. "Close old tabs first"
  clears the target spaces before pushing. "Preview" opens a separate window (does not block the panel)
  with a card per account; "Push this pick" there pushes exactly what it shows.
- **Close tabs**: closes every unpinned tab (all spaces, or one account's). Zen is closed, its
  session files (`zen-sessions.jsonlz4`, `sessionstore*.jsonlz4`) are edited, and Zen is started
  again. A backup goes to `<profile>\yt-tool-backup\`.
- **Switch space**: from the panel or the icon's right-click menu (sends Ctrl+Alt+Left/Right).
- **Sync spaces**: re-reads Zen's spaces and rewrites the routing rules (`zen-space-routing.jsonlz4`)
  that send a URL tagged `zacc=aNNx` to its account's space.

## Files

| What | Where |
|---|---|
| Deploy folder (single-file exe) | `D:\PortableApps\YtFeedTool` |
| UI settings | `settings.txt` next to the exe |
| Topics, keywords, accounts | `topics.json` next to the exe (else one folder up, else `D:\yt-launcher\topics.json`) |

`topics.json` is live data and is not in git.

## Build and deploy

```powershell
Stop-Process -Name YtFeedTool -ErrorAction SilentlyContinue
dotnet build -c Release
dotnet publish -c Release -r win-x64 --self-contained false -p:PublishSingleFile=true -o D:\PortableApps\YtFeedTool
```

`_winforms-old\` is the previous Windows Forms UI, kept for reference and excluded from the build.
