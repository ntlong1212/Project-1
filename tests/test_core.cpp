#include <cassert>
#include <cstdlib>
#include <iostream>
#include <new>
#include <string>

#include "../include/DateUtils.h"
#include "../include/LinkedList.h"

// Bộ đếm cấp phát/giải phóng bộ nhớ động (chứng minh 0 block rò rỉ trên MinGW-w64)
static bool g_trackMemory = false;
static long g_totalAllocs = 0;
static long g_totalFrees = 0;
static long g_liveAllocs = 0;

void* operator new(std::size_t size) {
    void* ptr = std::malloc(size == 0 ? 1 : size);
    if (!ptr) {
        throw std::bad_alloc();
    }
    if (g_trackMemory) {
        g_totalAllocs++;
        g_liveAllocs++;
    }
    return ptr;
}

void operator delete(void* ptr) noexcept {
    if (!ptr) return;
    if (g_trackMemory) {
        g_totalFrees++;
        g_liveAllocs--;
    }
    std::free(ptr);
}

// Hàm đếm chậm O(year) dùng làm chuẩn đối chiếu cho công thức dateToDays() O(1)
static long naiveDateToDays(Date d) {
    long days = static_cast<long>(d.year) * 365L + d.day;
    for (int y = 0; y < d.year; ++y) {
        if (isLeapYear(y)) days++;
    }
    for (int m = 1; m < d.month; ++m) {
        days += getDaysInMonth(m, d.year);
    }
    return days;
}

static void testDateToDaysO1() {
    long prevDays = dateToDays(Date(1, 1, 1900)) - 1;
    int checkedCount = 0;

    for (int y = 1900; y <= 2500; ++y) {
        for (int m = 1; m <= 12; ++m) {
            int maxD = getDaysInMonth(m, y);
            for (int d = 1; d <= maxD; ++d) {
                Date cur(d, m, y);
                long fastVal = dateToDays(cur);
                assert(fastVal == prevDays + 1);
                if (d == 1 || (m == 2 && d >= 28)) {
                    assert(fastVal == naiveDateToDays(cur));
                }
                prevDays = fastVal;
                checkedCount++;
            }
        }
    }
    std::cout << "[PASS] Test 1: dateToDays() O(1) khop tuyet doi tren "
              << checkedCount << " ngay lien tiep (1900..2500).\n";
}

static void testLeapYearAndSakamoto() {
    // Năm nhuận & tính hợp lệ
    assert(isLeapYear(2000) == true);
    assert(isLeapYear(2024) == true);
    assert(isLeapYear(2028) == true);
    assert(isLeapYear(2027) == false);
    assert(isLeapYear(2100) == false);

    assert(isValidDate(Date(29, 2, 2028)) == true);
    assert(isValidDate(Date(29, 2, 2000)) == true);
    assert(isValidDate(Date(29, 2, 2027)) == false);
    assert(isValidDate(Date(29, 2, 2100)) == false);
    assert(isValidDate(Date(31, 4, 2014)) == false);
    assert(isValidDate(Date(1, 1, 1899)) == false);
    assert(isValidDate(Date(1, 1, 10000)) == false);

    // Khoảng cách băng qua ngày 29/02 năm nhuận vs năm thường
    assert(dateToDays(Date(1, 3, 2028)) - dateToDays(Date(28, 2, 2028)) == 2);
    assert(dateToDays(Date(1, 3, 2027)) - dateToDays(Date(28, 2, 2027)) == 1);

    // Công thức Sakamoto khớp mẫu April , 2014 của đề bài
    assert(getDayOfWeek(1, 4, 2014) == 2);  // Thứ Ba (T)
    assert(getDayOfWeek(6, 4, 2014) == 0);  // Chủ Nhật (S)
    assert(getDayOfWeek(30, 4, 2014) == 3); // Thứ Tư (W)

    // Hợp lệ giờ phút
    assert(isValidTime(Time(0, 0)) == true);
    assert(isValidTime(Time(23, 59)) == true);
    assert(isValidTime(Time(24, 0)) == false);
    assert(isValidTime(Time(12, 60)) == false);
    assert(isValidTime(Time(-1, 30)) == false);

    std::cout << "[PASS] Test 2: Nam nhuan (29/02), isValidDate, isValidTime va Sakamoto (April 2014).\n";
}

