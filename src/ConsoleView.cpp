#include "../include/ConsoleView.h"
#include "../include/DateUtils.h"
#include "../include/LinkedList.h"

#include <windows.h>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <cstdio>

// Các mã màu chuẩn của Win32 Console
static const WORD COLOR_DEFAULT = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
static const WORD COLOR_BRIGHT_WHITE = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY;
static const WORD COLOR_BRIGHT_RED = FOREGROUND_RED | FOREGROUND_INTENSITY;
static const WORD COLOR_BRIGHT_GREEN = FOREGROUND_GREEN | FOREGROUND_INTENSITY;
static const WORD COLOR_BRIGHT_YELLOW = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
static const WORD COLOR_BRIGHT_CYAN = FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY;

// Nền xanh dương đậm giống ảnh đề bài của GV Nguyễn Thị Thu Hương
static const WORD BG_BLUE_BOX = BACKGROUND_BLUE;

static void setConsoleColor(WORD attributes) {
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    SetConsoleTextAttribute(hConsole, attributes);
}

void clearScreen() {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    DWORD count;
    DWORD cellCount;
    COORD homeCoords = { 0, 0 };

    if (hOut == INVALID_HANDLE_VALUE) return;
    if (!GetConsoleScreenBufferInfo(hOut, &csbi)) return;
    cellCount = csbi.dwSize.X * csbi.dwSize.Y;

    FillConsoleOutputCharacter(hOut, (TCHAR)' ', cellCount, homeCoords, &count);
    FillConsoleOutputAttribute(hOut, COLOR_DEFAULT, cellCount, homeCoords, &count);
    SetConsoleCursorPosition(hOut, homeCoords);
}

std::string getMonthName(int month) {
    static const char* months[] = {
        "January", "February", "March", "April", "May", "June",
        "July", "August", "September", "October", "November", "December"
    };
    if (month < 1 || month > 12) return "Unknown";
    return months[month - 1];
}

// Hàm nội bộ: In một dòng có lề trái và màu nền hộp lịch (rộng chuẩn 39 ký tự tính cả viền trong)
static void printBoxLine(const std::string& content35Chars, WORD textAttr, bool blueBoxTheme) {
    WORD bg = blueBoxTheme ? BG_BLUE_BOX : 0;
    std::cout << "    "; // Lề trái ngoài hộp
    setConsoleColor(bg | textAttr);
    std::cout << "  " << content35Chars << "  ";
    setConsoleColor(COLOR_DEFAULT);
    std::cout << "\n";
}

