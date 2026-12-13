# Ứng Dụng Lịch & Ghi Nhớ (Project 1 - Calendar)

Đồ án môn **Project 1 / Kỹ thuật lập trình - Cấu trúc dữ liệu & Giải thuật**  
**Giảng viên hướng dẫn**: Nguyễn Thị Thu Hương  
**Kiến trúc**: Hybrid C++ (Console UI & Custom Linked List trên RAM) $\leftrightarrow$ Python SQLite Database (`data/calendar.db`) + Dự phòng Text (`data/calendar_backup.txt`).

---

## 1. Cấu Trúc Thư Mục

```text
Project 1/
├── include/                  # Các file Header C++ (.h)
│   ├── Types.h               # Định nghĩa struct Time, Date, EventNode, DayNode, CalendarManager
│   ├── DateUtils.h           # Thuật toán năm nhuận, Sakamoto, khoảng cách ngày (-1 năm / +3 năm)
│   ├── LinkedList.h          # Các phép toán trên Danh sách liên kết đa cấp
│   ├── StorageBridge.h       # Cầu nối IPC Pipe (C++ <-> Python SQLite) & Fallback TXT
│   ├── ConsoleView.h         # Giao diện Console & tô màu Win32 API
│   └── AppController.h       # Vòng lặp điều khiển & bắt phím tắt
├── src/                      # Các file Mã nguồn C++ (.cpp)
│   ├── main.cpp
│   ├── LinkedList.cpp
│   ├── StorageBridge.cpp
│   ├── ConsoleView.cpp
│   └── AppController.cpp
├── scripts/                  # Tầng Database Python & Công cụ kiểm thử
│   ├── database.py           # Quản lý bảng `days` và `events` trong SQLite3
│   ├── storage_service.py    # Giao tiếp dữ liệu với C++ qua stdin/stdout
│   └── db_tools.py           # Công cụ tạo dữ liệu mẫu (seed) & xem thống kê DB (stats)
├── tests/                    # Bộ kiểm thử tự động (Unit & Integration Tests)
│   ├── test_core.cpp         # Kiểm thử biên DateUtils, LinkedList & đo đếm rò rỉ bộ nhớ
│   └── test_hybrid_fallback.cpp # Kiểm thử tích hợp Hybrid & phục hồi cờ .fallback_dirty
└── data/                     # Dữ liệu lưu trữ bền vững
    ├── calendar.db           # Cơ sở dữ liệu SQLite chính
    └── calendar_backup.txt   # File văn bản dự phòng (đồng bộ song song & tự động Fallback)
```

---

## 2. Hướng Dẫn Biên Dịch & Chạy Chương Trình

Mở Terminal (PowerShell hoặc Command Prompt) tại thư mục gốc `Project 1`:

### Cách 1: Biên dịch nhanh bằng `g++` (MinGW)
```powershell
g++ -Wall -Wextra -std=c++11 src/main.cpp src/AppController.cpp src/ConsoleView.cpp src/StorageBridge.cpp src/LinkedList.cpp -o CalendarApp.exe
```
Sau khi biên dịch xong, chạy ứng dụng:
```powershell
.\CalendarApp.exe
```

### Chạy bộ kiểm thử tự động (Unit Tests & Hybrid Fallback)
```powershell
g++ -Wall -Wextra -std=c++11 tests/test_core.cpp src/LinkedList.cpp -o tests/test_core.exe
.\tests\test_core.exe

g++ -Wall -Wextra -std=c++11 tests/test_hybrid_fallback.cpp src/StorageBridge.cpp src/LinkedList.cpp -o tests/test_hybrid_fallback.exe
.\tests\test_hybrid_fallback.exe
```

### Cách 2: Mở trong Code::Blocks
1. Tạo/Mở project Console C++ trong Code::Blocks tại thư mục `Project 1`.
2. Add toàn bộ các file trong `include/` và `src/` vào project.
3. Nhấn **F9 (Build and Run)**.

---

## 3. Kịch Bản Kiểm Thử Toàn Diện (Test Cases Bảo Vệ Đồ Án)

### Bước 1: Tạo dữ liệu mẫu bằng công cụ Python (`db_tools.py`)
Trước khi mở app C++, chạy lệnh sau để nạp sẵn bộ dữ liệu mẫu (bao gồm cả sự kiện quá hạn > 1 năm để test tính năng tự động xóa):
```powershell
python scripts/db_tools.py seed
```
Bạn sẽ thấy bảng thống kê có **5 ngày (7 sự kiện)**, trong đó có 1 sự kiện cũ cách đây hơn 1 năm (ví dụ năm 2025).

### Bước 2: Kiểm thử tính năng Tự động xóa quá hạn > 1 năm (Auto-Purge) & Màn hình mặc định
1. Chạy `.\CalendarApp.exe`.
2. **Kết quả quan sát trên màn hình**:
   - Dòng thông báo màu vàng: `[Auto-Purge] Da tu dong xoa 1 su kien cu qua 1 nam truoc ngay hien hanh.`
   - Lịch hiển thị đúng **tháng hiện hành** và bên dưới ngầm định hiển thị **3 sự kiện ghi nhớ của ngày hôm nay**.
