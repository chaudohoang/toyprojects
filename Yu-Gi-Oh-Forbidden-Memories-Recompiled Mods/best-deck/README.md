# Best Deck — dựng bộ bài fusion mạnh nhất (v2.3)

Dùng ngay **trong màn Build Deck**, không thêm nút nào ra menu ngoài:

1. Vào **BUILD DECK**. Góc dưới bên phải có dòng gợi ý `L2+R2: BEST DECK`.
2. Bấm **L2 và R2 cùng lúc**. Mod tính (mặc định 10 giây, có hiện %).
3. Bảng kết quả hiện ra:
   - Điểm tổng hợp (3 ưu tiên, xem dưới): cũ → mới
   - ATK mạnh nhất trung bình mỗi tay 5 lá: cũ → mới
   - % tay đạt mốc X (mặc định 3000 ATK): cũ → mới
   - Số lá ghép trung bình mỗi tay: cũ → mới
   - 5 quái hay ra nhất, dạng **ATK gốc → ATK đạt trung bình** (đã gồm equip).
     Một lá ATK gốc thấp (vd. Dragon Zombie 1600) có mặt ở đây là vì trong những tay đó nó
     là thứ tốt nhất đặt được — thường nhờ equip; nhìn ATK đạt TB là biết nó mạnh thật hay chỉ lấp chỗ
   - Số lá bỏ ra / thêm vào
   - **△ = trang 2 "Thay đổi"**: 2 cột BỎ RA / THÊM VÀO, từng lá kèm số bản và ATK — sau khi thắng
     trận có bài mới, bấm lại L2+R2 rồi △ là thấy lá mới có được đưa vào không
   - **✕ = áp dụng** (bài đổi ngay trong màn), **○ = huỷ**
4. Sau khi áp dụng, **L1+R1 = hoàn tác** về bộ cũ (khi bạn chưa sửa tay bộ bài).
5. Thoát Build Deck như bình thường, rồi **SAVE** để lưu.

Nếu bộ đang dùng đã tốt nhất thì mod chỉ báo vậy, không đổi gì.

Mỗi lần áp dụng, mod ghi lần thay đổi đó (bỏ ra, thêm vào, cả bộ cũ và bộ mới đủ 40 lá) vào
`F:\Games\yfm-redecomp3\YFM Re-Decomp 3\mod-data\best-deck\last-change.txt` — mở bằng Notepad để xem lại.

## Cách tính điểm

Bài được dùng: mọi lá bạn **có** (trong rương + trong bộ bài hiện tại), tối đa 3 bản/lá
(Exodia 1 bản; theo `deck_copies` nếu mod khác đổi).

Mỗi mẫu = một tay mở đầu 5 lá rút từ bộ đã xáo. Mod thử mọi cách đánh tay đó:
- 1 quái đứng riêng (+ equip),
- chuỗi fusion: mỗi lá fusion tiếp vào thứ các lá trước tạo ra,
- rồi gắn các lá **equip** còn lại trong tay mà quái cuối nhận được (cộng nhiều nhất trước).

**Tổng số lá của một lần ghép** — nguyên liệu fusion lẫn equip — không vượt "So la toi da trong
1 lan ghep" (2–5; trên tay chỉ có 5 lá). Ví dụ đặt 4: được 3 quái fusion + 1 equip, hoặc 2 quái +
2 equip; không được 3 quái + 2 equip. Đặt 1 quái đứng riêng luôn được.

Mỗi cách đánh được chấm theo **3 ưu tiên**:

> **điểm = ATK đạt được + (thưởng nếu ATK ≥ X) − phạt × (số lá − 1)**

1. **ATK cao** — ATK càng cao điểm càng cao.
2. **Dễ ra** — đạt mốc X (mặc định 3000) được cộng thưởng (mặc định +1000), nên mod dồn sức để
   **càng nhiều tay chạm mốc càng tốt**, thay vì vài tay cực mạnh còn lại yếu.
