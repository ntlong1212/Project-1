#include "../include/AppController.h"
#include "../include/DateUtils.h"
#include "../include/LinkedList.h"
#include "../include/StorageBridge.h"
#include "../include/ConsoleView.h"

#include <conio.h>
#include <iostream>
#include <sstream>
#include <string>
#include <cstdio>

// Mã phím điều hướng chuẩn trên Windows Console (_getch)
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

// Đồng bộ lại selectedDate khi người dùng chuyển tháng/năm bằng phím mũi tên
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
    std::cout << "\n\n  [NHAP THANG & NAM] Nhap thang va nam (vd: 4 2014): ";
    std::string line;
    std::getline(std::cin, line);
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
    if (!(iss >> m >> y) || m < 1 || m > 12 || y < 1900 || y > 9999) {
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

// Xử lý chức năng [D]: Chọn ngày cụ thể để xem ghi nhớ
static void handleSelectDate(ViewState& state) {
    std::cout << "\n\n  [CHON NGAY] Nhap ngay trong thang (vd: 15) hoac dd mm yyyy (vd: 15 4 2014): ";
    std::string line;
    std::getline(std::cin, line);
    line = trimString(line);
    if (line.empty()) {
        state.statusMessage = "Da huy thao tac chon ngay.";
        state.isErrorStatus = false;
        return;
    }

    for (size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '/' || line[i] == '-') line[i] = ' ';
    }

    std::istringstream iss(line);
    int a = 0, b = 0, c = 0;
    Date targetDate;
    if (iss >> a) {
        if (iss >> b >> c) {
            targetDate = Date(a, b, c);
        } else {
            targetDate = Date(a, state.viewedMonth, state.viewedYear);
        }
    } else {
        state.statusMessage = "Dinh dang ngay khong hop le!";
        state.isErrorStatus = true;
        return;
    }

    if (!isValidDate(targetDate)) {
        state.statusMessage = "Ngay thang nam khong ton tai tren lich!";
        state.isErrorStatus = true;
        return;
    }

    state.selectedDate = targetDate;
    state.viewedMonth = targetDate.month;
    state.viewedYear = targetDate.year;

    char msg[128];
    std::snprintf(
        msg,
        sizeof(msg),
        "Dang xem ghi nho cua ngay %02d/%02d/%04d.",
        targetDate.day,
        targetDate.month,
        targetDate.year
    );
    state.statusMessage = msg;
    state.isErrorStatus = false;
}

// Xử lý chức năng [A]: Thêm sự kiện cần ghi nhớ cho 1 ngày
static void handleAddEvent(CalendarManager& cal, ViewState& state) {
    std::cout << "\n\n  === THEM SU KIEN GHI NHO MOI ===\n";
    std::printf(
        "  1. Nhap ngay (dd mm yyyy) [Nhan Enter de chon %02d/%02d/%04d]: ",
        state.selectedDate.day,
        state.selectedDate.month,
        state.selectedDate.year
    );

    std::string dateLine;
    std::getline(std::cin, dateLine);
    dateLine = trimString(dateLine);

    Date targetDate = state.selectedDate;
    if (!dateLine.empty()) {
        for (size_t i = 0; i < dateLine.size(); ++i) {
            if (dateLine[i] == '/' || dateLine[i] == '-') dateLine[i] = ' ';
        }
        std::istringstream iss(dateLine);
        int d = 0, m = 0, y = 0;
        if (!(iss >> d >> m >> y)) {
            state.statusMessage = "Dinh dang ngay khong hop le! Vui long nhap dd mm yyyy.";
            state.isErrorStatus = true;
            return;
        }
        targetDate = Date(d, m, y);
    }

    if (!isValidDate(targetDate)) {
        state.statusMessage = "Ngay thang nam khong hop le!";
        state.isErrorStatus = true;
        return;
    }

    // Kiểm tra ràng buộc đề bài: Không quá +3 năm tương lai và không trước -1 năm quá khứ
    std::string constraintErr;
    if (!canAddEventOnDate(targetDate, state.currentDate, constraintErr)) {
        state.statusMessage = constraintErr;
        state.isErrorStatus = true;
        return;
    }

    std::cout << "  2. Nhap gio bat dau (hh mm hoac hh:mm, vd: 08 30): ";
    std::string timeLine;
    std::getline(std::cin, timeLine);
    timeLine = trimString(timeLine);
    for (size_t i = 0; i < timeLine.size(); ++i) {
        if (timeLine[i] == ':') timeLine[i] = ' ';
    }

    std::istringstream timeIss(timeLine);
    int hh = -1, mm = -1;
    if (!(timeIss >> hh >> mm) || !isValidTime(Time(hh, mm))) {
        state.statusMessage = "Gio bat dau khong hop le! Gio tu 00..23, phut tu 00..59.";
        state.isErrorStatus = true;
        return;
    }

    std::cout << "  3. Nhap noi dung can ghi nho: ";
    std::string content;
    std::getline(std::cin, content);
    content = trimString(content);
    if (content.empty()) {
        state.statusMessage = "Noi dung su kien khong duoc de trong!";
        state.isErrorStatus = true;
        return;
    }

    // Nạp vào Danh sách liên kết C++ (DayNode -> EventNode)
    addEvent(cal, targetDate, Time(hh, mm), content);

    // Đồng bộ xuống SQLite Database (qua Python) và file Backup TXT
    saveCalendarData(cal, &state.backendStatus);

    state.selectedDate = targetDate;
    state.viewedMonth = targetDate.month;
    state.viewedYear = targetDate.year;

    char msg[256];
    std::snprintf(
        msg,
        sizeof(msg),
        "Da them ghi nho luc %02d:%02d ngay %02d/%02d/%04d va luu Database!",
        hh,
        mm,
        targetDate.day,
        targetDate.month,
        targetDate.year
    );
    state.statusMessage = msg;
    state.isErrorStatus = false;
}