void renderCalendarBox(
    int month,
    int year,
    Date currentDate,
    Date selectedDate,
    const CalendarManager& cal,
    bool blueBoxTheme
) {
    WORD bg = blueBoxTheme ? BG_BLUE_BOX : 0;
    const std::string borderLine = "-----------------------------------"; // Chuẩn 35 dấu gạch ngang

    // Dòng đệm phía trên hộp lịch
    if (blueBoxTheme) {
        printBoxLine("                                   ", COLOR_BRIGHT_WHITE, true);
    }

    // 1. Viền trên
    printBoxLine(borderLine, COLOR_BRIGHT_WHITE, blueBoxTheme);

    // 2. Tiêu đề Tháng , Năm (ví dụ: "           April , 2014            ")
    std::ostringstream titleOss;
    titleOss << getMonthName(month) << " , " << year;
    std::string titleStr = titleOss.str();
    int totalWidth = 35;
    int leftPad = (totalWidth - (int)titleStr.length()) / 2;
    if (leftPad < 0) leftPad = 0;
    int rightPad = totalWidth - leftPad - (int)titleStr.length();
    if (rightPad < 0) rightPad = 0;
    std::string centeredTitle = std::string(leftPad, ' ') + titleStr + std::string(rightPad, ' ');
    printBoxLine(centeredTitle, COLOR_BRIGHT_WHITE, blueBoxTheme);

    // 3. Viền ngăn cách tiêu đề
    printBoxLine(borderLine, COLOR_BRIGHT_WHITE, blueBoxTheme);

    // 4. Hàng tiêu đề Thứ trong tuần: " S    M    T    W    T    F    S   "
    printBoxLine(" S    M    T    W    T    F    S   ", COLOR_BRIGHT_WHITE, blueBoxTheme);

    // 5. Vẽ lưới các ngày trong tháng (7 cột, mỗi cột rộng đúng 5 ký tự: " %02d  ")
    int daysInMonth = getDaysInMonth(month, year);
    int startCol = getDayOfWeek(1, month, year); // 0: Sunday .. 6: Saturday

    std::cout << "    ";
    setConsoleColor(bg | COLOR_BRIGHT_WHITE);
    std::cout << "  ";

    // In các ô trống trước ngày mùng 1
    for (int col = 0; col < startCol; ++col) {
        setConsoleColor(bg | COLOR_BRIGHT_WHITE);
        std::cout << "     ";
    }

    int currentCol = startCol;
    for (int d = 1; d <= daysInMonth; ++d) {
        Date cellDate(d, month, year);
        bool isSunday = (currentCol == 0);
        bool isToday = (compareDate(cellDate, currentDate) == 0);
        bool isSelected = (compareDate(cellDate, selectedDate) == 0);
        bool hasEvent = hasEventsOnDate(cal, cellDate);

        // Chọn màu chữ cho số ngày:
        // - Cột Chủ Nhật (S): Màu Đỏ tươi đúng chuẩn đề bài
        // - Ngày thường: Màu Trắng sáng (hoặc Vàng/Xanh nếu là Today/Selected)
        WORD dayColor = isSunday ? COLOR_BRIGHT_RED : COLOR_BRIGHT_WHITE;
        if (isSelected) {
            dayColor = COLOR_BRIGHT_YELLOW;
        } else if (isToday && !isSunday) {
            dayColor = COLOR_BRIGHT_GREEN;
        }

        // Ký tự đánh dấu nhẹ phía sau số ngày để giữ đúng độ rộng 5 ký tự (" 01  ")
        char prefixChar = ' ';
        char suffixChar = ' ';
        if (isSelected) {
            prefixChar = '[';
            suffixChar = ']';
        } else if (hasEvent) {
            suffixChar = '*';
        }

        setConsoleColor(bg | dayColor);
        char cellBuf[8];
        std::snprintf(cellBuf, sizeof(cellBuf), "%c%02d%c ", prefixChar, d, suffixChar);
        std::cout << cellBuf;

        currentCol++;
        if (currentCol == 7 && d < daysInMonth) {
            // Kết thúc 1 hàng tuần (7 cột)
            setConsoleColor(bg | COLOR_BRIGHT_WHITE);
            std::cout << "  ";
            setConsoleColor(COLOR_DEFAULT);
            std::cout << "\n    ";
            setConsoleColor(bg | COLOR_BRIGHT_WHITE);
            std::cout << "  ";
            currentCol = 0;
        }
    }

    // Bù khoảng trắng cho các cột còn thiếu ở hàng cuối cùng để hộp xanh vuông vức
    if (currentCol > 0 && currentCol < 7) {
        setConsoleColor(bg | COLOR_BRIGHT_WHITE);
        for (int col = currentCol; col < 7; ++col) {
            std::cout << "     ";
        }
    }
    setConsoleColor(bg | COLOR_BRIGHT_WHITE);
    std::cout << "  ";
    setConsoleColor(COLOR_DEFAULT);
    std::cout << "\n";

    // Dòng đệm phía dưới hộp lịch
    if (blueBoxTheme) {
        printBoxLine("                                   ", COLOR_BRIGHT_WHITE, true);
    }
}

