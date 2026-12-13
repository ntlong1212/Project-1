#include "../include/AppController.h"
#include "../include/DateUtils.h"
#include "../include/LinkedList.h"
#include "../include/StorageBridge.h"
#include "../include/ConsoleView.h"

#include <conio.h>
#include <cctype>
#include <iostream>
#include <sstream>
#include <string>
#include <cstdio>

// Mã phím điều hướng chuẩn trên Windows Console (_getch)
static const int KEY_ENTER = 13;
static const int KEY_ESCAPE = 27;
static const int KEY_ARROW_PREFIX_1 = 0;
static const int KEY_ARROW_PREFIX_2 = 224;
static const int KEY_UP = 72;
static const int KEY_DOWN = 80;
static const int KEY_LEFT = 75;
static const int KEY_RIGHT = 77;

static std::string trimString(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

// Kiểm tra chuỗi chỉ gồm các chữ số dương (0..9)
static bool isDigitsOnly(const std::string& s) {
    if (s.empty()) return false;
    for (size_t i = 0; i < s.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(s[i]))) {
            return false;
        }
    }
    return true;
}

// Đồng bộ lại selectedDate khi người dùng chuyển tháng/năm bằng phím mũi tên hoặc [M]
static void syncSelectedDateAfterMonthChange(ViewState& state) {
    if (state.viewedMonth == state.currentDate.month &&
        state.viewedYear == state.currentDate.year) {
        // Khi quay về đúng tháng hiện hành, ngầm định chọn ngày hiện hành
        state.selectedDate = state.currentDate;
    } else {
        int maxDay = getDaysInMonth(state.viewedMonth, state.viewedYear);
        int day = state.selectedDate.day;
        if (day > maxDay) day = maxDay;
        if (day < 1) day = 1;
        state.selectedDate = Date(day, state.viewedMonth, state.viewedYear);
    }
}

// Xử lý chức năng [M]: Nhập Tháng, Năm bất kỳ để hiển thị lịch
static void handleInputMonthYear(ViewState& state) {
    setCursorVisible(true);
    std::cout << "\n\n  [NHAP THANG & NAM] Nhap thang va nam (vd: 4 2014): " << std::flush;
    std::string line;
    std::getline(std::cin, line);
    setCursorVisible(false);

    line = trimString(line);
    if (line.empty()) {
        state.statusMessage = "Da huy thao tac nhap thang/nam.";
        state.isErrorStatus = false;
        return;
    }

    // Cho phép nhập "4 2014" hoặc "4/2014" hoặc "04-2014"
    for (size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '/' || line[i] == '-') line[i] = ' ';
    }

    std::istringstream iss(line);
    int m = 0, y = 0;
    std::string extra;
    if (!(iss >> m >> y) || (iss >> extra) || m < 1 || m > 12 || y < 1900 || y > 9999) {
        state.statusMessage = "Thang hoac nam khong hop le! Vui long nhap thang (1..12) va nam (1900..9999).";
        state.isErrorStatus = true;
        return;
    }

    state.viewedMonth = m;
    state.viewedYear = y;
    syncSelectedDateAfterMonthChange(state);

    char msg[128];
    std::snprintf(msg, sizeof(msg), "Da chuyen sang lich thang %02d/%04d.", m, y);
    state.statusMessage = msg;
    state.isErrorStatus = false;
}

