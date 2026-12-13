#include "../include/StorageBridge.h"
#include "../include/LinkedList.h"
#include "../include/DateUtils.h"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <direct.h>
#include <windows.h>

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

// Tự động tìm đường dẫn gốc (hỗ trợ chạy từ thư mục Project, bin/Debug hoặc từ bất kỳ thư mục làm việc nào)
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

    char exePath[MAX_PATH];
    DWORD len = GetModuleFileNameA(NULL, exePath, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        std::string fullPath(exePath, len);
        size_t sep = fullPath.find_last_of("\\/");
        if (sep != std::string::npos) {
            std::string exeDir = fullPath.substr(0, sep);
            const char* candidates[] = { "", "/..", "/../.." };
            for (int i = 0; i < 3; ++i) {
                std::string prefix = exeDir + candidates[i] + "/";
                if (fileExists(prefix + "scripts/storage_service.py")) {
                    return prefix;
                }
            }
            return exeDir + "/";
        }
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

static std::string getFallbackDirtyPath() {
    std::string prefix = resolveBasePrefix();
    std::string dataDir = prefix + "data";
    _mkdir(dataDir.c_str());
    return dataDir + "/.fallback_dirty";
}

static void markFallbackDirty() {
    std::string flagPath = getFallbackDirtyPath();
    std::ofstream f(flagPath.c_str(), std::ios::out | std::ios::trunc);
    if (f.is_open()) {
        f << "1\n";
        f.close();
    }
}

static void clearFallbackDirty() {
    std::remove(getFallbackDirtyPath().c_str());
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

// Ghi dữ liệu từ Danh sách liên kết C++ ra file dự phòng calendar_backup.txt theo cơ chế ghi tệp tạm (Atomic Write)
static bool saveToBackupTxt(const CalendarManager& cal) {
    std::string txtPath = getBackupTxtPath();
    std::string tmpPath = txtPath + ".tmp";

    std::ofstream outFile(tmpPath.c_str(), std::ios::out | std::ios::trunc);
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
    outFile.flush();
    bool writeOk = outFile.good();
    outFile.close();

    if (!writeOk) {
        std::remove(tmpPath.c_str());
        return false;
    }

    if (MoveFileExA(tmpPath.c_str(), txtPath.c_str(), MOVEFILE_REPLACE_EXISTING) == 0) {
        std::remove(tmpPath.c_str());
        return false;
    }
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

    // Nếu phiên trước đã lưu ở chế độ Fallback (chỉ ghi được .txt khi SQLite lỗi),
    // ưu tiên nạp từ .txt trước rồi đồng bộ ngược lại sang SQLite để không mất dữ liệu phiên Fallback.
    if (fileExists(getFallbackDirtyPath())) {
        int loadedFromTxt = 0;
        if (loadFromBackupTxt(cal, loadedFromTxt)) {
            outPurgedCount = purgeExpiredEvents(cal, currentDate);
            if (outPurgedCount > 0) {
                saveToBackupTxt(cal);
            }
            if (trySaveToPythonSQLite(cal)) {
                clearFallbackDirty();
                outBackendStatus = "Hybrid SQLite DB (Python) + TXT Backup";
            } else {
                outBackendStatus = "Fallback Mode (data/calendar_backup.txt)";
            }
            return true;
        }
    }

    int loadedFromDb = 0;
    bool sqliteSuccess = tryLoadFromPythonSQLite(cal, loadedFromDb);

    if (sqliteSuccess) {
        bool migratedFromTxt = false;
        // Nếu DB đang trống nhưng file backup .txt có dữ liệu -> tự động đồng bộ vào DB
        if (loadedFromDb == 0) {
            int loadedFromTxt = 0;
            if (loadFromBackupTxt(cal, loadedFromTxt) && loadedFromTxt > 0) {
                migratedFromTxt = true;
            }
        }
        outBackendStatus = "Hybrid SQLite DB (Python) + TXT Backup";

        // Thực thi yêu cầu đề bài: Tự động xóa các sự kiện trước ngày hiện hành quá 1 năm trên Linked List C++
        outPurgedCount = purgeExpiredEvents(cal, currentDate);

        // Chỉ ghi đồng bộ xuống SQLite & TXT khi thực sự có sự kiện bị dọn dẹp hoặc vừa nạp từ TXT sang DB trống
        if (outPurgedCount > 0 || migratedFromTxt) {
            saveCalendarData(cal, &outBackendStatus);
        }
        return true;
    }

    // Khi Python/SQLite gặp lỗi: TUYỆT ĐỐI không ghi đè ngược lên SQLite DB; chuyển sang Fallback Mode (.txt)
    std::string txtPath = getBackupTxtPath();
    bool txtExists = fileExists(txtPath);
    int loadedFromTxt = 0;
    if (loadFromBackupTxt(cal, loadedFromTxt)) {
        outBackendStatus = "Fallback Mode (data/calendar_backup.txt)";
        outPurgedCount = purgeExpiredEvents(cal, currentDate);
        if (outPurgedCount > 0) {
            if (saveToBackupTxt(cal)) {
                markFallbackDirty();
            }
        }
        return true;
    }

    if (!txtExists) {
        // Lần chạy đầu trên máy chưa cài Python và chưa có tệp dự phòng
        outBackendStatus = "Fallback Mode (data/calendar_backup.txt)";
        return true;
    }

    outBackendStatus = "Storage Load Error";
    return false;
}

bool saveCalendarData(const CalendarManager& cal, std::string* outBackendStatus) {
    bool txtOk = saveToBackupTxt(cal);
    bool sqliteOk = trySaveToPythonSQLite(cal);

    if (sqliteOk) {
        clearFallbackDirty();
    } else if (txtOk) {
        // Đánh dấu .txt mới hơn SQLite để phiên sau tự đồng bộ ngược sang DB khi Python sẵn sàng
        markFallbackDirty();
    }

    if (outBackendStatus != nullptr) {
        if (sqliteOk && txtOk) {
            *outBackendStatus = "Hybrid SQLite DB (Python) + TXT Backup";
        } else if (sqliteOk) {
            *outBackendStatus = "SQLite DB Only (Python)";
        } else if (txtOk) {
            *outBackendStatus = "Fallback Mode (data/calendar_backup.txt)";
        } else {
            *outBackendStatus = "Storage Error";
        }
    }

    return (sqliteOk || txtOk);
}