void renderMainScreen(const CalendarManager& cal, const ViewState& state) {
    clearScreen();

    // 1. Header thông tin hệ thống
    setConsoleColor(COLOR_BRIGHT_CYAN);
    std::cout << "=====================================================================\n";
    std::cout << "          UNG DUNG LICH & GHI NHO (PROJECT 1 - CALENDAR)             \n";
    std::cout << "=====================================================================\n";
    setConsoleColor(COLOR_DEFAULT);

    std::cout << "  Ngay hien hanh (Today) : ";
    setConsoleColor(COLOR_BRIGHT_GREEN);
    std::printf(
        "%02d/%02d/%04d",
        state.currentDate.day,
        state.currentDate.month,
        state.currentDate.year
    );
    setConsoleColor(COLOR_DEFAULT);
    std::cout << "  |  Luu tru: ";
    setConsoleColor(COLOR_BRIGHT_YELLOW);
    std::cout << state.backendStatus << "\n";
    setConsoleColor(COLOR_DEFAULT);

    if (state.autoPurgedCountOnStartup > 0) {
        setConsoleColor(COLOR_BRIGHT_YELLOW);
        std::cout << "  [Auto-Purge] Da tu dong xoa " << state.autoPurgedCountOnStartup
                  << " su kien cu qua 1 nam truoc ngay hien hanh.\n";
        setConsoleColor(COLOR_DEFAULT);
    }
    std::cout << "\n";

    // 2. Vẽ khung lịch tháng chuẩn đề bài
    renderCalendarBox(
        state.viewedMonth,
        state.viewedYear,
        state.currentDate,
        state.selectedDate,
        cal,
        state.blueBoxTheme
    );

    // Chú thích ký hiệu dưới lịch
    std::cout << "\n    Chu thich: ";
    setConsoleColor(COLOR_BRIGHT_RED);
    std::cout << "Chu Nhat (Do)";
    setConsoleColor(COLOR_DEFAULT);
    std::cout << " | ";
    setConsoleColor(COLOR_BRIGHT_YELLOW);
    std::cout << "[dd] Ngay dang xem";
    setConsoleColor(COLOR_DEFAULT);
    std::cout << " | ";
    setConsoleColor(COLOR_BRIGHT_WHITE);
    std::cout << "dd* Co su kien ghi nho\n";
    setConsoleColor(COLOR_DEFAULT);

    // 3. Khung hiển thị danh sách ghi nhớ (Linked List: DayNode -> EventNode)
    std::cout << "---------------------------------------------------------------------\n";
    std::cout << "  GHI NHO CUA NGAY: ";
    setConsoleColor(COLOR_BRIGHT_YELLOW);
    std::printf(
        "%02d/%02d/%04d",
        state.selectedDate.day,
        state.selectedDate.month,
        state.selectedDate.year
    );
    if (compareDate(state.selectedDate, state.currentDate) == 0) {
        setConsoleColor(COLOR_BRIGHT_GREEN);
        std::cout << " (Ngay hien hanh - Today)";
    }
    setConsoleColor(COLOR_DEFAULT);
    std::cout << "\n---------------------------------------------------------------------\n";

    DayNode* dayNode = findDayNode(cal, state.selectedDate);
    if (dayNode == nullptr || dayNode->eventsHead == nullptr) {
        std::cout << "  (Chua co su kien ghi nho nao cho ngay nay)\n";
    } else {
        EventNode* currEvent = dayNode->eventsHead;
        int idx = 1;
        while (currEvent != nullptr) {
            std::cout << "   ";
            setConsoleColor(COLOR_BRIGHT_CYAN);
            std::printf("[%d] %02d:%02d", idx, currEvent->startTime.hour, currEvent->startTime.minute);
            setConsoleColor(COLOR_DEFAULT);
            std::cout << " - " << currEvent->content << "\n";
            currEvent = currEvent->next;
            idx++;
        }
    }

    // 4. Thông báo trạng thái thao tác (nếu có)
    if (!state.statusMessage.empty()) {
        std::cout << "---------------------------------------------------------------------\n  ";
        setConsoleColor(state.isErrorStatus ? COLOR_BRIGHT_RED : COLOR_BRIGHT_GREEN);
        std::cout << ">> " << state.statusMessage << "\n";
        setConsoleColor(COLOR_DEFAULT);
    }

    // 5. Thanh phím tắt điều khiển
    std::cout << "=====================================================================\n";
    setConsoleColor(COLOR_BRIGHT_WHITE);
    std::cout << "  DIEU HUONG : [<- / ->] Doi Thang   | [Len / Xuong] Doi Nam\n";
    std::cout << "               [M] Nhap Thang, Nam   | [D] Chon Ngay   | [T] Hom nay\n";
    std::cout << "  GHI NHO    : [A] Them su kien      | [X] Xoa su kien | [R] Xem [-1..+1 nam]\n";
    std::cout << "  HE THONG   : [B] Doi mau nen Xanh  | [ESC / Q] Luu & Thoat\n";
    setConsoleColor(COLOR_DEFAULT);
    std::cout << "=====================================================================\n";
    std::cout << "  Bam phim chuc nang de thao tac... ";
}

