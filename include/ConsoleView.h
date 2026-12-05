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
    std::string backendStatus;    // Trạng thái lưu trữ (SQLite DB + TXT Backup)
    std::string statusMessage;    // Thông báo thao tác gần nhất cho người dùng
    bool isErrorStatus;           // true nếu thông báo là lỗi (tô màu đỏ), false nếu thành công (màu xanh lá)

    ViewState()
        : viewedMonth(1),
          viewedYear(2026),
          blueBoxTheme(true),
          autoPurgedCountOnStartup(0),
          isErrorStatus(false) {}
};

// Xóa màn hình console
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

// Vẽ toàn bộ màn hình chính của ứng dụng:
// 1. Tiêu đề & Trạng thái kết nối Hybrid (C++ Linked List <-> Python SQLite)
// 2. Hộp lịch tháng chuẩn đề bài (Sunday màu đỏ, highlight ngày hiện hành/đang chọn)
// 3. Khung Ghi nhớ (Notes) của ngày đang chọn (mặc định là ngày hiện hành)
// 4. Bảng phím tắt điều khiển
void renderMainScreen(const CalendarManager& cal, const ViewState& state);

// Hiển thị màn hình xem lại toàn bộ sự kiện trong khoảng [-1 năm, +1 năm] quanh ngày hiện hành
void renderEventsWithin1YearScreen(const CalendarManager& cal, Date currentDate);

