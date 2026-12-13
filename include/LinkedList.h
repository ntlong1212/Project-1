#pragma once

#include <string>
#include "Types.h"

// Tìm nút ngày trong danh sách liên kết (trả về nullptr nếu không tìm thấy)
const DayNode* findDayNode(const CalendarManager& cal, Date date);
DayNode* findDayNode(CalendarManager& cal, Date date);

// Kiểm tra một ngày có sự kiện ghi nhớ nào không
bool hasEventsOnDate(const CalendarManager& cal, Date date);

// Đếm số lượng sự kiện trong một ngày cụ thể
int countEventsOnDate(const CalendarManager& cal, Date date);

// Thêm sự kiện mới vào danh sách liên kết:
// - Tự động tạo DayNode (sắp xếp tăng dần theo ngày) nếu ngày chưa tồn tại
// - Chèn EventNode vào danh sách sự kiện của ngày đó theo thứ tự giờ bắt đầu tăng dần
void addEvent(CalendarManager& cal, Date date, Time startTime, const std::string& content);

// Xóa sự kiện theo số thứ tự (1-based index: 1, 2, 3...) trong một ngày cụ thể
// Nếu sau khi xóa mà ngày đó không còn sự kiện nào, tự động xóa luôn DayNode
bool removeEventByIndex(CalendarManager& cal, Date date, int index);

// Tự động xóa toàn bộ các ngày và sự kiện xảy ra trước ngày hiện hành quá 1 năm (> 365 ngày)
// Trả về tổng số sự kiện đã bị xóa
int purgeExpiredEvents(CalendarManager& cal, Date currentDate);

// Giải phóng toàn bộ bộ nhớ cấp phát động của danh sách liên kết đa cấp
void freeCalendar(CalendarManager& cal);

