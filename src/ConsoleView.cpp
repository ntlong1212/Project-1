#include "../include/ConsoleView.h"
#include "../include/DateUtils.h"
#include "../include/LinkedList.h"

#include <windows.h>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <cstdio>
#include <cstdlib>

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif

// Các mã màu chuẩn của Win32 Console
static const WORD COLOR_DEFAULT = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
static const WORD COLOR_BRIGHT_WHITE = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY;
static const WORD COLOR_BRIGHT_RED = FOREGROUND_RED | FOREGROUND_INTENSITY;
static const WORD COLOR_BRIGHT_GREEN = FOREGROUND_GREEN | FOREGROUND_INTENSITY;
static const WORD COLOR_BRIGHT_YELLOW = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
static const WORD COLOR_BRIGHT_CYAN = FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY;

// Nền xanh dương đậm giống ảnh đề bài của GV Nguyễn Thị Thu Hương
static const WORD BG_BLUE_BOX = BACKGROUND_BLUE;

// Trạng thái Virtual Terminal (hỗ trợ Alternate Screen Buffer & xóa sạch scrollback)
static bool g_vtEnabled = false;
static DWORD g_originalOutMode = 0;
static bool g_hasOriginalMode = false;

static void setConsoleColor(WORD attributes) {
    if (g_vtEnabled) {
        if (attributes == COLOR_DEFAULT) {
            std::cout << "\x1b[0m";
            return;
        }

        // Màu nền (dùng TrueColor Navy Blue #00008B cho hộp lịch giống hệt ảnh mẫu đề bài)
        if (attributes & BACKGROUND_BLUE) {
            std::cout << "\x1b[48;2;0;0;139m";
        } else {
            std::cout << "\x1b[49m";
        }

        // Màu chữ tương ứng với tổ hợp cờ FOREGROUND_*
        WORD fg = attributes & (FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
        if (fg == COLOR_BRIGHT_RED) {
            std::cout << "\x1b[91m";
        } else if (fg == COLOR_BRIGHT_GREEN) {
            std::cout << "\x1b[92m";
        } else if (fg == COLOR_BRIGHT_YELLOW) {
            std::cout << "\x1b[93m";
        } else if (fg == COLOR_BRIGHT_CYAN) {
            std::cout << "\x1b[96m";
        } else if (fg == COLOR_BRIGHT_WHITE) {
            std::cout << "\x1b[97m";
        } else {
            std::cout << "\x1b[37m";
        }
        return;
    }

    // Chế độ fallback cho CMD/Console đời cũ: luôn flush std::cout trước khi đổi màu Win32
    std::cout.flush();
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    SetConsoleTextAttribute(hConsole, attributes);
}

void setCursorVisible(bool visible) {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut == INVALID_HANDLE_VALUE) return;
    CONSOLE_CURSOR_INFO cursorInfo;
    if (GetConsoleCursorInfo(hOut, &cursorInfo)) {
        cursorInfo.bVisible = visible ? TRUE : FALSE;
        SetConsoleCursorInfo(hOut, &cursorInfo);
    }
}

void initConsoleUI() {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != INVALID_HANDLE_VALUE) {
        DWORD dwMode = 0;
        if (GetConsoleMode(hOut, &dwMode)) {
            g_originalOutMode = dwMode;
            g_hasOriginalMode = true;
            if (SetConsoleMode(hOut, dwMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING)) {
                g_vtEnabled = true;
            }
        }
    }

    if (g_vtEnabled) {
        // Mở màn hình riêng (Alternate Screen Buffer) như ứng dụng TUI thật
        // -> Tuyệt đối không tạo log cũ hay rác trong lịch sử cuộn (scrollback)
        std::cout << "\x1b[?1049h\x1b[2J\x1b[3J\x1b[H" << std::flush;
    } else {
        std::system("cls");
    }
    setCursorVisible(false);
}

void restoreConsoleUI() {
    setConsoleColor(COLOR_DEFAULT);
    setCursorVisible(true);

    if (g_vtEnabled) {
        // Đóng Alternate Screen Buffer, trả lại nguyên vẹn cửa sổ Terminal ban đầu
        std::cout << "\x1b[?1049l" << std::flush;
    } else {
        std::system("cls");
    }

    if (g_hasOriginalMode) {
        HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        if (hOut != INVALID_HANDLE_VALUE) {
            SetConsoleMode(hOut, g_originalOutMode);
        }
    }
}