// Xử lý chức năng [D]: Chỉ chọn 1 ngày nằm trong Tháng/Năm đang hiển thị trên lịch
static void handleSelectDate(ViewState& state) {
    int maxDay = getDaysInMonth(state.viewedMonth, state.viewedYear);
    char promptBuf[128];
    std::snprintf(
        promptBuf,
        sizeof(promptBuf),
        "\n\n  [CHON NGAY] Nhap ngay trong thang %02d/%04d (1..%d): ",
        state.viewedMonth,
        state.viewedYear,
        maxDay
    );

    setCursorVisible(true);
    std::cout << promptBuf << std::flush;
    std::string line;
    std::getline(std::cin, line);
    setCursorVisible(false);

    line = trimString(line);
    if (line.empty()) {
        state.statusMessage = "Da huy thao tac chon ngay.";
        state.isErrorStatus = false;
        return;
    }

    // Kiểm tra nghiêm ngặt: chỉ cho phép nhập duy nhất 1 số ngày trong tháng/năm hiện tại
    int day = 0;
    bool validSingleDay = false;
    if (isDigitsOnly(line) && line.size() <= 2) {
        std::istringstream iss(line);
        if ((iss >> day) && day >= 1 && day <= maxDay) {
            validSingleDay = true;
        }
    }

    if (!validSingleDay) {
        char errBuf[200];
        std::snprintf(
            errBuf,
            sizeof(errBuf),
            "Chi duoc nhap 1 so ngay (1..%d) trong thang %02d/%04d! De doi thang/nam, dung [M] hoac mui ten.",
            maxDay,
            state.viewedMonth,
            state.viewedYear
        );
        state.statusMessage = errBuf;
        state.isErrorStatus = true;
        return;
    }

    state.selectedDate = Date(day, state.viewedMonth, state.viewedYear);

    char msg[128];
    std::snprintf(
        msg,
        sizeof(msg),
        "Da chon ngay %02d/%02d/%04d tren lich.",
        state.selectedDate.day,
        state.selectedDate.month,
        state.selectedDate.year
    );
    state.statusMessage = msg;
    state.isErrorStatus = false;
}

// Xử lý chức năng [A]: Thêm sự kiện trực tiếp cho ngày đang được chọn [dd] trên lịch
static void handleAddEvent(CalendarManager& cal, ViewState& state) {
    Date targetDate = state.selectedDate;

    // Kiểm tra ràng buộc đề bài ngay lập tức: Không quá +3 năm tương lai và không trước -1 năm quá khứ
    std::string constraintErr;
    if (!canAddEventOnDate(targetDate, state.currentDate, constraintErr)) {
        state.statusMessage = constraintErr;
        state.isErrorStatus = true;
        return;
    }

    char headerBuf[128];
    std::snprintf(
        headerBuf,
        sizeof(headerBuf),
        "\n\n  === THEM SU KIEN CHO NGAY %02d/%02d/%04d ===\n",
        targetDate.day,
        targetDate.month,
        targetDate.year
    );

    setCursorVisible(true);
    std::cout << headerBuf;
    std::cout << "  1. Nhap gio bat dau (hh mm hoac hh:mm, vd: 08 30): " << std::flush;
    std::string timeLine;
    std::getline(std::cin, timeLine);
    timeLine = trimString(timeLine);
    if (timeLine.empty()) {
        setCursorVisible(false);
        state.statusMessage = "Da huy thao tac them su kien.";
        state.isErrorStatus = false;
        return;
    }

    for (size_t i = 0; i < timeLine.size(); ++i) {
        if (timeLine[i] == ':') timeLine[i] = ' ';
    }

    std::istringstream timeIss(timeLine);
    int hh = -1, mm = -1;
    std::string extra;
    if (!(timeIss >> hh >> mm) || (timeIss >> extra) || !isValidTime(Time(hh, mm))) {
        setCursorVisible(false);
        state.statusMessage = "Gio bat dau khong hop le! Gio tu 00..23, phut tu 00..59.";
        state.isErrorStatus = true;
        return;
    }

    std::cout << "  2. Nhap noi dung can ghi nho: " << std::flush;
    std::string content;
    std::getline(std::cin, content);
    setCursorVisible(false);

    content = trimString(content);
    if (content.empty()) {
        state.statusMessage = "Noi dung su kien khong duoc de trong!";
        state.isErrorStatus = true;
        return;
    }

    // Nạp vào Danh sách liên kết C++ (DayNode -> EventNode)
    addEvent(cal, targetDate, Time(hh, mm), content);

    // Đồng bộ xuống SQLite Database & Backup TXT
    bool saved = saveCalendarData(cal, &state.backendStatus);

    char msg[256];
    if (saved) {
        std::snprintf(
            msg,
            sizeof(msg),
            "Da them ghi nho luc %02d:%02d ngay %02d/%02d/%04d va luu du lieu!",
            hh,
            mm,
            targetDate.day,
            targetDate.month,
            targetDate.year
        );
        state.statusMessage = msg;
        state.isErrorStatus = false;
    } else {
        std::snprintf(
            msg,
            sizeof(msg),
            "Da them tren RAM (%02d:%02d %02d/%02d/%04d) NHUNG LUU DU LIEU THAT BAI!",
            hh,
            mm,
            targetDate.day,
            targetDate.month,
            targetDate.year
        );
        state.statusMessage = msg;
        state.isErrorStatus = true;
    }
}

