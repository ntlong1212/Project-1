#include <cassert>
#include <cstdio>
#include <direct.h>
#include <fstream>
#include <iostream>
#include <string>
#include <windows.h>

#include "../include/DateUtils.h"
#include "../include/LinkedList.h"
#include "../include/StorageBridge.h"

static bool fileExistsLocal(const std::string& path) {
    std::ifstream f(path.c_str());
    return f.good();
}

static bool copyTextFile(const std::string& src, const std::string& dst) {
    std::ifstream in(src.c_str(), std::ios::binary);
    std::ofstream out(dst.c_str(), std::ios::binary | std::ios::trunc);
    if (!in.is_open() || !out.is_open()) return false;
    out << in.rdbuf();
    return out.good();
}

static bool writeStringToFile(const std::string& path, const std::string& content) {
    std::ofstream out(path.c_str(), std::ios::binary | std::ios::trunc);
    if (!out.is_open()) return false;
    out << content;
    return out.good();
}

int main() {
    std::cout << "=====================================================================\n";
    std::cout << "     KIEM THU TICH HOP HYBRID & CO DONG BO (.fallback_dirty)         \n";
    std::cout << "=====================================================================\n";

    char origDir[MAX_PATH];
    assert(_getcwd(origDir, sizeof(origDir)) != nullptr);

    // Tạo môi trường kiểm thử cô lập trong tests/_tmp_hybrid_env (không đụng data/ thật)
    std::string envRoot = "tests/_tmp_hybrid_env";
    std::string envScripts = envRoot + "/scripts";
    std::string envData = envRoot + "/data";
    _mkdir(envRoot.c_str());
    _mkdir(envScripts.c_str());
    _mkdir(envData.c_str());

    // Dọn tàn dư cũ nếu có
    std::remove((envData + "/calendar.db").c_str());
    std::remove((envData + "/calendar_backup.txt").c_str());
    std::remove((envData + "/.fallback_dirty").c_str());
    std::remove((envScripts + "/storage_service.py.off").c_str());

    assert(copyTextFile("scripts/database.py", envScripts + "/database.py"));
    assert(copyTextFile("scripts/storage_service.py", envScripts + "/storage_service.py"));

    assert(_chdir(envRoot.c_str()) == 0);

    Date today(14, 12, 2026);
    int purged = 0;
    std::string status;

    // Bước 1: Lưu bình thường ở chế độ Hybrid (Event A vào cả SQLite và .txt)
    {
        CalendarManager cal;
        addEvent(cal, Date(14, 12, 2026), Time(8, 0), "Su kien Hybrid A");
        assert(saveCalendarData(cal, &status) == true);
        assert(status == "Hybrid SQLite DB (Python) + TXT Backup");
        assert(!fileExistsLocal("data/.fallback_dirty"));
    }
    std::cout << "[PASS] Buoc 1: Luu che do Hybrid (SQLite + TXT) thanh cong, khong co co dirty.\n";

    // Bước 2: Giả lập lỗi runtime của Python/SQLite (script trả về exit code 1)
    // -> Fallback Mode, thêm Event B -> sinh cờ .fallback_dirty
    assert(writeStringToFile("scripts/storage_service.py", "import sys\nsys.exit(1)\n"));
    {
        CalendarManager cal;
        assert(loadCalendarData(cal, today, purged, status) == true);
        assert(status == "Fallback Mode (data/calendar_backup.txt)");
        assert(countEventsOnDate(cal, Date(14, 12, 2026)) == 1);

        addEvent(cal, Date(15, 12, 2026), Time(9, 30), "Su kien them luc Fallback B");
        assert(saveCalendarData(cal, &status) == true);
        assert(status == "Fallback Mode (data/calendar_backup.txt)");
        assert(fileExistsLocal("data/.fallback_dirty"));
    }
    std::cout << "[PASS] Buoc 2: Loi Python/SQLite -> Fallback ghi .txt & tao co data/.fallback_dirty.\n";

    // Bước 3: Khôi phục script Python -> loadCalendarData tự nạp từ .txt, đồng bộ sang SQLite & xóa cờ
    assert(copyTextFile("../../scripts/storage_service.py", "scripts/storage_service.py"));
    {
        CalendarManager cal;
        assert(loadCalendarData(cal, today, purged, status) == true);
        assert(status == "Hybrid SQLite DB (Python) + TXT Backup");
        assert(!fileExistsLocal("data/.fallback_dirty"));
        assert(countEventsOnDate(cal, Date(14, 12, 2026)) == 1);
        assert(countEventsOnDate(cal, Date(15, 12, 2026)) == 1);
    }
    std::cout << "[PASS] Buoc 3: Bat lai Python -> Phuc hoi Event B tu .txt sang SQLite & xoa co.\n";

    // Bước 4: Nạp lại lần nữa (đọc thuần từ SQLite khi đã xóa cờ) -> Event B vẫn còn bền vững
    {
        CalendarManager cal;
        assert(loadCalendarData(cal, today, purged, status) == true);
        assert(status == "Hybrid SQLite DB (Python) + TXT Backup");
        assert(countEventsOnDate(cal, Date(15, 12, 2026)) == 1);
        const DayNode* node = findDayNode(cal, Date(15, 12, 2026));
        assert(node != nullptr && node->eventsHead->content == "Su kien them luc Fallback B");
    }
    std::cout << "[PASS] Buoc 4: Xac nhan Event B da luu ben vung trong SQLite DB.\n";

    // Dọn dẹp môi trường tạm
    assert(_chdir(origDir) == 0);
    std::remove((envData + "/calendar.db").c_str());
    std::remove((envData + "/calendar_backup.txt").c_str());
    std::remove((envData + "/.fallback_dirty").c_str());
    std::remove((envScripts + "/database.py").c_str());
    std::remove((envScripts + "/storage_service.py").c_str());
    _rmdir(envData.c_str());
    _rmdir(envScripts.c_str());
    _rmdir(envRoot.c_str());

    std::cout << "---------------------------------------------------------------------\n";
    std::cout << "  KET QUA: KIEM THU PHUC HOI FALLBACK (.fallback_dirty) DAT 100%!    \n";
    std::cout << "=====================================================================\n";
    return 0;
}