// Xử lý chức năng [X]: Xóa sự kiện trong ngày đang chọn
static void handleDeleteEvent(CalendarManager& cal, ViewState& state) {
    int totalInDay = countEventsOnDate(cal, state.selectedDate);
    if (totalInDay == 0) {
        state.statusMessage = "Ngay dang chon khong co su kien nao de xoa!";
        state.isErrorStatus = true;
        return;
    }

    std::printf(
        "\n\n  [XOA SU KIEN] Nhap so thu tu su kien can xoa (1..%d): ",
        totalInDay
    );
    std::string line;
    std::getline(std::cin, line);
    line = trimString(line);
    if (line.empty()) {
        state.statusMessage = "Da huy thao tac xoa su kien.";
        state.isErrorStatus = false;
        return;
    }

    std::istringstream iss(line);
    int idx = 0;
    if (!(iss >> idx) || idx < 1 || idx > totalInDay) {
        state.statusMessage = "So thu tu su kien khong hop le!";
        state.isErrorStatus = true;
        return;
    }

    if (removeEventByIndex(cal, state.selectedDate, idx)) {
        saveCalendarData(cal, &state.backendStatus);
        state.statusMessage = "Da xoa su kien khoi Danh sach lien ket va cap nhat Database!";
        state.isErrorStatus = false;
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

    // 2. Nạp danh sách liên kết từ Database (tự động xóa các sự kiện trước ngày hiện hành > 1 năm)
    loadCalendarData(
        cal,
        state.currentDate,
        state.autoPurgedCountOnStartup,
        state.backendStatus
    );

    bool isRunning = true;
    while (isRunning) {
        renderMainScreen(cal, state);

        int ch = _getch();
        if (ch == KEY_ARROW_PREFIX_1 || ch == KEY_ARROW_PREFIX_2) {
            int arrow = _getch();
            state.statusMessage = "";
            if (arrow == KEY_LEFT) {
                state.viewedMonth--;
                if (state.viewedMonth < 1) {
                    state.viewedMonth = 12;
                    state.viewedYear--;
                }
                syncSelectedDateAfterMonthChange(state);
            } else if (arrow == KEY_RIGHT) {
                state.viewedMonth++;
                if (state.viewedMonth > 12) {
                    state.viewedMonth = 1;
                    state.viewedYear++;
                }
                syncSelectedDateAfterMonthChange(state);
            } else if (arrow == KEY_UP) {
                state.viewedYear++;
                syncSelectedDateAfterMonthChange(state);
            } else if (arrow == KEY_DOWN) {
                if (state.viewedYear > 1900) {
                    state.viewedYear--;
                    syncSelectedDateAfterMonthChange(state);
                }
            }
            continue;
        }

        switch (ch) {
            case 'm':
            case 'M':
            case 'g':
            case 'G':
                handleInputMonthYear(state);
                break;

            case 'd':
            case 'D':
                handleSelectDate(state);
                break;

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
            case 'T':
                state.currentDate = getCurrentDate();
                state.selectedDate = state.currentDate;
                state.viewedMonth = state.currentDate.month;
                state.viewedYear = state.currentDate.year;
                state.statusMessage = "Da quay ve Ngay hien hanh (Today).";
                state.isErrorStatus = false;
                break;

            case 'b':
            case 'B':
                state.blueBoxTheme = !state.blueBoxTheme;
                state.statusMessage = state.blueBoxTheme
                    ? "Da bat giao dien Hop Lich Nen Xanh Duong (giong mau de bai)."
                    : "Da chuyen sang giao dien Nen Den Console.";
                state.isErrorStatus = false;
                break;

            case KEY_ESCAPE:
            case 'q':
            case 'Q':
                saveCalendarData(cal, &state.backendStatus);
                isRunning = false;
                break;

            default:
                break;
        }
    }

    // 3. Giải phóng toàn bộ bộ nhớ cấp phát động của Danh sách liên kết trước khi kết thúc
    freeCalendar(cal);
    clearScreen();
    std::cout << "Da luu du lieu va giai phong bo nho. Tam biet!\n";
}