// Xử lý chức năng [X]: Xóa sự kiện trong ngày đang chọn
static void handleDeleteEvent(CalendarManager& cal, ViewState& state) {
    int totalInDay = countEventsOnDate(cal, state.selectedDate);
    if (totalInDay == 0) {
        state.statusMessage = "Ngay dang chon khong co su kien nao de xoa!";
        state.isErrorStatus = true;
        return;
    }

    char promptBuf[128];
    std::snprintf(
        promptBuf,
        sizeof(promptBuf),
        "\n\n  [XOA SU KIEN] Nhap so thu tu su kien can xoa (1..%d): ",
        totalInDay
    );

    setCursorVisible(true);
    std::cout << promptBuf << std::flush;
    std::string line;
    std::getline(std::cin, line);
    setCursorVisible(false);

    line = trimString(line);
    if (line.empty()) {
        state.statusMessage = "Da huy thao tac xoa su kien.";
        state.isErrorStatus = false;
        return;
    }

    int idx = 0;
    std::istringstream iss(line);
    std::string extra;
    if (!isDigitsOnly(line) || !(iss >> idx) || (iss >> extra) || idx < 1 || idx > totalInDay) {
        state.statusMessage = "So thu tu su kien khong hop le!";
        state.isErrorStatus = true;
        return;
    }

    if (removeEventByIndex(cal, state.selectedDate, idx)) {
        bool saved = saveCalendarData(cal, &state.backendStatus);
        if (saved) {
            state.statusMessage = "Da xoa su kien khoi Danh sach lien ket va cap nhat du lieu!";
            state.isErrorStatus = false;
        } else {
            state.statusMessage = "Da xoa tren RAM NHUNG CAP NHAT DU LIEU LUU TRU THAT BAI!";
            state.isErrorStatus = true;
        }
    } else {
        state.statusMessage = "Khong the xoa su kien.";
        state.isErrorStatus = true;
    }
}

