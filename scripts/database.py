import sqlite3
from pathlib import Path
from typing import List, Tuple

# Xác định đường dẫn tuyệt đối tới thư mục gốc của Project và file calendar.db
PROJECT_ROOT = Path(__file__).resolve().parent.parent
DATA_DIR = PROJECT_ROOT / "data"
DEFAULT_DB_PATH = DATA_DIR / "calendar.db"


def get_connection(db_path: Path = DEFAULT_DB_PATH) -> sqlite3.Connection:
    """Tạo kết nối tới SQLite Database và bật ràng buộc khóa ngoại (Foreign Keys)."""
    db_path.parent.mkdir(parents=True, exist_ok=True)
    conn = sqlite3.connect(str(db_path))
    conn.execute("PRAGMA foreign_keys = ON;")
    return conn


def init_db(db_path: Path = DEFAULT_DB_PATH) -> None:
    """Khởi tạo cấu trúc bảng `days` (tương ứng DayNode) và `events` (tương ứng EventNode)."""
    with get_connection(db_path) as conn:
        conn.execute(
            """
            CREATE TABLE IF NOT EXISTS days (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                day INTEGER NOT NULL CHECK(day >= 1 AND day <= 31),
                month INTEGER NOT NULL CHECK(month >= 1 AND month <= 12),
                year INTEGER NOT NULL CHECK(year >= 1900 AND year <= 9999),
                UNIQUE(year, month, day)
            );
            """
        )
        conn.execute(
            """
            CREATE TABLE IF NOT EXISTS events (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                day_id INTEGER NOT NULL,
                hour INTEGER NOT NULL CHECK(hour >= 0 AND hour <= 23),
                minute INTEGER NOT NULL CHECK(minute >= 0 AND minute <= 59),
                content TEXT NOT NULL,
                FOREIGN KEY (day_id) REFERENCES days(id) ON DELETE CASCADE
            );
            """
        )
        conn.commit()


def load_all_days_and_events(
    db_path: Path = DEFAULT_DB_PATH,
) -> List[Tuple[int, int, int, List[Tuple[int, int, str]]]]:
    """
    Đọc toàn bộ ngày và sự kiện từ SQLite Database.
    Trả về danh sách: [(day, month, year, [(hour, minute, content), ...]), ...]
    """
    init_db(db_path)
    result: List[Tuple[int, int, int, List[Tuple[int, int, str]]]] = []

    with get_connection(db_path) as conn:
        cursor = conn.cursor()
        cursor.execute(
            """
            SELECT id, day, month, year
            FROM days
            ORDER BY year ASC, month ASC, day ASC;
            """
        )
        day_rows = cursor.fetchall()

        for day_id, day, month, year in day_rows:
            cursor.execute(
                """
                SELECT hour, minute, content
                FROM events
                WHERE day_id = ?
                ORDER BY hour ASC, minute ASC, id ASC;
                """,
                (day_id,),
            )
            events = [(int(h), int(m), str(c)) for h, m, c in cursor.fetchall()]
            if events:
                result.append((int(day), int(month), int(year), events))

    return result


def save_all_days_and_events(
    days_data: List[Tuple[int, int, int, List[Tuple[int, int, str]]]],
    db_path: Path = DEFAULT_DB_PATH,
) -> None:
    """
    Đồng bộ toàn bộ dữ liệu từ Danh sách liên kết C++ xuống SQLite Database
    trong một Transaction nguyên tử (ACID).
    """
    init_db(db_path)
    with get_connection(db_path) as conn:
        cursor = conn.cursor()
        # Xóa snapshot cũ và ghi lại trạng thái mới nhất từ Linked List của C++
        cursor.execute("DELETE FROM events;")
        cursor.execute("DELETE FROM days;")

        for day, month, year, events in days_data:
            if not events:
                continue
            cursor.execute(
                "INSERT INTO days (day, month, year) VALUES (?, ?, ?);",
                (day, month, year),
            )
            day_id = cursor.lastrowid
            for hour, minute, content in events:
                cursor.execute(
                    """
                    INSERT INTO events (day_id, hour, minute, content)
                    VALUES (?, ?, ?, ?);
                    """,
                    (day_id, hour, minute, content),
                )
        conn.commit()

