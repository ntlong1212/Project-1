#include "../include/StorageBridge.h"
#include "../include/LinkedList.h"
#include "../include/DateUtils.h"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <direct.h>

// Xóa khoảng trắng thừa hoặc ký tự xuống dòng ở cuối chuỗi
static std::string trimRight(const std::string& s) {
    size_t end = s.find_last_not_of(" \t\r\n");
    return (end == std::string::npos) ? "" : s.substr(0, end + 1);
}

static std::string trimLeft(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    return (start == std::string::npos) ? "" : s.substr(start);
}

// Kiểm tra một file có tồn tại hay không
static bool fileExists(const std::string& path) {
    std::ifstream f(path.c_str());
    return f.good();
}

// Tự động tìm đường dẫn gốc (hỗ trợ cả khi chạy từ thư mục gốc Project hoặc từ bin/Debug)
static std::string resolveBasePrefix() {
    if (fileExists("scripts/storage_service.py")) {
        return "";
    }
    if (fileExists("../scripts/storage_service.py")) {
        return "../";
    }
    if (fileExists("../../scripts/storage_service.py")) {
        return "../../";
    }
    return "";
}

static std::string getScriptPath() {
    return resolveBasePrefix() + "scripts/storage_service.py";
}

static std::string getBackupTxtPath() {
    std::string prefix = resolveBasePrefix();
    std::string dataDir = prefix + "data";
    _mkdir(dataDir.c_str());
    return dataDir + "/calendar_backup.txt";
}

// Phân tích 1 dòng dữ liệu theo giao thức phẳng (DATE d m y / EVENT hh mm content)
// và nạp vào Danh sách liên kết C++
static void parseProtocolLine(
    const std::string& rawLine,
    CalendarManager& cal,
    Date& currentParsingDate,
    bool& hasActiveDate,
    int& loadedEventsCount
) {
    std::string line = trimLeft(trimRight(rawLine));
    if (line.empty() || line[0] == '#') {
        return;
    }

    std::istringstream iss(line);
    std::string tag;
    iss >> tag;

    if (tag == "DATE") {
        int d = 0, m = 0, y = 0;
        if (iss >> d >> m >> y) {
            Date candidate(d, m, y);
            if (isValidDate(candidate)) {
                currentParsingDate = candidate;
                hasActiveDate = true;
            } else {
                hasActiveDate = false;
            }
        }
    } else if (tag == "EVENT" && hasActiveDate) {
        int h = 0, minute = 0;
        if (iss >> h >> minute) {
            std::string content;
            std::getline(iss, content);
            content = trimLeft(trimRight(content));
            Time t(h, minute);
            if (isValidTime(t) && !content.empty()) {
                addEvent(cal, currentParsingDate, t, content);
                loadedEventsCount++;
            }
        }
    }
}

// Đọc dữ liệu từ file dự phòng calendar_backup.txt
static bool loadFromBackupTxt(CalendarManager& cal, int& loadedEventsCount) {
    loadedEventsCount = 0;
    std::string txtPath = getBackupTxtPath();
    std::ifstream inFile(txtPath.c_str());
    if (!inFile.is_open()) {
        return false;
    }

    Date currentParsingDate;
    bool hasActiveDate = false;
    std::string line;
    while (std::getline(inFile, line)) {
        parseProtocolLine(line, cal, currentParsingDate, hasActiveDate, loadedEventsCount);
    }
    inFile.close();
    return true;
}

// Ghi dữ liệu từ Danh sách liên kết C++ ra file dự phòng calendar_backup.txt
static bool saveToBackupTxt(const CalendarManager& cal) {
    std::string txtPath = getBackupTxtPath();
    std::ofstream outFile(txtPath.c_str(), std::ios::out | std::ios::trunc);
    if (!outFile.is_open()) {
        return false;
    }

    outFile << "# Calendar Backup Data (Synced with C++ Linked List & SQLite DB)\n";
    DayNode* currDay = cal.headDay;
    while (currDay != nullptr) {
        outFile << "DATE "
                << currDay->date.day << " "
                << currDay->date.month << " "
                << currDay->date.year << "\n";

        EventNode* currEvent = currDay->eventsHead;
        while (currEvent != nullptr) {
            outFile << "EVENT "
                    << std::setw(2) << std::setfill('0') << currEvent->startTime.hour << " "
                    << std::setw(2) << std::setfill('0') << currEvent->startTime.minute << " "
                    << currEvent->content << "\n";
            currEvent = currEvent->next;
        }
        currDay = currDay->next;
    }
    outFile.close();
    return true;
}

