# Best Deck — dựng bộ bài fusion mạnh nhất (v2.1)

Dùng ngay **trong màn Build Deck**, không thêm nút nào ra menu ngoài:

1. Vào **BUILD DECK**. Góc dưới bên phải có dòng gợi ý `L2+R2: BEST DECK`.
2. Bấm **L2 và R2 cùng lúc**. Mod tính (mặc định 20 giây, có hiện %).
3. Bảng kết quả hiện ra:
   - Điểm (ATK mạnh nhất trên sân): cũ → mới, tách riêng **lượt 1** và **lượt 2**
   - % lượt 1 đạt ≥ 3000 ATK: cũ → mới
   - 5 quái hay đứng trên sân nhất, dạng **ATK gốc → ATK đạt trung bình** (đã gồm equip).
     Một lá ATK gốc thấp (vd. Dragon Zombie 1600) có mặt ở đây là vì trong những lượt đó nó
     là thứ tốt nhất đặt được — thường nhờ equip; nhìn ATK đạt TB là biết nó mạnh thật hay chỉ lấp chỗ
   - Số lá bỏ ra / thêm vào
   - **△ = trang 2 "Thay đổi"**: 2 cột BỎ RA / THÊM VÀO, từng lá kèm số bản và ATK — sau khi thắng
     trận có bài mới, bấm lại L2+R2 rồi △ là thấy lá mới có được đưa vào không
   - **✕ = áp dụng** (bài đổi ngay trong màn), **○ = huỷ**
4. Sau khi áp dụng, **L1+R1 = hoàn tác** về bộ cũ (khi bạn chưa sửa tay bộ bài).
5. Thoát Build Deck như bình thường, rồi **SAVE** để lưu.

Mỗi lần áp dụng, mod ghi lần thay đổi đó (bỏ ra, thêm vào, cả bộ cũ và bộ mới đủ 40 lá) vào
`F:\Games\yfm-redecomp3\YFM Re-Decomp 3\mod-data\best-deck\last-change.txt` — mở bằng Notepad để xem lại.

Nếu bộ đang dùng đã tốt nhất thì mod chỉ báo vậy, không đổi gì.

## Cách tính điểm: giả lập 2 lượt

Bài được dùng: mọi lá bạn **có** (trong rương + trong bộ bài hiện tại), tối đa 3 bản/lá
(Exodia 1 bản; theo `deck_copies` nếu mod khác đổi).

Mỗi mẫu = 10 lá rút liên tiếp từ bộ bài đã xáo:

- **Lượt 1** — tay 5 lá đầu. Thử mọi cách: 1 quái đứng riêng, hoặc chuỗi fusion 2–5 lá
  (mỗi lá fusion tiếp vào thứ các lá trước tạo ra), rồi gắn mọi lá **equip** còn lại nhận
  được. Không bắt buộc toàn quái: 3 quái fusion + 2 equip, 5 quái liền, 2 quái + 1 equip...
  Chọn cách ra ATK cao nhất; bằng nhau thì cách dùng ít lá hơn (giữ bài cho lượt sau).
- **Lượt 2** — giữ các lá lượt 1 chưa dùng, rút bù đủ 5. Quái lượt 1 vẫn đứng trên sân
  (kèm equip đã gắn). Thử: đặt quái mới từ tay, hoặc **đánh lên quái trên sân** — game lấy
  quái trên sân làm nguyên liệu đầu, các lá trên tay nối theo, tối đa 6 lá
  (`duel_scene_card_placement.c`, `D_8009B1B9 < 6`); fusion thì mất equip cũ, gắn equip thì
  cộng thêm. Điểm lượt 2 = quái mạnh nhất trên sân sau lượt đó.
- Điểm mẫu = trung bình 2 lượt. Tắt "Gia lap 2 luot" thì chỉ tính lượt 1 (nhanh gấp đôi).

