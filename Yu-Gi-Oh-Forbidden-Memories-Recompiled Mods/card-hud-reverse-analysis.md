# card-hud — reverse-engineering blueprint (từ bản native .aarch64.o)

Mục tiêu: dựng lại `card_hud.c` để build bản `aarch64-translated` cho core 0.3.x.
Nguồn: `card-hud.aarch64.o` (build gốc của tác giả "admin" từ nguồn 0.3.0; source gốc tên `card_hud.c`, kèm `rules.json`).
Toàn bộ 26 symbol game nó gọi đều còn trong `sdk/exports.aarch64-translated.txt` của 0.3.1 → link được.

## Chức năng (mod.json)
Tô màu tên lá đặc biệt/mạnh + hiện ATK/DEF ngay dưới từng lá quái trên bàn, cả hai phía.
Settings: `show_hud`, `size`, `ox`, `oy` (bật/tắt, cỡ chữ, lệch x, lệch y).

## Host API (MemoriesModHost, offset đã xác minh)
hook@0xa0, provide@0xb8, find@0xc0, overlay_size@0xc8, draw_text@0xd0, text_width@0xd8, fill@0xe0, setting@0x48, set_setting@0x50.
MemoriesMod struct: api@0, name@8, frame@0x10, applied@0x18, reset@0x20, shutdown@0x28, overlay@0x30, overlay_signature@0x38.

## 8 hàm

### MemoriesModInit(host, mod*)
- Lưu host (2 chỗ trong state). Đọc default double (rodata.cst8) → set_setting mặc định. `provide(host, "alive", &state)` (chia sẻ cho mod khác — "liên kết mod").
- mod->api=4, mod->name="Card HUD", mod->frame=frame, mod->overlay=overlay, mod->overlay_signature=overlay_signature.
- hook(Duel_DrawFieldCards → field_hook, orig→state.orig_field)
- hook(func_80015DFC → move_hook, orig→state.orig_move)   [func chiếu vị trí lá]
- hook(func_80015EF4 → card_hook, orig→state.orig_card)    [func vẽ lá]
- hook(Input_UpdatePads → tk_guard_pads) + overlay_signature  ⇒ **GATE, BỎ khi làm bản 0.3.1**.

### frame(void)   (callback mỗi frame)
Check scene "đang trong duel, đúng pha vẽ bàn": `(D_8009B26C & 0x1f)==3`, `D_8009B26E==0x81`, `(gDuel_wSceneStateFlags & 0xf)` trong khoảng [0xc..], `*(int*)(D_800E9DB0+0xc)==&Duel_DrawFieldCards`, `*(u8*)(D_800F2C40+0x2a5f)!=0`. Nếu KHÔNG đúng scene → zero toàn bộ bảng `alive[0..29]`. (Bản gốc còn check token story-tower:gate — BỎ.)

### field_hook(void)   (thay Duel_DrawFieldCards)
Reset bảng alive. So khối trạng thái bàn (`D_800F2848` +2/+0xc/+0xe…, memcmp 0x20 byte) với bản trước để biết bàn đổi; gọi orig_field().

### move_hook(DisplayProjectionTrackedObject *obj)   (thay func_80015DFC)
`idx = (obj - D_801A7AD8)/0x1C`. Gọi orig_move(obj). Nếu 0≤idx≤29: `alive[idx]=1`, `text_x[idx]=obj->screen_x + 0x1a`, `text_y[idx]=obj->screen_y + 0x3c` (screen_x@0x8, screen_y@0xa trong DisplayProjectionTrackedObject, size 0x1C).

### card_hook(obj, prim)   (thay func_80015EF4 — vẽ lá, lấy bounding-box)
`idx=(obj-D_801A7AD8)/0x1C`, bound ≤29. Đặt `prim->field_8 = 0x7fff7fff` (sentinel), gọi orig_card.
- Nếu sentinel còn nguyên ⇒ lá vẽ 2D: đọc toạ độ đỉnh prim (field +0x14/+0x16, +0x20/+0x22, +0x2c/+0x2e), tính min/max x,y → tâm.
- Nếu obj->record != 0 ⇒ chiếu 3D: `SetGeomScreen(*(s16*)(D_800F2848+0xe))`, `SetGeomOffset(160,108)`, lấy `record->field_0x30`, `record->field_0x34` (toạ độ typed), dựng SVECTOR 4 góc (±0x1a/±0x1d/±0x1e), `GsSetLsMatrix(D_800FE148)`, `RotTransPers` 4 lần → min/max màn hình → tâm.
- Lưu `alive[idx]=1`, `text_x[idx]=tâm_x`, `text_y[idx]=tâm_y`.

### overlay(void)   (vẽ đè, chỉ dùng draw_text/fill)
- Check scene như frame (bỏ gate). `setting("show_hud",1)` ==0 → thôi.
- `overlay_size(&w,&h,&scale)`; cần w≥1,h≥1,scale≥4 mới vẽ.
- Đọc `setting("size",0)`, `setting("ox",0)`, `setting("oy",0)`.
- Loop slot 0..29 chia 2 nhóm (trên/dưới): slot `alive`, card_id=`rec->field_0xc`≥1, loại quái `(gDuel_adwCardStats[card_id-1]>>28)&7 ≤4`, bit cờ `field_0x16`.
  - `Duel_CalcCardStats(rec)` → `atk=ret&0xffff`, `def=ret>>16`. `snprintf(buf,12,"%d",atk/def)`.
  - Màu theo so sánh atk vs `rec->field_0xe` (atk gốc) và def vs `rec->field_0x10`:
    tăng→xanh lá `0x66ff88`, giảm→đỏ `0xff6a6a`, bằng→trắng `0xffffff`/xám; atk>2999→vàng-cam riêng; terrain (`field_0x16 & 0x1000`) → trộn `0x4040c0`; bất hoạt → xám `0xb0b0b0`.
  - Vẽ `fill` nền mờ + `draw_text` số có **viền** (vẽ lệch ±1 nhiều lần màu đen rồi màu chính). Vị trí: `text_x/text_y[slot]` + size/ox/oy, atk bên trái-dưới, def phải-dưới.

### overlay_signature(void) / tk_guard_pads(void)
Gate — BỎ hoàn toàn cho bản 0.3.1 (overlay_signature chỉ cần trả 1 giá trị đổi theo nội dung để host biết vẽ lại).

## Build (khi viết xong card_hud.c, bỏ gate)
```
MEMORIES_MOD_CC=<clang23.1.2> python <sdk 0.3.1>/tools/build_mod.py <mod-dir> --target aarch64-translated
```
Headers: `src/game/duel_card.h` (DuelCardRecord, gDuel_adwCardStats, Duel_DrawFieldCards), `display_projection.h` (DisplayProjectionTrackedObject, func_80015DFC), `card_constants.h` (CARD_STAT_*), GTE (SVECTOR/RotTransPers/SetGeom*/GsSetLsMatrix). extern cho `D_8009B26C/E`, `D_800E9DB0`, `D_800F2848`, `D_800F2C40`, `D_800FE148`, `D_801A7AD8`, `func_80015EF4`, `gDuel_wSceneStateFlags`.

## Rủi ro
Sai 1 offset struct / hằng số màu / toán chiếu → HUD lệch chỗ hoặc sai màu; **chỉ test trên máy thật mới thấy**. Tác giả "admin" có source 0.3.0 → bản 0.3.1 của họ chuẩn + nhanh hơn dựng tay.