// Thử nạp dữ liệu từ SQLite Database thông qua Python Pipe (_popen)
static bool tryLoadFromPythonSQLite(CalendarManager& cal, int& loadedEventsCount) {
    loadedEventsCount = 0;
    std::string scriptPath = getScriptPath();
    if (!fileExists(scriptPath)) {
        return false;
    }

    std::string cmd = "python -B \"" + scriptPath + "\" load 2>nul";
    FILE* pipe = _popen(cmd.c_str(), "r");
    if (!pipe) {
        return false;
    }

    char buffer[1024];
    bool statusOk = false;
    Date currentParsingDate;
    bool hasActiveDate = false;

    while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
        std::string line = trimRight(std::string(buffer));
        if (line == "STATUS OK") {
            statusOk = true;
            continue;
        }
        if (line == "END") {
            break;
        }
        if (statusOk) {
            parseProtocolLine(line, cal, currentParsingDate, hasActiveDate, loadedEventsCount);
        }
    }

    int exitCode = _pclose(pipe);
    return (statusOk && exitCode == 0);
}

// Thử lưu dữ liệu từ Danh sách liên kết C++ xuống SQLite Database thông qua Python Pipe (_popen)
static bool trySaveToPythonSQLite(const CalendarManager& cal) {
    std::string scriptPath = getScriptPath();
    if (!fileExists(scriptPath)) {
        return false;
    }

    std::string cmd = "python -B \"" + scriptPath + "\" save 2>nul";
    FILE* pipe = _popen(cmd.c_str(), "w");
    if (!pipe) {
        return false;
    }

    DayNode* currDay = cal.headDay;
    while (currDay != nullptr) {
        fprintf(
            pipe,
            "DATE %d %d %d\n",
            currDay->date.day,
            currDay->date.month,
            currDay->date.year
        );

        EventNode* currEvent = currDay->eventsHead;
        while (currEvent != nullptr) {
            fprintf(
                pipe,
                "EVENT %02d %02d %s\n",
                currEvent->startTime.hour,
                currEvent->startTime.minute,
                currEvent->content.c_str()
            );
            currEvent = currEvent->next;
        }
        currDay = currDay->next;
    }
    fprintf(pipe, "END\n");

    int exitCode = _pclose(pipe);
    return (exitCode == 0);
}

bool loadCalendarData(
    CalendarManager& cal,
    Date currentDate,
    int& outPurgedCount,
    std::string& outBackendStatus
) {
    freeCalendar(cal);
    outPurgedCount = 0;

    int loadedFromDb = 0;
    bool sqliteSuccess = tryLoadFromPythonSQLite(cal, loadedFromDb);

    if (sqliteSuccess) {
        // Nếu DB mới khởi tạo lần đầu đang trống nhưng file backup .txt có dữ liệu -> tự động đồng bộ vào DB
        //if (loadedFromDb == 0) {
            //int loadedFromTxt = 0;
            //loadFromBackupTxt(cal, loadedFromTxt);
        //}
        //outBackendStatus = "Hybrid SQLite DB (Python) + TXT Backup";
        outBackendStatus = "SQLite DB Only (Python)";
    } else {
        //int loadedFromTxt = 0;
        //loadFromBackupTxt(cal, loadedFromTxt);
        //outBackendStatus = "Fallback Mode (data/calendar_backup.txt)";
        outBackendStatus = "SQLite DB Error";
    }

    // Thực thi yêu cầu đề bài: Tự động xóa các sự kiện trước ngày hiện hành quá 1 năm trên Linked List C++
    outPurgedCount = purgeExpiredEvents(cal, currentDate);

    // Đồng bộ lại trạng thái sạch xuống cả SQLite DB và file Backup TXT
    saveCalendarData(cal);

    return true;
}

bool saveCalendarData(const CalendarManager& cal, std::string* outBackendStatus) {
    //bool txtOk = saveToBackupTxt(cal);
    bool sqliteOk = trySaveToPythonSQLite(cal);

    if (outBackendStatus != nullptr) {
        //if (sqliteOk) {
            //*outBackendStatus = "Hybrid SQLite DB (Python) + TXT Backup";
        //} else if (txtOk) {
            //*outBackendStatus = "Fallback Mode (data/calendar_backup.txt)";
        //} else {
            //*outBackendStatus = "Storage Error";
        //}
        *outBackendStatus = sqliteOk ? "SQLite DB Only (Python)" : "Storage Error";
    }

    return sqliteOk ;//|| txtOk;
}