Luật fusion/equip lấy **đúng hàm của game** (`CardRules_Fusion`, `CardRules_Equip`,
`Tables_EquipBoost` — cùng nguồn với Fusion helper), nên bài/bảng fusion từ mod khác
(more-cards...) đều được tính. Bài test đối chiếu điểm từng lượt với bộ lập kế hoạch của
chính game (`Fusion_Plan` cho tay, `Fusion_Step` cho chuỗi lên quái trên sân có sẵn equip,
gồm cả bước fusion thất bại): **0 sai lệch / 30000 lượt**. Không tính địa hình, guardian star,
hiệu ứng phép/bẫy khác, và đối thủ phá quái giữa 2 lượt.

Tìm kiếm: *simulated annealing* (đổi từng lá; lúc đầu chấp nhận cả thay đổi hơi xấu để thoát
cực trị địa phương, cuối chỉ nhận thay đổi tốt) trên 1500 mẫu, lấy mẫu lại mỗi 1,5 giây để không
"học tủ"; kết quả chấm lại trên 20000 mẫu mới, so với bộ cũ.

## Tuỳ chọn (Game > Mods > Best Deck)

| Tuỳ chọn | Mặc định | |
|---|---|---|
| Thoi gian tinh (giay) | 20 | 2–120; lâu hơn → thường tốt hơn chút |
| So la tren tay toi da trong 1 chuoi | 5 la | 2–5 (đánh lên quái trên sân thì chuỗi tới 6) |
| Gia lap 2 luot (luot 2 danh len quai tren san) | bật | tắt = chỉ lượt 1 |
| Tinh ca phep ho tro (equip) | bật | |
| Giu phep/bay khong phai equip | 0 | Giữ lại N lá phép/bẫy hiện có trong bộ (Raigeki, Swords...), xếp theo số bản nhiều nhất |

## Build / test / cài

```powershell
.\build.ps1 -Test -Install
```

`-Test` chạy `test\harness.c` (biên dịch 32-bit như game): bài và luật fusion giả, màn Build
Deck giả mà các hàm thêm/bớt bài làm như game. Kiểm tra: điểm từng lượt khớp bộ lập kế hoạch
của game; L2+R2 → tính → ○ không đổi gì; ✕ áp dụng, tổng số lá mỗi loại (rương + bộ) không đổi,
40 lá, ≤3 bản; L1+R1 trả đúng bộ cũ; các biến thể tuỳ chọn. `-Install` chép vào
`F:\Games\yfm-redecomp3\mods\best-deck`.

## Ghi chú kỹ thuật

- Mod hook `BuildDeck_UpdateChestPaneInput` và `BuildDeck_UpdateDeckPaneInput` (xử lý phím của 2
  khung trong màn). Khi đang tính hoặc đang hiện bảng, mod giữ phím của màn (không gọi hàm gốc),
  nên không ai thoát màn giữa chừng.
- Mọi nút của màn đều đã có việc (L1/R1 nhảy trang, L2/R2 lật trang, SELECT/START đổi ORDER...),
  nên dùng tổ hợp bấm cùng lúc. Nếu bấm L2 trước R2 một chút, danh sách có thể lật 1 trang — vô hại.
- Áp dụng = lần lượt bỏ từng lá khỏi bộ về rương, rồi thêm từng lá mới, bằng đúng chuỗi hàm game
  dùng khi bạn tự thêm/bớt (`BuildDeck_ReturnCardToChest`, `BuildDeck_AddCard`,
  `BuildDeck_TakeCardFromChest`, sắp xếp `func_80032C48`, đếm `func_8003201C`). Thoát màn thì game
  tự ghi vào save (`func_800339D0`).
- Số trong rương **không** tính lá đang ở bộ bài; bài sở hữu = rương + bộ bài.
- Dòng gợi ý vẽ trong khung hình game (`FusionHelper_GetViewport`), chữ ASCII (tên bài tiếng Việt
  được bỏ dấu).
