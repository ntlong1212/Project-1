#pragma once

#include <ctime>
#include <string>
#include "Types.h"

// Kiểm tra năm nhuận
inline bool isLeapYear(int year) {
    return (year % 400 == 0) || ((year % 4 == 0) && (year % 100 != 0));
}

// Lấy số ngày trong tháng
inline int getDaysInMonth(int month, int year) {
    if (month == 2) {
        return isLeapYear(year) ? 29 : 28;
    }
    if (month == 4 || month == 6 || month == 9 || month == 11) {
        return 30;
    }
    return 31;
}

// Lấy thứ trong tuần (0: Chủ Nhật, 1: Thứ Hai, ..., 6: Thứ Bảy)
inline int getDayOfWeek(int d, int m, int y) {
    static int t[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    if (m < 3) y -= 1;
    return (y + y/4 - y/100 + y/400 + t[m-1] + d) % 7;
}

// Lấy ngày hiện tại từ hệ thống máy tính
inline Date getCurrentDate() {
    time_t now = time(0);
    tm* ltm = localtime(&now);
    return Date(ltm->tm_mday, 1 + ltm->tm_mon, 1900 + ltm->tm_year);
}

// Đổi ngày thành số ngày tích lũy (quy ước 1 năm = 365 ngày theo gợi ý đề bài)
inline long dateToDays(Date d) {
    long days = d.year * 365L + d.day;
    for (int y = 0; y < d.year; ++y) {
        if (isLeapYear(y)) days++;
    }
    for (int m = 1; m < d.month; ++m) {
        days += getDaysInMonth(m, d.year);
    }
    return days;
}

// Kiểm tra: Không thể nhập sự kiện sau ngày hiện hành 3 năm (3 * 365 ngày)
inline bool isAfter3Years(Date eventDate, Date currentDate) {
    long diff = dateToDays(eventDate) - dateToDays(currentDate);
    return diff > (3 * 365);
}

// Kiểm tra: Sự kiện trước ngày hiện hành hơn 1 năm (> 365 ngày -> sẽ bị xóa tự động)
inline bool isExpiredOver1Year(Date eventDate, Date currentDate) {
    long diff = dateToDays(currentDate) - dateToDays(eventDate);
    return diff > 365;
}

// Kiểm tra: Sự kiện nằm trong khoảng [-1 năm, +1 năm] quanh ngày hiện hành
inline bool isWithin1YearWindow(Date targetDate, Date currentDate) {
    long diff = dateToDays(targetDate) - dateToDays(currentDate);
    return (diff >= -365 && diff <= 365);
}

// Kiểm tra điều kiện hợp lệ khi người dùng thêm mới sự kiện theo đúng ràng buộc đề bài
inline bool canAddEventOnDate(Date eventDate, Date currentDate, std::string& outErrorMsg) {
    if (isExpiredOver1Year(eventDate, currentDate)) {
        outErrorMsg = "Khong the nhap su kien truoc ngay hien hanh qua 1 nam!";
        return false;
    }
    if (isAfter3Years(eventDate, currentDate)) {
        outErrorMsg = "Khong the nhap su kien xay ra sau ngay hien hanh qua 3 nam!";
        return false;
    }
    outErrorMsg = "";
    return true;
}

// Kiểm tra tính hợp lệ của ngày tháng năm
inline bool isValidDate(Date d) {
    if (d.year < 1900 || d.year > 9999) return false;
    if (d.month < 1 || d.month > 12) return false;
    int maxDays = getDaysInMonth(d.month, d.year);
    return (d.day >= 1 && d.day <= maxDays);
}

// Kiểm tra tính hợp lệ của giờ phút
inline bool isValidTime(Time t) {
    return (t.hour >= 0 && t.hour <= 23) && (t.minute >= 0 && t.minute <= 59);
}

// So sánh 2 ngày: trả về < 0 nếu a < b, 0 nếu a == b, > 0 nếu a > b
inline int compareDate(Date a, Date b) {
    if (a.year != b.year) return a.year - b.year;
    if (a.month != b.month) return a.month - b.month;
    return a.day - b.day;
}

// So sánh 2 thời điểm (giờ:phút): trả về < 0 nếu a < b, 0 nếu a == b, > 0 nếu a > b
inline int compareTime(Time a, Time b) {
    if (a.hour != b.hour) return a.hour - b.hour;
    return a.minute - b.minute;
}