static void testExactTimeBoundaries() {
    Date today(14, 12, 2026);
    std::string err;

    // Biên -365 (giữ lại, được phép thêm, nằm trong cửa sổ [-1, +1 năm])
    Date dMinus365(14, 12, 2025);
    assert(dateToDays(dMinus365) - dateToDays(today) == -365);
    assert(isExpiredOver1Year(dMinus365, today) == false);
    assert(isWithin1YearWindow(dMinus365, today) == true);
    assert(canAddEventOnDate(dMinus365, today, err) == true);

    // Biên -366 (quá hạn > 1 năm -> bị xóa & chặn thêm)
    Date dMinus366(13, 12, 2025);
    assert(dateToDays(dMinus366) - dateToDays(today) == -366);
    assert(isExpiredOver1Year(dMinus366, today) == true);
    assert(isWithin1YearWindow(dMinus366, today) == false);
    assert(canAddEventOnDate(dMinus366, today, err) == false);

    // Biên +365 vs +366 (cửa sổ xem [R])
    Date dPlus365(14, 12, 2027);
    Date dPlus366(15, 12, 2027);
    assert(dateToDays(dPlus365) - dateToDays(today) == 365);
    assert(dateToDays(dPlus366) - dateToDays(today) == 366);
    assert(isWithin1YearWindow(dPlus365, today) == true);
    assert(isWithin1YearWindow(dPlus366, today) == false);
    assert(canAddEventOnDate(dPlus366, today, err) == true);

    // Biên +1095 vs +1096 (có đi qua năm nhuận 2028)
    Date dPlus1095(13, 12, 2029);
    Date dPlus1096(14, 12, 2029);
    assert(dateToDays(dPlus1095) - dateToDays(today) == 1095);
    assert(dateToDays(dPlus1096) - dateToDays(today) == 1096);
    assert(isAfter3Years(dPlus1095, today) == false);
    assert(canAddEventOnDate(dPlus1095, today, err) == true);
    assert(isAfter3Years(dPlus1096, today) == true);
    assert(canAddEventOnDate(dPlus1096, today, err) == false);

    std::cout << "[PASS] Test 3: Bien thoi gian chinh xac (Delta = -365/-366, +365/+366, +1095/+1096).\n";
}

static void testLinkedListOperationsAndPurge() {
    Date today(14, 12, 2026);
    Date dOld(13, 12, 2025);      // Delta = -366 (quá hạn)
    Date dEdgeKeep(14, 12, 2025); // Delta = -365 (giữ lại)
    Date dFuture(13, 12, 2029);   // Delta = +1095 (giữ lại)

    CalendarManager cal;

    // Chèn không theo thứ tự ngày & giờ, bao gồm 2 sự kiện cùng giờ 08:00
    addEvent(cal, dFuture, Time(10, 0), "Su kien +1095 ngay");
    addEvent(cal, today, Time(15, 30), "Chieu");
    addEvent(cal, today, Time(8, 0), "Sang A");
    addEvent(cal, today, Time(8, 0), "Sang B (cung gio)");
    addEvent(cal, dOld, Time(9, 0), "Cu 1");
    addEvent(cal, dOld, Time(18, 0), "Cu 2");
    addEvent(cal, dEdgeKeep, Time(7, 30), "Bien -365 giu lai");

    // Kiểm tra thứ tự tăng dần của DayNode
    assert(cal.headDay != nullptr);
    assert(compareDate(cal.headDay->date, dOld) == 0);
    assert(compareDate(cal.headDay->next->date, dEdgeKeep) == 0);
    assert(compareDate(cal.headDay->next->next->date, today) == 0);
    assert(compareDate(cal.headDay->next->next->next->date, dFuture) == 0);
    assert(cal.headDay->next->next->next->next == nullptr);

    // Kiểm tra thứ tự tăng dần và tính ổn định (stable) khi trùng giờ
    const CalendarManager& constCal = cal;
    const DayNode* todayNode = findDayNode(constCal, today);
    assert(todayNode != nullptr);
    assert(countEventsOnDate(constCal, today) == 3);
    assert(todayNode->eventsHead->content == "Sang A");
    assert(todayNode->eventsHead->next->content == "Sang B (cung gio)");
    assert(todayNode->eventsHead->next->next->content == "Chieu");

    // Kiểm tra Auto-Purge (> 365 ngày)
    int purged = purgeExpiredEvents(cal, today);
    assert(purged == 2);
    assert(hasEventsOnDate(constCal, dOld) == false);
    assert(hasEventsOnDate(constCal, dEdgeKeep) == true);
    assert(hasEventsOnDate(constCal, today) == true);
    assert(hasEventsOnDate(constCal, dFuture) == true);

    // Kiểm tra xóa sự kiện sai STT và xóa sự kiện cuối cùng tự hủy DayNode rỗng
    assert(removeEventByIndex(cal, dEdgeKeep, 0) == false);
    assert(removeEventByIndex(cal, dEdgeKeep, 2) == false);
    assert(removeEventByIndex(cal, dEdgeKeep, 1) == true);
    assert(findDayNode(constCal, dEdgeKeep) == nullptr);
    assert(compareDate(cal.headDay->date, today) == 0);

    // Xóa giữa trong ngày hôm nay ("Sang B")
    assert(removeEventByIndex(cal, today, 2) == true);
    assert(countEventsOnDate(constCal, today) == 2);
    assert(findDayNode(constCal, today)->eventsHead->next->content == "Chieu");

    std::cout << "[PASS] Test 4: LinkedList (chen co thu tu, trung gio on dinh, xoa DayNode rong, Auto-Purge).\n";
}

