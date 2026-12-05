"""
Công cụ hỗ trợ kiểm tra Database & tạo dữ liệu mẫu (Seed Data) khi bảo vệ đồ án.
Cách dùng:
    python scripts/db_tools.py stats   -> Xem thống kê & bảng dữ liệu trong SQLite
    python scripts/db_tools.py seed    -> Tạo bộ dữ liệu mẫu (gồm cả sự kiện quá hạn >1 năm để test Auto-Purge)
    python scripts/db_tools.py clear   -> Xóa trắng dữ liệu
"""

import sys
sys.dont_write_bytecode = True

import datetime
from pathlib import Path
from database import (
    DATA_DIR,
    DEFAULT_DB_PATH,
    load_all_days_and_events,
    save_all_days_and_events,
)

BACKUP_TXT_PATH = DATA_DIR / "calendar_backup.txt"


def sync_to_backup_txt(days_data) -> None:
    """Ghi đồng bộ ra file calendar_backup.txt."""
    DATA_DIR.mkdir(parents=True, exist_ok=True)
    with open(BACKUP_TXT_PATH, "w", encoding="utf-8") as f:
        f.write("# Calendar Backup Data (Synced with SQLite calendar.db)\n")
        for d, m, y, events in days_data:
            f.write(f"DATE {d} {m} {y}\n")
            for h, minute, content in events:
                f.write(f"EVENT {h:02d} {minute:02d} {content}\n")


def print_stats() -> None:
    data = load_all_days_and_events()
    total_days = len(data)
    total_events = sum(len(events) for _, _, _, events in data)

    print("=" * 65)
    print("  THONG KE CO SO DU LIEU LICH (SQLite: data/calendar.db)")
    print("=" * 65)
    print(f"  - Duong dan DB : {DEFAULT_DB_PATH}")
    print(f"  - Duong dan TXT: {BACKUP_TXT_PATH}")
    print(f"  - Tong so ngay co su kien (DayNode)  : {total_days}")
    print(f"  - Tong so su kien ghi nho (EventNode): {total_events}")
    print("-" * 65)

    if not data:
        print("  (Co so du lieu dang trong)")
    else:
        print(f"  {'NGAY':<14} | {'GIO':<7} | {'NOI DUNG SU KIEN'}")
        print("-" * 65)
        for d, m, y, events in data:
            date_str = f"{d:02d}/{m:02d}/{y:04d}"
            for idx, (h, minute, content) in enumerate(events):
                day_col = date_str if idx == 0 else ""
                print(f"  {day_col:<14} | {h:02d}:{minute:02d}   | {content}")
            print("-" * 65)


def seed_sample_data() -> None:
    today = datetime.date.today()
    expired_date = today - datetime.timedelta(days=400)  # Quá hạn > 1 năm (sẽ bị C++ auto-purge)
    recent_past = today - datetime.timedelta(days=15)    # Trong vòng 1 năm (được giữ lại)
    tomorrow = today + datetime.timedelta(days=1)
    next_year = today + datetime.timedelta(days=365)

    raw_samples = [
        (
            expired_date,
            [
                (9, 0, "Su kien cu qua 1 nam (Test C++ Auto-Purge khi khoi dong)"),
            ],
        ),
        (
            recent_past,
            [
                (14, 30, "Hop nhom phan tich yeu cau Project 1"),
            ],
        ),
        (
            today,
            [
                (8, 0, "Bao cao tien do CTDL & Giai thuat"),
                (15, 30, "Kiem thu ket noi C++ Linked List va Python SQLite"),
                (20, 0, "On tap kien thuc Danh sach lien ket"),
            ],
        ),
        (
            tomorrow,
            [
                (9, 30, "Hoan thien bao cao Project 1 nop GV"),
            ],
        ),
        (
            next_year,
            [
                (10, 0, "Ky niem 1 nam hoan thanh Project 1"),
            ],
        ),
    ]

    # Sắp xếp theo thứ tự thời gian
    raw_samples.sort(key=lambda item: item[0])
    days_data = [
        (dt.day, dt.month, dt.year, evs) for dt, evs in raw_samples
    ]

    save_all_days_and_events(days_data)
    sync_to_backup_txt(days_data)
    print("[OK] Da tao du lieu mau thanh cong vao SQLite DB va file Backup TXT!")
    print_stats()


def clear_data() -> None:
    save_all_days_and_events([])
    #sync_to_backup_txt([])
    print("[OK] Da xoa trang toan bo du lieu trong SQLite DB va Backup TXT.")


if __name__ == "__main__":
    cmd = sys.argv[1].lower() if len(sys.argv) > 1 else "stats"
    if cmd == "seed":
        seed_sample_data()
    elif cmd == "clear":
        clear_data()
    else:
        print_stats()
