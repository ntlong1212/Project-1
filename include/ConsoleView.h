#pragma once

#include <string>
#include "Types.h"

// Cấu hình hiển thị của giao diện Lịch
struct ViewState {
    Date currentDate;             // Ngày hiện hành của hệ thống (Today)
    Date selectedDate;            // Ngày đang được chọn để xem/thêm/xóa ghi nhớ
    int viewedMonth;              // Tháng đang hiển thị trên lưới lịch (1..12)
    int viewedYear;               // Năm đang hiển thị trên lưới lịch
    bool blueBoxTheme;            // true: Nền xanh dương giống ảnh đề bài, false: Nền đen Console
    int autoPurgedCountOnStartup; // Số sự kiện quá hạn (> 1 năm) đã tự động xóa lúc mở app
    std::string backendStatus;    // Trạng thái lưu trữ (SQLite DB / Backup)
    std::string statusMessage;    // Thông báo thao tác gần nhất cho người dùng
    bool isErrorStatus;           // true nếu thông báo là lỗi (tô màu đỏ), false nếu thành công (màu xanh lá)

    ViewState()
        : viewedMonth(1),
          viewedYear(2026),
          blueBoxTheme(true),
          autoPurgedCountOnStartup(0),
          isErrorStatus(false) {}
};

// Khởi tạo giao diện Console dạng ứng dụng (bật Alternate Screen Buffer để không dính log cũ)
void initConsoleUI();

// Khôi phục lại màn hình Console gốc khi thoát ứng dụng
void restoreConsoleUI();

// Ẩn hoặc hiện con trỏ nhấp nháy trên Console
void setCursorVisible(bool visible);

// Xóa sạch toàn bộ màn hình và bộ đệm cuộn (không lưu log thừa)
void clearScreen();

// Lấy tên tiếng Anh của tháng (1 -> "January", ..., 4 -> "April", ..., 12 -> "December")
std::string getMonthName(int month);

// Chỉ vẽ riêng hộp lịch 7 cột chuẩn mẫu đề bài (phục vụ tái sử dụng hoặc in độc lập)
void renderCalendarBox(
    int month,
    int year,
    Date currentDate,
    Date selectedDate,
    const CalendarManager& cal,
    bool blueBoxTheme = true
);

// Vẽ toàn bộ màn hình chính của ứng dụng theo bố cục:
// 1. Tiêu đề & Ngày hiện hành / Trạng thái lưu trữ
// 2. Thanh điều hướng & Phím tắt (đặt ở trên đầu)
// 3. Hộp lịch tháng chuẩn đề bài (Sunday màu đỏ, highlight ngày hiện hành/đang chọn)
// 4. Dòng chú thích ký hiệu & Khung Ghi nhớ (Notes) của ngày đang chọn ở bên dưới
void renderMainScreen(const CalendarManager& cal, const ViewState& state);

// Hiển thị màn hình xem chi tiết toàn bộ sự kiện của ngày đang được chọn trên lịch
void renderSelectedDayEventsScreen(const CalendarManager& cal, const ViewState& state);

// Hiển thị màn hình xem lại toàn bộ sự kiện trong khoảng [-1 năm, +1 năm] quanh ngày hiện hành
void renderEventsWithin1YearScreen(const CalendarManager& cal, Date currentDate);