void clearScreen() {
    std::cout.flush();
    if (g_vtEnabled) {
        // Xóa sạch vùng hiển thị (\x1b[2J), xóa sạch lịch sử cuộn (\x1b[3J) và đưa con trỏ về (0,0) (\x1b[H)
        std::cout << "\x1b[H\x1b[2J\x1b[3J" << std::flush;
    } else {
        std::system("cls");
    }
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
        // - Ngày thường: Màu Trắng sáng (hoặc Vàng/Xanh nếu là Selected/Today)
        WORD dayColor = isSunday ? COLOR_BRIGHT_RED : COLOR_BRIGHT_WHITE;
        if (isSelected) {
            dayColor = COLOR_BRIGHT_YELLOW;
        } else if (isToday && !isSunday) {
            dayColor = COLOR_BRIGHT_GREEN;
        }

        // Ký tự đánh dấu nhẹ để giữ đúng độ rộng 5 ký tự (" 01  ")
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
    setCursorVisible(false);

    // 1. Header thông tin hệ thống
    setConsoleColor(COLOR_BRIGHT_CYAN);
    std::cout << "=====================================================================\n";
    std::cout << "          UNG DUNG LICH & GHI NHO (PROJECT 1 - CALENDAR)             \n";
    std::cout << "=====================================================================\n";
    setConsoleColor(COLOR_DEFAULT);

    char dateBuf[32];
    std::snprintf(
        dateBuf,
        sizeof(dateBuf),
        "%02d/%02d/%04d",
        state.currentDate.day,
        state.currentDate.month,
        state.currentDate.year
    );
    std::cout << "  Ngay hien hanh (Today) : ";
    setConsoleColor(COLOR_BRIGHT_GREEN);
    std::cout << dateBuf;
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

    // 2. Thanh điều hướng & Phím tắt (Đặt ở trên đầu theo góp ý của giảng viên)
    std::cout << "---------------------------------------------------------------------\n";
    setConsoleColor(COLOR_BRIGHT_WHITE);
    std::cout << "  DIEU HUONG : [<- / ->] Doi Thang  | [Len / Xuong] Doi Nam\n";
    std::cout << "               [M] Nhap Thang/Nam | [D] Chon Ngay   | [T] Hom nay\n";
    std::cout << "  GHI NHO    : [V] Xem ngay chon  | [A] Them | [X] Xoa | [R] Xem +-1 nam\n";
    std::cout << "  HE THONG   : [B] Doi nen Xanh/Den   | [ESC / Q] Luu & Thoat\n";
    setConsoleColor(COLOR_DEFAULT);
    std::cout << "=====================================================================\n\n";

    // 3. Khung lịch tháng chuẩn đề bài
    renderCalendarBox(
        state.viewedMonth,
        state.viewedYear,
        state.currentDate,
        state.selectedDate,
        cal,
        state.blueBoxTheme
    );

    // 4. Dòng chú thích ký hiệu ở bên dưới lịch
    std::cout << "\n    Chu thich: ";
    setConsoleColor(COLOR_BRIGHT_RED);
    std::cout << "Chu Nhat (Do)";
    setConsoleColor(COLOR_DEFAULT);
    std::cout << " | ";
    setConsoleColor(COLOR_BRIGHT_YELLOW);
    std::cout << "[dd] Ngay dang chon";
    setConsoleColor(COLOR_DEFAULT);
    std::cout << " | ";
    setConsoleColor(COLOR_BRIGHT_WHITE);
    std::cout << "dd* Co su kien ghi nho\n";
    setConsoleColor(COLOR_DEFAULT);

    // 5. Khung hiển thị danh sách ghi nhớ (Linked List: DayNode -> EventNode) ở dưới cùng
    std::snprintf(
        dateBuf,
        sizeof(dateBuf),
        "%02d/%02d/%04d",
        state.selectedDate.day,
        state.selectedDate.month,
        state.selectedDate.year
    );
    std::cout << "---------------------------------------------------------------------\n";
    std::cout << "  GHI NHO CUA NGAY: ";
    setConsoleColor(COLOR_BRIGHT_YELLOW);
    std::cout << dateBuf;
    if (compareDate(state.selectedDate, state.currentDate) == 0) {
        setConsoleColor(COLOR_BRIGHT_GREEN);
        std::cout << " (Ngay hien hanh - Today)";
    }
    setConsoleColor(COLOR_DEFAULT);
    std::cout << "\n---------------------------------------------------------------------\n";

    const DayNode* dayNode = findDayNode(cal, state.selectedDate);
    if (dayNode == nullptr || dayNode->eventsHead == nullptr) {
        std::cout << "  (Chua co su kien ghi nho nao cho ngay nay)\n";
    } else {
        const EventNode* currEvent = dayNode->eventsHead;
        int idx = 1;
        while (currEvent != nullptr) {
            char timeBuf[32];
            std::snprintf(
                timeBuf,
                sizeof(timeBuf),
                "[%d] %02d:%02d",
                idx,
                currEvent->startTime.hour,
                currEvent->startTime.minute
            );
            std::cout << "   ";
            setConsoleColor(COLOR_BRIGHT_CYAN);
            std::cout << timeBuf;
            setConsoleColor(COLOR_DEFAULT);
            std::cout << " - " << currEvent->content << "\n";
            currEvent = currEvent->next;
            idx++;
        }
    }

    // 6. Thông báo trạng thái thao tác (nếu có) & dòng nhắc phím
    if (!state.statusMessage.empty()) {
        std::cout << "---------------------------------------------------------------------\n  ";
        setConsoleColor(state.isErrorStatus ? COLOR_BRIGHT_RED : COLOR_BRIGHT_GREEN);
        std::cout << ">> " << state.statusMessage << "\n";
        setConsoleColor(COLOR_DEFAULT);
    }

    std::cout << "---------------------------------------------------------------------\n";
    std::cout << "  Bam phim chuc nang de thao tac... " << std::flush;
}

