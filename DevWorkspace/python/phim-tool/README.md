# phim-tool

Lấy link các tập phim và tải về máy. Hỗ trợ phimvn2, tvhay/tvphim (cả kiểu cũ tvhay.buzz lẫn kiểu mới tvhay.cam), motchill, javhdz, nguonc (danh sách tập; video lấy qua kkphim).

- Giao diện: `PhimTool.exe` (hoặc nhấp đúp `lay_link_tap_ui.pyw`): tab "Một phim" và tab "Hàng đợi".
  `PhimTool.exe` chỉ là lối vào có icon (để QuickLauncher scan được): nó chạy `pythonw lay_link_tap_ui.pyw`,
  nên sửa `.py` không cần build lại. Tool thoát ngay lúc mở (thiếu httpx...) thì exe hiện lỗi đọc từ
  `phim-tool-loi.log`. Build lại exe/icon: `launcher\build.bat` (csc của .NET Framework 4 + Python).
- Dòng lệnh: `python lay_link_tap.py <link phim>`.
- Cần Python 3 + `pip install -r requirements.txt` (httpx).
- ffmpeg: đặt `ffmpeg\ffmpeg.exe` cạnh tool (hoặc có trong PATH) để ghép .m3u8 thành .mp4.
  File này không có trong git vì quá 100 MB; lấy từ bản deploy `D:\PortableApps\phim-tool\ffmpeg`
  hoặc bản build "essentials" của gyan.dev.
- `hang_doi.json` (hàng đợi) do tool tự tạo cạnh file .pyw, mỗi máy một bản.

Ưu tiên phiên bản khi phim có nhiều bản: Lồng tiếng → Thuyết minh → Vietsub; bản kế tiếp làm
dự phòng nếu bản chính hỏng trên server (tra thêm kkphim/phimapi.com cho tvhay, tvphim, motchill).