3. **Ít lá** — mỗi lá ngoài lá đầu bị trừ (mặc định 150). Vd. combo 2 lá ra 3000 (điểm 2850 + 1000)
   thắng combo 4 lá ra 3200 (điểm 2750 + 1000). Equip chỉ được gắn khi đáng thêm 1 lá
   (+500 ATK > phạt 150), hoặc khi nó giúp chạm mốc X.

Điểm của tay = điểm của cách đánh tốt nhất; điểm bộ bài = trung bình trên các tay. Đặt thưởng = 0
và phạt = 0 là quay về "chỉ ATK trung bình" như v2.2.

Không tính đánh lên quái đã có trên sân (chuỗi 6 lá): thường không ai đợi tới lượt sau, và bỏ
nó đi thì tính nhanh gấp ~5 lần (v2.0–2.1 có giả lập 2 lượt cho việc này).

Luật fusion/equip lấy **đúng hàm của game** (`CardRules_Fusion`, `CardRules_Equip`,
`Tables_EquipBoost` — cùng nguồn với Fusion helper), nên bài/bảng fusion từ mod khác
(more-cards...) đều được tính. Bài test đối chiếu từng tay với bộ lập kế hoạch của chính game
(duyệt mọi thứ tự chọn lá qua `Fusion_Step`, gồm cả bước fusion thất bại, với từng giới hạn 2–5
và mốc/thưởng/phạt ngẫu nhiên; ở giới hạn 5 cũng khớp `Fusion_Plan`): **0 sai lệch / 30000 tay**,
cả ATK tối đa lẫn điểm tổng hợp. Không tính địa hình,
guardian star, hiệu ứng phép/bẫy khác.

Tìm kiếm: *simulated annealing* (đổi từng lá; lúc đầu chấp nhận cả thay đổi hơi xấu để thoát
cực trị địa phương, cuối chỉ nhận thay đổi tốt) trên 1500 tay mẫu, lấy mẫu lại mỗi 1,5 giây để
không "học tủ"; kết quả chấm lại trên 20000 tay mới, so với bộ cũ.

## Tuỳ chọn (Game > Mods > Best Deck)

| Tuỳ chọn | Mặc định | |
|---|---|---|
| Thoi gian tinh (giay) | 10 | 2–120; lâu hơn → thường tốt hơn chút |
| So la toi da trong 1 lan ghep | 5 | 2–5, tính cả nguyên liệu lẫn equip |
| Muc ATK can dat (X) | 3000 | ưu tiên 2; 0 = tắt |
| Thuong khi dat muc X | 1000 | càng lớn càng ưu tiên tỉ lệ đạt X hơn ATK thô |
| Tru moi la ghep them | 150 | ưu tiên 3; càng lớn càng thích combo ngắn |
| Tinh ca phep ho tro (equip) | bật | |
| Giu phep/bay khong phai equip | 0 | Giữ lại N lá phép/bẫy hiện có trong bộ (Raigeki, Swords...), xếp theo số bản nhiều nhất |

## Build / test / cài

```powershell
.\build.ps1 -Test -Install
```

`-Test` chạy `test\harness.c` (biên dịch 32-bit như game): bài và luật fusion giả, màn Build
Deck giả mà các hàm thêm/bớt bài làm như game. Kiểm tra: ATK và điểm tổng hợp từng tay khớp bộ lập
kế hoạch của game ở mọi giới hạn số lá và mọi mốc/thưởng/phạt; L2+R2 → tính → ○ không đổi gì; △ đổi trang; ✕ áp dụng, tổng số lá
mỗi loại (rương + bộ) không đổi, 40 lá, ≤3 bản, `last-change.txt` đúng; L1+R1 trả đúng bộ cũ;
các biến thể tuỳ chọn. `-Install` chép vào `F:\Games\yfm-redecomp3\mods\best-deck`.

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