void renderEventsWithin1YearScreen(const CalendarManager& cal, Date currentDate) {
    clearScreen();
    setConsoleColor(COLOR_BRIGHT_CYAN);
    std::cout << "=====================================================================\n";
    std::cout << "   DANH SACH SU KIEN TRONG KHOANG [-1 NAM, +1 NAM] QUANH HOM NAY     \n";
    std::cout << "=====================================================================\n";
    setConsoleColor(COLOR_DEFAULT);

    std::printf(
        "  Moc ngay hien hanh: %02d/%02d/%04d (Pham vi: +/- 365 ngay)\n",
        currentDate.day,
        currentDate.month,
        currentDate.year
    );
    std::cout << "---------------------------------------------------------------------\n";

    int foundDays = 0;
    int foundEvents = 0;
    DayNode* currDay = cal.headDay;

    while (currDay != nullptr) {
        if (isWithin1YearWindow(currDay->date, currentDate) && currDay->eventsHead != nullptr) {
            foundDays++;
            setConsoleColor(COLOR_BRIGHT_YELLOW);
            std::printf(
                "\n  * Ngay %02d/%02d/%04d",
                currDay->date.day,
                currDay->date.month,
                currDay->date.year
            );
            if (compareDate(currDay->date, currentDate) == 0) {
                setConsoleColor(COLOR_BRIGHT_GREEN);
                std::cout << " [HOM NAY]";
            }
            setConsoleColor(COLOR_DEFAULT);
            std::cout << ":\n";

            EventNode* ev = currDay->eventsHead;
            int idx = 1;
            while (ev != nullptr) {
                foundEvents++;
                std::cout << "      ";
                setConsoleColor(COLOR_BRIGHT_CYAN);
                std::printf("[%d] %02d:%02d", idx, ev->startTime.hour, ev->startTime.minute);
                setConsoleColor(COLOR_DEFAULT);
                std::cout << " - " << ev->content << "\n";
                ev = ev->next;
                idx++;
            }
        }
        currDay = currDay->next;
    }

    if (foundEvents == 0) {
        std::cout << "\n  (Khong co su kien nao trong khoang [-1 nam, +1 nam] quanh ngay hien hanh)\n";
    } else {
        std::cout << "\n---------------------------------------------------------------------\n";
        setConsoleColor(COLOR_BRIGHT_GREEN);
        std::cout << "  Tong cong: " << foundEvents << " su kien tren " << foundDays << " ngay.\n";
        setConsoleColor(COLOR_DEFAULT);
    }

    std::cout << "=====================================================================\n";
    std::cout << "  Nhan phim bat ky de quay lai man hinh Lich... ";
}