void runCalendarApp() {
    CalendarManager cal;
    ViewState state;

    // 1. Lấy ngày hiện hành của hệ thống; ngầm định hiển thị tháng và ghi nhớ của ngày hiện hành
    state.currentDate = getCurrentDate();
    state.selectedDate = state.currentDate;
    state.viewedMonth = state.currentDate.month;
    state.viewedYear = state.currentDate.year;
    state.blueBoxTheme = true;

    // 2. Nạp danh sách liên kết từ Database / Backup TXT (tự động xóa sự kiện cũ > 1 năm)
    bool loadedOk = loadCalendarData(
        cal,
        state.currentDate,
        state.autoPurgedCountOnStartup,
        state.backendStatus
    );
    if (!loadedOk) {
        state.statusMessage = "Canh bao: Khong the doc du lieu luu tru! Khong ghi de DB de bao ve du lieu cu.";
        state.isErrorStatus = true;
    }

    // 3. Khởi tạo màn hình ứng dụng (Alternate Screen Buffer - không lưu log rác khi điều hướng)
    initConsoleUI();

    bool isRunning = true;
    bool exitSavedOk = true;
    while (isRunning) {
        renderMainScreen(cal, state);

        int ch = _getch();
        if (ch == KEY_ARROW_PREFIX_1 || ch == KEY_ARROW_PREFIX_2) {
            int arrow = _getch();
            state.statusMessage = "";
            if (arrow == KEY_LEFT) {
                if (state.viewedYear > MIN_VALID_YEAR || state.viewedMonth > 1) {
                    state.viewedMonth--;
                    if (state.viewedMonth < 1) {
                        state.viewedMonth = 12;
                        state.viewedYear--;
                    }
                    syncSelectedDateAfterMonthChange(state);
                }
            } else if (arrow == KEY_RIGHT) {
                if (state.viewedYear < MAX_VALID_YEAR || state.viewedMonth < 12) {
                    state.viewedMonth++;
                    if (state.viewedMonth > 12) {
                        state.viewedMonth = 1;
                        state.viewedYear++;
                    }
                    syncSelectedDateAfterMonthChange(state);
                }
            } else if (arrow == KEY_UP) {
                if (state.viewedYear < MAX_VALID_YEAR) {
                    state.viewedYear++;
                    syncSelectedDateAfterMonthChange(state);
                }
            } else if (arrow == KEY_DOWN) {
                if (state.viewedYear > MIN_VALID_YEAR) {
                    state.viewedYear--;
                    syncSelectedDateAfterMonthChange(state);
                }
            }
            continue;
        }

        switch (ch) {
            case 'm':
            case 'M':
                handleInputMonthYear(state);
                break;

            case 'd':
            case 'D':
                handleSelectDate(state);
                break;

            case 'v':
            case 'V':
            case KEY_ENTER: {
                state.statusMessage = "";
                bool viewingDay = true;
                while (viewingDay) {
                    renderSelectedDayEventsScreen(cal, state);
                    int subKey = _getch();
                    if (subKey == KEY_ARROW_PREFIX_1 || subKey == KEY_ARROW_PREFIX_2) {
                        _getch(); // Đọc bỏ mã mở rộng của phím mũi tên
                        viewingDay = false;
                    } else if (subKey == 'a' || subKey == 'A') {
                        handleAddEvent(cal, state);
                    } else if (subKey == 'x' || subKey == 'X') {
                        handleDeleteEvent(cal, state);
                    } else {
                        viewingDay = false;
                    }
                }
                state.statusMessage = "";
                break;
            }

            case 'a':
            case 'A':
                handleAddEvent(cal, state);
                break;

            case 'x':
            case 'X':
                handleDeleteEvent(cal, state);
                break;

            case 'r':
            case 'R':
                renderEventsWithin1YearScreen(cal, state.currentDate);
                _getch();
                state.statusMessage = "";
                break;

            case 't':
            case 'T': {
                state.currentDate = getCurrentDate();
                state.selectedDate = state.currentDate;
                state.viewedMonth = state.currentDate.month;
                state.viewedYear = state.currentDate.year;
                int purgedNow = purgeExpiredEvents(cal, state.currentDate);
                if (purgedNow > 0) {
                    bool saved = saveCalendarData(cal, &state.backendStatus);
                    char purgeMsg[160];
                    if (saved) {
                        std::snprintf(
                            purgeMsg,
                            sizeof(purgeMsg),
                            "Da quay ve Hom nay va tu dong xoa %d su kien vua qua han > 1 nam.",
                            purgedNow
                        );
                        state.statusMessage = purgeMsg;
                        state.isErrorStatus = false;
                    } else {
                        state.statusMessage = "Da quay ve Hom nay nhung luu du lieu sau Auto-Purge that bai!";
                        state.isErrorStatus = true;
                    }
                } else {
                    state.statusMessage = "Da quay ve Ngay hien hanh (Today).";
                    state.isErrorStatus = false;
                }
                break;
            }

            case 'b':
            case 'B':
                state.blueBoxTheme = !state.blueBoxTheme;
                state.statusMessage = state.blueBoxTheme
                    ? "Da bat giao dien Hop Lich Nen Xanh Duong."
                    : "Da chuyen sang giao dien Nen Den Console.";
                state.isErrorStatus = false;
                break;

            case KEY_ESCAPE:
            case 'q':
            case 'Q':
                exitSavedOk = saveCalendarData(cal, &state.backendStatus);
                isRunning = false;
                break;

            default:
                break;
        }
    }

    // 4. Giải phóng toàn bộ bộ nhớ cấp phát động và khôi phục màn hình Console gốc
    freeCalendar(cal);
    restoreConsoleUI();
    if (exitSavedOk) {
        std::cout << "Da luu du lieu (" << state.backendStatus << ") va giai phong bo nho. Tam biet!\n";
    } else {
        std::cout << "[CANH BAO] Khong the luu du lieu khi thoat (" << state.backendStatus
                  << "). Da giai phong bo nho.\n";
    }
}
