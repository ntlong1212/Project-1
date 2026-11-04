#pragma once

#include <string>
#include "Types.h"

// Nạp dữ liệu vào Danh sách liên kết C++ (Ưu tiên SQLite qua Python, tự động Fallback sang file .txt)
// Sau khi nạp xong, tự động gọi purgeExpiredEvents() trên C++ để lọc bỏ sự kiện cũ > 1 năm.
bool loadCalendarData(
    CalendarManager& cal,
    Date currentDate,
    int& outPurgedCount,
    std::string& outBackendStatus
);

// Lưu toàn bộ Danh sách liên kết C++ xuống SQLite Database (qua Python)
// đồng thời ghi bản sao dự phòng ra data/calendar_backup.txt
bool saveCalendarData(
    const CalendarManager& cal,
    std::string* outBackendStatus = nullptr
);

