# Yu-Gi-Oh! Forbidden Memories Recompiled — mod của Chau

Mod cho bản PC [YFM Re-Decomp](https://github.com/krystalgamer/Yu-Gi-Oh-Forbidden-Memories-Recompiled)
(game đang chơi: `F:\Games\yfm-redecomp3`, gói BOTG V4, buildid `ebe530a3` = commit `663626b1d`).

> **Triển khai lên mọi máy:** `tools\deploy_all_pcs.ps1` (thêm `-WhatIf` để xem trước) tự tìm các thư mục game
> `buildid ebe530a3` trên máy này và 8 máy trong LAN (qua `\\<máy>\C..G`), chép mod vào `mods\best-deck`, kiểm tra
> hash. Không tạo thư mục game mới. Đã chạy 2026-11-29: 9/9 máy OK.
>
> **Android (APK):** `tools\add_mod_to_apk.py <in.apk> <out.apk> <thư mục mod> --buildid <hex mới>` thêm mod
> vào `assets/build/files/mods/<id>/`, sửa `assets/build/files.txt` cho khớp đúng các file có trong APK, và đổi
> `buildid` (kèm bảng symbol chép từ bản cũ) để app giải nén lại mods khi cài đè. Rồi ký lại:
> `"C:\Program Files\PXPlay\jre\bin\java.exe" -jar F:\apk-sign\uber-apk-signer.jar -a <out.apk> --allowResign -o <thư mục>`
> (debug cert `1e08a903…` trùng bản cũ → cài đè, không mất save). Bản đã làm:
> `F:\apk-sign\YuGiOh-BOTG-V4-unlocked-nologo-bestdeck2.4-debugSigned.apk` (buildid `102301df`, gốc là
> `YuGiOh-BOTG-V4-unlocked-nologo.apk`). Trước khi nhúng nên kiểm tra libgame của APK gốc là bản 0.3.0
> (= commit `663626b1d`) và đủ tên hàm mod cần.
>
> **VersionSwitcher:** khi mở game qua `F:\Games\VersionSwitcher`, thư mục bản đang chơi được đổi tên
> thành `F:\Games\yfm-redecomp`, thoát game mới đổi lại `yfm-redecompN` — và sẽ báo lỗi nếu tên cũ đã bị
> chiếm. Vì vậy **chỉ cài mod khi đã tắt game**, và đừng tạo thư mục `yfm-redecompN` mới bằng tay/script.
> `best-deck\build.ps1 -Install` tự kiểm tra cả hai điều này.

| Mod | Làm gì |
|---|---|
| [`best-deck`](best-deck) (gói phát hành: [`dist/best-deck-v2.4.zip`](dist), bài đăng Discord: [`dist/discord-post.md`](dist/discord-post.md)) | Trong màn Build Deck bấm **L2+R2**: dựng bộ 40 lá mạnh nhất từ bài đang có (tay 5 lá: chuỗi fusion + equip; ưu tiên ATK cao, dễ đạt mốc X, ghép ít lá) |

---

## Hướng dẫn: mod của game này hoạt động thế nào

Một mod là **một thư mục** có `mod.json`. Bỏ thư mục vào `mods\` (cạnh exe, hoặc
`YFM Re-Decomp 3\mods\` — thư mục người dùng dạng portable), khởi động lại game, bật ở
**Game > Mods**. Tài liệu gốc: `notes/modding.md`, `notes/mod-api-3.md` trong source game.

Có 2 loại:

1. **Mod dữ liệu (không cần lập trình)** — chỉ `mod.json`. Đổi bảng fusion, equip, drop,
   deck đối thủ, thêm bài mới, thay nhạc, ảnh, dịch chữ, thêm nút menu... Ví dụ:
   ```json
   { "id": "fusion-thu", "name": "Fusion thu",
     "fusions": [ {"with": ["Kuriboh", "Mystical Elf"], "result": "Celtic Guardian"} ] }
   ```
   Công cụ **FM Editor** (`python tools/pc/fm_editor`) sửa bảng bằng giao diện rồi tự viết `mod.json`.

2. **Mod code (C)** — một file `.o` biên dịch từ C, game tự nạp. Mod export đúng một hàm:
   ```c
   #include "pc/mods/modapi.h"
   static const MemoriesModHost *host;
   static void frame(void) { /* chạy mỗi khung hình */ }
   int MemoriesModInit(const MemoriesModHost *from, MemoriesMod *mod)
   {
       host = from;
       mod->api = MEMORIES_MOD_API;
       mod->frame = frame;
       return 1;
   }
   ```
   Mod gọi **thẳng mọi hàm/biến của game** bằng tên (ví dụ `CardRules_Fusion`,
   `gDuel_awPlayerDeck`). Tên lấy trong source game (`src/game`, `src/pc`). Ngoài ra `host`
   cho: `setting` (tuỳ chọn hiện trong Game > Mods), `open_data` (file riêng của mod),
   `hook` (thay/bọc một hàm game), `subscribe` (sự kiện: fusion, sát thương, chọn menu,
   phím bấm...), `overlay` + `draw_text`/`fill` (vẽ chữ đè lên hình).

### Cài đặt công cụ (đã làm trên máy này)

- Source game đúng commit của bản đang chơi, dạng git worktree ngoài repo:
  `git -C E:\Github\Yu-Gi-Oh-Forbidden-Memories-Recompiled worktree add --detach E:\Github\yfm-src-663626b 663626b1d`
- Trình biên dịch llvm-mingw (bản repo game dùng, `tools/pc/fetch_tools.py`):
  `llvm-mingw-20260922-ucrt-x86_64.zip` từ GitHub mstorsjo/llvm-mingw, giải nén thành
  `E:\Github\yfm-src-663626b\tmp\pc\llvm-mingw` (~600 MB, nên để ngoài repo này).
- Python (có sẵn).

- Bộ build Android (portable, 3,4 GB, cài 2026-11-30) ở `D:\Android`: `jdk-21` (Temurin 21.0.13, có `javac`),
  `Sdk\` gồm cmdline-tools, platform-tools (adb), `platforms\android-35`, `build-tools\35.0.0`,
  `ndk\29.0.14206865` (r29, clang 21). Không đặt biến môi trường Windows nào: trước khi build chạy
  `. D:\Android\android-env.ps1` (hoặc `D:\Android\android-env.bat` trong cmd) để đặt `JAVA_HOME`,
  `ANDROID_SDK_ROOT`, `ANDROID_NDK_ROOT` và PATH cho riêng cửa sổ đó. Chép cả thư mục sang máy khác là dùng được.
  Cài thêm gói: `D:\Android\Sdk\cmdline-tools\latest\bin\sdkmanager.bat --sdk_root=D:\Android\Sdk "ndk/<bản>"`
  (tên gói viết bằng `/`, không dùng `;` vì cmd tách mất).
- Build APK từ source: `. D:\Android\android-env.ps1`, rồi trong `E:\Github\yfm-src-663626b` chạy
  `python tools\pc\build_game32.py --target android-arm64-v8a` → `tmp\pc\android-arm64-v8a\memories-arm64-v8a.apk`.
  Ra app YFM Re-Decomp gốc (gói `org.yfmredecomp.game`, ký bằng debug key riêng trong
  `tmp\pc\android-deps\debug.keystore`, SHA-256 `74:A9:EB:01…`), không có mod của gói BOTG V4. APK BOTG là gói
  khác (`ygo.battleofgods`, cert `1e08a903…`), nên bản tự build cài thành app riêng, không đè lên BOTG.
  Đã build thử 2026-11-30 trên commit `663626b1d` (v0.3.0): lần đầu khoảng vài phút (tự tải cmake, ninja, SDL3,
  libpng, freetype vào `tmp\pc`), ra APK 10 MB, apksigner verify OK. Chạy `build_game32.py` không có `python -I`
  (`-I` bỏ thư mục script khỏi đường import → `No module named 'build_process'`). Cài qua USB: `adb install -r <apk>`.

Build một mod code: `python E:\Github\yfm-src-663626b\tools\pc\build_mod.py <thư mục mod>`.
Ra 3 file: `<tên>.o` (Windows/Linux 32-bit — exe game ở đây là 32-bit, dùng file này),
`.x86_64-windows.o`, `.aarch64.o` (Android).

### Mẹo thử mod

- `MEMORIES_TRACE=mods` in log mod nạp được không (`best-deck: loaded best-deck.o`).
- `MEMORIES_MOD_<ID>=0/1` bật/tắt một mod cho một lần chạy.
- Mod crash sẽ báo tên hàm trong mod (`best-deck:frame+0x40`).
- Viết logic thuần (không đụng màn hình) sao cho test được ngoài game, như `best-deck/test/harness.c`.

### Học thêm

- Mod mẫu trong source: `mods/` (3d-monsters, hand-camera, ai-hard-mode, yamyi-mods),
  `examples/mods/` (gameplay-rules, card-pack, audio-replace...).
- Discord tác giả: https://discord.gg/7DbsjUtsEQ
