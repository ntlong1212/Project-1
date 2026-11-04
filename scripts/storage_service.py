import sys
sys.dont_write_bytecode = True

from typing import List, Tuple
from database import init_db, load_all_days_and_events, save_all_days_and_events


def handle_ping() -> int:
    """Kiểm tra kết nối Python + SQLite sẵn sàng."""
    init_db()
    sys.stdout.write("OK_SQLITE\n")
    sys.stdout.flush()
    return 0


def handle_load() -> int:
    """
    Xuất dữ liệu từ SQLite Database ra stdout theo giao thức phẳng
    để C++ đọc qua Pipe và dựng Linked List trên RAM.
    """
    data = load_all_days_and_events()
    sys.stdout.write("STATUS OK\n")
    for day, month, year, events in data:
        sys.stdout.write(f"DATE {day} {month} {year}\n")
        for hour, minute, content in events:
            clean_content = content.replace("\r", " ").replace("\n", " ").strip()
            sys.stdout.write(f"EVENT {hour:02d} {minute:02d} {clean_content}\n")
    sys.stdout.write("END\n")
    sys.stdout.flush()
    return 0


def handle_save() -> int:
    """
    Nhận luồng dữ liệu từ Linked List của C++ qua stdin
    và lưu đồng bộ xuống SQLite Database.
    """
    days_data: List[Tuple[int, int, int, List[Tuple[int, int, str]]]] = []
    current_day: Tuple[int, int, int] | None = None
    current_events: List[Tuple[int, int, str]] = []

    for raw_line in sys.stdin:
        line = raw_line.strip()
        if not line or line.startswith("#"):
            continue

        if line == "END":
            break

        if line.startswith("DATE "):
            if current_day is not None and current_events:
                days_data.append(
                    (current_day[0], current_day[1], current_day[2], current_events)
                )
            parts = line.split()
            if len(parts) >= 4:
                d, m, y = int(parts[1]), int(parts[2]), int(parts[3])
                current_day = (d, m, y)
                current_events = []
        elif line.startswith("EVENT ") and current_day is not None:
            parts = line.split(" ", 3)
            if len(parts) >= 4:
                h = int(parts[1])
                minute = int(parts[2])
                content = parts[3].strip()
                current_events.append((h, minute, content))

    if current_day is not None and current_events:
        days_data.append(
            (current_day[0], current_day[1], current_day[2], current_events)
        )

    save_all_days_and_events(days_data)
    return 0


def main() -> int:
    # Đảm bảo stdin/stdout dùng UTF-8 hoặc không lỗi encoding trên Windows
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    if hasattr(sys.stdin, "reconfigure"):
        sys.stdin.reconfigure(encoding="utf-8", errors="replace")

    if len(sys.argv) < 2:
        sys.stderr.write("Usage: python storage_service.py [ping|load|save]\n")
        return 1

    cmd = sys.argv[1].lower()
    try:
        if cmd == "ping":
            return handle_ping()
        elif cmd == "load":
            return handle_load()
        elif cmd == "save":
            return handle_save()
        else:
            sys.stderr.write(f"Unknown command: {cmd}\n")
            return 1
    except Exception as exc:
        sys.stderr.write(f"ERROR: {exc}\n")
        return 2


if __name__ == "__main__":
    sys.exit(main())