3. Mở một cửa sổ terminal khác, kiểm tra lại Database SQLite:
   ```powershell
   python scripts/db_tools.py stats
   ```
   $\rightarrow$ Sự kiện quá hạn > 1 năm đã được C++ xóa khỏi Danh sách liên kết và đồng bộ xóa luôn trong `calendar.db` cũng như `calendar_backup.txt` (chỉ còn 4 ngày / 6 sự kiện).

### Bước 3: Kiểm thử hiển thị lịch chuẩn ảnh đề bài (`April , 2014`) & Điều hướng phím
1. Trong giao diện `CalendarApp.exe`, bấm phím **`M`** (Nhập Tháng, Năm).
2. Nhập: `4 2014` rồi nhấn `Enter`.
3. **Kết quả quan sát**:
   - Khung lịch màu xanh dương hiển thị `April , 2014`, ngày `01` nằm đúng cột `T` (Thứ Ba), cột Chủ Nhật `S` (`06, 13, 20, 27`) tô **màu đỏ** giống hệt ảnh đề bài của giảng viên.
4. Bấm các phím mũi tên **`←` / `→`** để chuyển qua lại các tháng, **`↑` / `↓`** để tăng/giảm năm.
5. Bấm phím **`B`** để thử chuyển đổi qua lại giữa giao diện **Hộp nền Xanh Dương** và **Nền Đen Console**.
6. Bấm phím **`T`** để lập tức quay về **Ngày hiện hành (Today)**.

### Bước 4: Kiểm thử Chọn ngày trong tháng `[D]` & Thêm sự kiện `[A]` (Ràng buộc +3 năm / -1 năm)
1. **Test chọn ngày trong tháng đang hiển thị (`[D]`)**:
   - Bấm phím **`D`**: chỉ được phép nhập **1 số ngày (`1..maxDay`)** trong tháng/năm đang xem (ví dụ `12`). Nếu cố nhập đầy đủ `12 12 2026` hoặc số ngoài phạm vi tháng (vd `31` trong tháng 4), hệ thống sẽ từ chối và báo lỗi đỏ.
2. **Test chặn nhập quá +3 năm**:
   - Dùng phím **`M`** nhập `1 2031` (hoặc mũi tên **`↑`** tăng quá 3 năm) $\rightarrow$ chọn 1 ngày rồi bấm phím **`A`** (Thêm sự kiện).
   - **Kết quả**: Hệ thống từ chối ngay lập tức và báo lỗi đỏ: `>> Khong the nhap su kien xay ra sau ngay hien hanh qua 3 nam (3 * 365 ngay)!`
3. **Test chặn nhập quá khứ > 1 năm**:
   - Dùng phím **`M`** nhập `1 2024` $\rightarrow$ bấm phím **`A`**.
   - **Kết quả**: Hệ thống từ chối và báo lỗi đỏ: `>> Khong the nhap su kien truoc ngay hien hanh qua 1 nam (365 ngay)!`
4. **Test thêm sự kiện hợp lệ & Tự động sắp xếp theo giờ trên Linked List**:
   - Bấm phím **`T`** để về hôm nay (hoặc dùng `[M]` + `[D]` chọn ngày muốn thêm), sau đó bấm phím **`A`**.
   - Nhập giờ bắt đầu: `07 15`.
   - Nhập nội dung: `Hop nhom som kiem thu CTDL`.
   - **Kết quả**: Sự kiện `07:15` tự động được chèn lên **đầu danh sách** (trước sự kiện `08:00`) nhờ thuật toán chèn có thứ tự trên `EventNode` của C++, đồng thời lưu ngay vào SQLite DB.

### Bước 5: Kiểm thử Xem sự kiện khoảng `[-1 năm, +1 năm]` & Xóa sự kiện
1. Bấm phím **`R`**: Màn hình liệt kê toàn bộ các ngày và sự kiện nằm trong phạm vi `[-365 ngày, +365 ngày]` tính từ ngày hiện hành. Nhấn phím bất kỳ để quay lại.
2. Bấm phím **`X`**: Nhập số thứ tự sự kiện (ví dụ `1`) để xóa sự kiện khỏi ngày đang chọn.
3. Bấm phím **`Q`** hoặc **`ESC`** để lưu và thoát chương trình.

---

## 4. Các Lệnh Tiện Ích Database (`scripts/db_tools.py`)

| Lệnh | Tác dụng |
| :--- | :--- |
| `python scripts/db_tools.py stats` | Xem bảng thống kê toàn bộ các ngày (`DayNode`) và sự kiện (`EventNode`) đang lưu trong `data/calendar.db`. |
| `python scripts/db_tools.py seed` | Khôi phục bộ dữ liệu mẫu để kiểm thử lại từ đầu. |
| `python scripts/db_tools.py clear` | Xóa trắng toàn bộ dữ liệu trong `calendar.db` và `calendar_backup.txt`. |