static std::string getWeekdayNameVN(int dow) {
    static const char* names[] = {
        "Chu Nhat", "Thu Hai", "Thu Ba", "Thu Tu", "Thu Nam", "Thu Sau", "Thu Bay"
    };
    if (dow < 0 || dow > 6) return "";
    return names[dow];
}

void renderSelectedDayEventsScreen(const CalendarManager& cal, const ViewState& state) {
    clearScreen();
    setCursorVisible(false);

    Date sel = state.selectedDate;
    Date cur = state.currentDate;
    int dow = getDayOfWeek(sel.day, sel.month, sel.year);
    long diffDays = dateToDays(sel) - dateToDays(cur);
    int totalEvents = countEventsOnDate(cal, sel);

    setConsoleColor(COLOR_BRIGHT_CYAN);
    std::cout << "=====================================================================\n";
    std::cout << "              CHI TIET SU KIEN TRONG NGAY DA CHON                    \n";
    std::cout << "=====================================================================\n";
    setConsoleColor(COLOR_DEFAULT);

    char dateBuf[64];
    std::snprintf(dateBuf, sizeof(dateBuf), "%02d/%02d/%04d", sel.day, sel.month, sel.year);
    std::cout << "  Ngay da chon   : ";
    setConsoleColor(COLOR_BRIGHT_YELLOW);
    std::cout << dateBuf << " (" << getWeekdayNameVN(dow) << ")";
    if (diffDays == 0) {
        setConsoleColor(COLOR_BRIGHT_GREEN);
        std::cout << " [HOM NAY]";
    }
    setConsoleColor(COLOR_DEFAULT);
    std::cout << "\n";

    std::cout << "  Moc thoi gian  : ";
    if (diffDays == 0) {
        std::cout << "Ngay hien hanh (0 ngay)";
    } else if (diffDays > 0) {
        std::cout << "Sau ngay hien hanh " << diffDays << " ngay";
    } else {
        std::cout << "Truoc ngay hien hanh " << (-diffDays) << " ngay";
    }

    if (isExpiredOver1Year(sel, cur)) {
        setConsoleColor(COLOR_BRIGHT_RED);
        std::cout << " [Qua han > 1 nam - Da bi xoa]";
    } else if (isAfter3Years(sel, cur)) {
        setConsoleColor(COLOR_BRIGHT_RED);
        std::cout << " [Vuot qua +3 nam - Khong the them]";
    } else if (isWithin1YearWindow(sel, cur)) {
        setConsoleColor(COLOR_BRIGHT_GREEN);
        std::cout << " [Trong pham vi +-1 nam]";
    } else {
        setConsoleColor(COLOR_BRIGHT_YELLOW);
        std::cout << " [Trong pham vi +1..+3 nam]";
    }
    setConsoleColor(COLOR_DEFAULT);
    std::cout << "\n";

    std::cout << "  Tong so su kien: ";
    setConsoleColor(COLOR_BRIGHT_CYAN);
    std::cout << totalEvents << " su kien\n";
    setConsoleColor(COLOR_DEFAULT);

    std::cout << "---------------------------------------------------------------------\n";
    setConsoleColor(COLOR_BRIGHT_WHITE);
    std::cout << "  STT  |  GIO    |  NOI DUNG SU KIEN\n";
    setConsoleColor(COLOR_DEFAULT);
    std::cout << "---------------------------------------------------------------------\n";

    const DayNode* dayNode = findDayNode(cal, sel);
    if (dayNode == nullptr || dayNode->eventsHead == nullptr) {
        std::cout << "\n  (Chua co su kien ghi nho nao cho ngay nay)\n\n";
    } else {
        const EventNode* ev = dayNode->eventsHead;
        int idx = 1;
        while (ev != nullptr) {
            char rowBuf[64];
            std::snprintf(
                rowBuf,
                sizeof(rowBuf),
                "  [%d]  |  %02d:%02d  |  ",
                idx,
                ev->startTime.hour,
                ev->startTime.minute
            );
            setConsoleColor(COLOR_BRIGHT_CYAN);
            std::cout << rowBuf;
            setConsoleColor(COLOR_BRIGHT_WHITE);
            std::cout << ev->content << "\n";
            setConsoleColor(COLOR_DEFAULT);
            ev = ev->next;
            idx++;
        }
    }

    if (!state.statusMessage.empty()) {
        std::cout << "---------------------------------------------------------------------\n  ";
        setConsoleColor(state.isErrorStatus ? COLOR_BRIGHT_RED : COLOR_BRIGHT_GREEN);
        std::cout << ">> " << state.statusMessage << "\n";
        setConsoleColor(COLOR_DEFAULT);
    }

    std::cout << "=====================================================================\n";
    setConsoleColor(COLOR_BRIGHT_WHITE);
    std::cout << "  Thao tac: [A] Them su kien | [X] Xoa su kien | [Phim khac] Quay lai\n";
    setConsoleColor(COLOR_DEFAULT);
    std::cout << "=====================================================================\n";
    std::cout << "  Chon thao tac... " << std::flush;
}

