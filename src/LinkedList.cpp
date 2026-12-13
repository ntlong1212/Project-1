#include "../include/LinkedList.h"
#include "../include/DateUtils.h"

// Tìm DayNode tương ứng với ngày truyền vào (bản chỉ đọc const-correct)
const DayNode* findDayNode(const CalendarManager& cal, Date date) {
    const DayNode* curr = cal.headDay;
    while (curr != nullptr) {
        int cmp = compareDate(curr->date, date);
        if (cmp == 0) {
            return curr;
        }
        // Vì danh sách DayNode được sắp xếp tăng dần theo ngày,
        // nếu gặp ngày lớn hơn thì có thể dừng tìm kiếm sớm
        if (cmp > 0) {
            break;
        }
        curr = curr->next;
    }
    return nullptr;
}

DayNode* findDayNode(CalendarManager& cal, Date date) {
    DayNode* curr = cal.headDay;
    while (curr != nullptr) {
        int cmp = compareDate(curr->date, date);
        if (cmp == 0) {
            return curr;
        }
        if (cmp > 0) {
            break;
        }
        curr = curr->next;
    }
    return nullptr;
}

bool hasEventsOnDate(const CalendarManager& cal, Date date) {
    const DayNode* dayNode = findDayNode(cal, date);
    return (dayNode != nullptr && dayNode->eventsHead != nullptr);
}

int countEventsOnDate(const CalendarManager& cal, Date date) {
    const DayNode* dayNode = findDayNode(cal, date);
    if (dayNode == nullptr) return 0;

    int count = 0;
    const EventNode* curr = dayNode->eventsHead;
    while (curr != nullptr) {
        count++;
        curr = curr->next;
    }
    return count;
}

// Hàm nội bộ: Lấy DayNode của ngày `date`, nếu chưa có thì tạo mới và chèn đúng thứ tự tăng dần
static DayNode* getOrCreateDayNode(CalendarManager& cal, Date date) {
    DayNode* prev = nullptr;
    DayNode* curr = cal.headDay;

    while (curr != nullptr && compareDate(curr->date, date) < 0) {
        prev = curr;
        curr = curr->next;
    }

    // Nếu ngày đã tồn tại trong danh sách
    if (curr != nullptr && compareDate(curr->date, date) == 0) {
        return curr;
    }

    // Tạo DayNode mới và liên kết vào danh sách
    DayNode* newDay = new DayNode(date);
    if (prev == nullptr) {
        newDay->next = cal.headDay;
        cal.headDay = newDay;
    } else {
        newDay->next = curr;
        prev->next = newDay;
    }
    return newDay;
}

void addEvent(CalendarManager& cal, Date date, Time startTime, const std::string& content) {
    DayNode* dayNode = getOrCreateDayNode(cal, date);
    EventNode* newEvent = new EventNode(startTime, content);

    // Chèn EventNode theo thứ tự giờ bắt đầu (startTime) tăng dần
    EventNode* prev = nullptr;
    EventNode* curr = dayNode->eventsHead;

    while (curr != nullptr && compareTime(curr->startTime, startTime) <= 0) {
        prev = curr;
        curr = curr->next;
    }

    if (prev == nullptr) {
        newEvent->next = dayNode->eventsHead;
        dayNode->eventsHead = newEvent;
    } else {
        newEvent->next = curr;
        prev->next = newEvent;
    }
}

bool removeEventByIndex(CalendarManager& cal, Date date, int index) {
    if (index <= 0) return false;

    DayNode* prevDay = nullptr;
    DayNode* currDay = cal.headDay;

    while (currDay != nullptr && compareDate(currDay->date, date) != 0) {
        prevDay = currDay;
        currDay = currDay->next;
    }

    if (currDay == nullptr) {
        return false; // Không tìm thấy ngày
    }

    // Tìm EventNode ở vị trí index (1-based)
    EventNode* prevEvent = nullptr;
    EventNode* currEvent = currDay->eventsHead;
    int currentIdx = 1;

    while (currEvent != nullptr && currentIdx < index) {
        prevEvent = currEvent;
        currEvent = currEvent->next;
        currentIdx++;
    }

    if (currEvent == nullptr) {
        return false; // Index vượt quá số lượng sự kiện trong ngày
    }

    // Ngắt liên kết và giải phóng EventNode
    if (prevEvent == nullptr) {
        currDay->eventsHead = currEvent->next;
    } else {
        prevEvent->next = currEvent->next;
    }
    delete currEvent;

    // Nếu ngày đó không còn sự kiện nào, xóa luôn DayNode khỏi danh sách ngày
    if (currDay->eventsHead == nullptr) {
        if (prevDay == nullptr) {
            cal.headDay = currDay->next;
        } else {
            prevDay->next = currDay->next;
        }
        delete currDay;
    }

    return true;
}

// Hàm nội bộ: Giải phóng toàn bộ EventNode của 1 DayNode và trả về số lượng node đã xóa
static int freeEventsOfDay(DayNode* dayNode) {
    int removedCount = 0;
    EventNode* curr = dayNode->eventsHead;
    while (curr != nullptr) {
        EventNode* nextEvent = curr->next;
        delete curr;
        curr = nextEvent;
        removedCount++;
    }
    dayNode->eventsHead = nullptr;
    return removedCount;
}

int purgeExpiredEvents(CalendarManager& cal, Date currentDate) {
    int totalPurged = 0;
    DayNode* prev = nullptr;
    DayNode* curr = cal.headDay;

    while (curr != nullptr) {
        if (isExpiredOver1Year(curr->date, currentDate)) {
            DayNode* toDelete = curr;
            curr = curr->next;

            if (prev == nullptr) {
                cal.headDay = curr;
            } else {
                prev->next = curr;
            }

            totalPurged += freeEventsOfDay(toDelete);
            delete toDelete;
        } else {
            prev = curr;
            curr = curr->next;
        }
    }

    return totalPurged;
}

void freeCalendar(CalendarManager& cal) {
    DayNode* currDay = cal.headDay;
    while (currDay != nullptr) {
        DayNode* nextDay = currDay->next;
        freeEventsOfDay(currDay);
        delete currDay;
        currDay = nextDay;
    }
    cal.headDay = nullptr;
}

CalendarManager::~CalendarManager() {
    freeCalendar(*this);
}