static void testRaiiDestructor() {
    {
        CalendarManager scopedCal;
        addEvent(scopedCal, Date(14, 12, 2026), Time(8, 0), "Scoped 1");
        addEvent(scopedCal, Date(15, 12, 2026), Time(9, 0), "Scoped 2");
        assert(countEventsOnDate(scopedCal, Date(14, 12, 2026)) == 1);
    } // ~CalendarManager() tự động gọi freeCalendar() khi ra khỏi phạm vi
    std::cout << "[PASS] Test 5: CalendarManager RAII destructor tu dong giai phong bo nho.\n";
}

static void testMemoryLeakZero() {
    g_totalAllocs = 0;
    g_totalFrees = 0;
    g_liveAllocs = 0;
    g_trackMemory = true;

    {
        CalendarManager stressCal;
        Date today(14, 12, 2026);
        std::string longDesc = "Noi dung su kien kiem thu cap phat dong heap tren Windows MinGW-w64";

        // Nạp 120 ngày x 4 sự kiện = 480 EventNode (gồm cả ngày quá hạn > 1 năm)
        for (int m = 1; m <= 12; ++m) {
            for (int d = 1; d <= 10; ++d) {
                int year = (m <= 4) ? 2025 : 2026;
                addEvent(stressCal, Date(d, m, year), Time(8, 0), longDesc);
                addEvent(stressCal, Date(d, m, year), Time(10, 30), longDesc);
                addEvent(stressCal, Date(d, m, year), Time(14, 15), longDesc);
                addEvent(stressCal, Date(d, m, year), Time(19, 45), longDesc);
            }
        }

        // Xóa chọn lọc một số sự kiện và xóa toàn bộ 1 ngày để kích hoạt hủy DayNode rỗng
        assert(removeEventByIndex(stressCal, Date(5, 6, 2026), 2) == true);
        for (int k = 0; k < 4; ++k) {
            assert(removeEventByIndex(stressCal, Date(1, 6, 2026), 1) == true);
        }
        assert(findDayNode(stressCal, Date(1, 6, 2026)) == nullptr);

        // Chạy Auto-Purge dọn sạch toàn bộ sự kiện năm 2025 quá hạn > 365 ngày
        int purged = purgeExpiredEvents(stressCal, today);
        assert(purged == 4 * 10 * 4);
    } // Ra khỏi scope -> ~CalendarManager() giải phóng toàn bộ phần còn lại

    g_trackMemory = false;

    assert(g_totalAllocs > 500);
    assert(g_totalAllocs == g_totalFrees);
    assert(g_liveAllocs == 0);

    std::cout << "[PASS] Test 6: Kiem chung ro ri bo nho (operator new/delete): "
              << g_totalAllocs << "/" << g_totalFrees
              << " khoi da giai phong (0 leaked blocks).\n";
}

int main() {
    std::cout << "=====================================================================\n";
    std::cout << "          BO KIEM THU TU DONG (UNIT TESTS - PROJECT 1)               \n";
    std::cout << "=====================================================================\n";

    testDateToDaysO1();
    testLeapYearAndSakamoto();
    testExactTimeBoundaries();
    testLinkedListOperationsAndPurge();
    testRaiiDestructor();
    testMemoryLeakZero();

    std::cout << "---------------------------------------------------------------------\n";
    std::cout << "  KET QUA: TAT CA 6/6 NHOM KIEM THU DEU DAT (100% PASS)!             \n";
    std::cout << "=====================================================================\n";
    return 0;
}
