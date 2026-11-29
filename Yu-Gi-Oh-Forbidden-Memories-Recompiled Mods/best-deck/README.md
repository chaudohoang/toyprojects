# Best Deck — dựng bộ bài fusion mạnh nhất

Thêm 2 nút vào **menu thứ hai** (menu có CAMPAIGN / BUILD DECK / SAVE, hiện sau khi load game):

- **BEST DECK** — tính trong ~8 giây (có thanh %), rồi hiện bảng kết quả và **áp dụng** bộ bài mới:
  - ATK mạnh nhất trung bình mỗi tay 5 lá: cũ → mới
  - % tay đạt ≥ 3000 ATK: cũ → mới
  - 5 lá "chủ lực" hay ra nhất (thường là kết quả fusion)
  - Bấm phím bất kỳ để đóng. **Nhớ vào SAVE để lưu.** Vào BUILD DECK để xem 40 lá.
  - Nếu bộ đang dùng đã tốt nhất thì không đổi gì.
- **UNDO BEST DECK** — trả lại bộ bài trước lần BEST DECK gần nhất (nếu chưa sửa tay sau đó).

## Cách tính điểm

Bài được dùng: mọi lá bạn **có** (trong rương + trong bộ bài hiện tại), tối đa 3 bản/lá
(Exodia 1 bản; theo `deck_copies` nếu mod khác đổi).

Điểm của một tay 5 lá = ATK cao nhất đặt được xuống sân lượt đó, xét:
- 1 quái đứng một mình,
- fusion 2 quái, hoặc fusion kết quả đó với quái thứ 3 (tuỳ chọn "So quai fusion toi da"),
- cộng ATK của các lá **equip** còn lại trong tay mà quái đó nhận được (tuỳ chọn "Tinh ca phep ho tro").

Luật fusion/equip lấy **đúng hàm của game** (`CardRules_Fusion`, `CardRules_Equip`,
`Tables_EquipBoost` — cùng nguồn với Fusion helper), nên bài/bảng fusion từ mod khác
(more-cards...) đều được tính. Không tính địa hình, guardian star, hiệu ứng phép/bẫy khác.

Điểm bộ bài = trung bình điểm trên các tay 5 lá ngẫu nhiên. Tìm kiếm bằng *simulated
annealing* (đổi từng lá, giữ thay đổi tốt, lúc đầu chấp nhận cả thay đổi hơi xấu để thoát
cực trị địa phương) trên 1500 tay mẫu, lấy mẫu lại mỗi 1,5 giây để không "học tủ"; kết quả
cuối được chấm lại trên 20000 tay mới, so với bộ cũ.

## Tuỳ chọn (Game > Mods > Best Deck)

| Tuỳ chọn | Mặc định | |
|---|---|---|
| Thoi gian tinh (giay) | 8 | Lâu hơn → thường tốt hơn chút |
| So quai fusion toi da | 3 quai | 2 hoặc 3 |
| Tinh ca phep ho tro (equip) | bật | |
| Giu phep/bay khong phai equip | 0 | Giữ lại N lá phép/bẫy hiện có trong bộ (Raigeki, Swords...), xếp theo số bản nhiều nhất |

## Build / test / cài

```powershell
.\build.ps1 -Test -Install
```

`-Test` chạy `test\harness.c`: bài và luật fusion giả, kiểm tra điểm tăng, tổng số lá mỗi loại
(rương + bộ) không đổi, ≤3 bản, UNDO trả đúng bộ cũ. `-Install` chép vào
`F:\Games\yfm-redecomp3\mods\best-deck`.

## Ghi chú kỹ thuật

- Bộ bài sống ở `gDuel_awPlayerDeck[40]` (đầu khối save), rương ở `Cards_ChestSlot(gDuel_awPlayerDeck, id)`
  (lá > 722 của mod nằm ngoài save, hàm này lo). Số trong rương **không** tính lá đang ở bộ bài.
  Áp dụng = trả lá cũ về rương, lấy lá mới ra, như lúc thoát Build Deck (`func_800339D0`).
- Trong lúc tính và lúc bảng kết quả đang hiện, mod nuốt phím (sự kiện INPUT), để không ai mở
  Build Deck giữa chừng — thoát Build Deck sẽ ghi đè bộ bài bằng bản nó giữ.
- Bản sao bộ cũ cho UNDO: `YFM Re-Decomp 3\mod-data\best-deck\backup.bin`.
- Menu chứa tối đa 16 nút mod tổng cộng; nếu mod khác chiếm hết, nút sẽ không hiện (xem cảnh báo ở Game > Mods).