void renderEventsWithin1YearScreen(const CalendarManager& cal, Date currentDate) {
    clearScreen();
    setCursorVisible(false);

    setConsoleColor(COLOR_BRIGHT_CYAN);
    std::cout << "=====================================================================\n";
    std::cout << "   DANH SACH SU KIEN TRONG KHOANG [-1 NAM, +1 NAM] QUANH HOM NAY     \n";
    std::cout << "=====================================================================\n";
    setConsoleColor(COLOR_DEFAULT);

    char dateBuf[32];
    std::snprintf(
        dateBuf,
        sizeof(dateBuf),
        "%02d/%02d/%04d",
        currentDate.day,
        currentDate.month,
        currentDate.year
    );
    std::cout << "  Moc ngay hien hanh: " << dateBuf << " (Pham vi: +/- 365 ngay)\n";
    std::cout << "---------------------------------------------------------------------\n";

    int foundDays = 0;
    int foundEvents = 0;
    DayNode* currDay = cal.headDay;

    while (currDay != nullptr) {
        if (isWithin1YearWindow(currDay->date, currentDate) && currDay->eventsHead != nullptr) {
            foundDays++;
            std::snprintf(
                dateBuf,
                sizeof(dateBuf),
                "%02d/%02d/%04d",
                currDay->date.day,
                currDay->date.month,
                currDay->date.year
            );
            setConsoleColor(COLOR_BRIGHT_YELLOW);
            std::cout << "\n  * Ngay " << dateBuf;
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
                char timeBuf[32];
                std::snprintf(
                    timeBuf,
                    sizeof(timeBuf),
                    "[%d] %02d:%02d",
                    idx,
                    ev->startTime.hour,
                    ev->startTime.minute
                );
                std::cout << "      ";
                setConsoleColor(COLOR_BRIGHT_CYAN);
                std::cout << timeBuf;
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
    std::cout << "  Nhan phim bat ky de quay lai man hinh Lich... " << std::flush;
}
