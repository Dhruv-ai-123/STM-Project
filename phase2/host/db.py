import sqlite3
import time
import logging
from typing import Optional, Dict, Any, List

logging.basicConfig(level=logging.INFO, format='%(asctime)s - %(name)s - %(levelname)s - %(message)s')
logger = logging.getLogger("DB")

class Database:
    def __init__(self, db_path: str = "sensors.db", max_retries: int = 5, retry_delay: float = 0.5):
        self.db_path = db_path
        self.max_retries = max_retries
        self.retry_delay = retry_delay
        self._init_db()

    def _execute(self, query: str, params: tuple = (), commit: bool = False) -> List[tuple]:
        for attempt in range(self.max_retries):
            try:
                with sqlite3.connect(self.db_path, timeout=5.0) as conn:
                    cursor = conn.cursor()
                    cursor.execute(query, params)
                    if commit:
                        conn.commit()
                        return []
                    return cursor.fetchall()
            except sqlite3.OperationalError as e:
                if "locked" in str(e).lower():
                    logger.warning(f"Database locked, retrying {attempt + 1}/{self.max_retries} in {self.retry_delay}s...")
                    time.sleep(self.retry_delay)
                else:
                    logger.error(f"SQLite OperationalError: {e}")
                    raise
            except Exception as e:
                logger.error(f"Database error: {e}")
                raise
        logger.error("Max retries exceeded for database operation.")
        return []

    def _init_db(self):
        # Create readings table
        create_table = """
        CREATE TABLE IF NOT EXISTS readings (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            timestamp_ms INTEGER NOT NULL,
            schema_id INTEGER NOT NULL,
            seq_num INTEGER NOT NULL,
            value_float REAL,
            value_int INTEGER,
            is_float BOOLEAN NOT NULL,
            flags INTEGER NOT NULL,
            received_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
        )
        """
        self._execute(create_table, commit=True)
        
        # Create pipeline_events table for load shedding tracking
        create_events = """
        CREATE TABLE IF NOT EXISTS pipeline_events (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            event_type TEXT NOT NULL,
            mode TEXT NOT NULL,
            buffer_used INTEGER NOT NULL,
            shed_count INTEGER NOT NULL,
            details TEXT,
            created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
        )
        """
        self._execute(create_events, commit=True)

        # Create indexes for fast dashboard queries
        self._execute("CREATE INDEX IF NOT EXISTS idx_schema_time ON readings(schema_id, timestamp_ms)", commit=True)
        self._execute("CREATE INDEX IF NOT EXISTS idx_received_at ON readings(received_at)", commit=True)
        self._execute("CREATE INDEX IF NOT EXISTS idx_event_time ON pipeline_events(created_at)", commit=True)
        logger.info(f"Database initialized at {self.db_path}")

    def insert_reading(self, timestamp_ms: int, schema_id: int, seq_num: int, 
                       value_float: float, value_int: int, is_float: bool, flags: int):
        query = """
        INSERT INTO readings (timestamp_ms, schema_id, seq_num, value_float, value_int, is_float, flags)
        VALUES (?, ?, ?, ?, ?, ?, ?)
        """
        self._execute(query, (timestamp_ms, schema_id, seq_num, value_float, value_int, is_float, flags), commit=True)

    def log_event(self, event_type: str, mode: str, buffer_used: int, shed_count: int, details: str = ""):
        query = """
        INSERT INTO pipeline_events (event_type, mode, buffer_used, shed_count, details)
        VALUES (?, ?, ?, ?, ?)
        """
        self._execute(query, (event_type, mode, buffer_used, shed_count, details), commit=True)

    def get_latest_event(self) -> Optional[Dict[str, Any]]:
        query = """
        SELECT event_type, mode, buffer_used, shed_count, details, created_at
        FROM pipeline_events
        ORDER BY id DESC
        LIMIT 1
        """
        rows = self._execute(query)
        if rows:
            r = rows[0]
            return {
                "event_type": r[0],
                "mode": r[1],
                "buffer_used": r[2],
                "shed_count": r[3],
                "details": r[4],
                "created_at": r[5]
            }
        return None

    def get_recent_readings(self, limit: int = 100) -> List[Dict[str, Any]]:
        query = """
        SELECT timestamp_ms, schema_id, seq_num, value_float, value_int, is_float, flags, received_at
        FROM readings
        ORDER BY received_at DESC
        LIMIT ?
        """
        rows = self._execute(query, (limit,))
        
        results = []
        for r in rows:
            results.append({
                "timestamp_ms": r[0],
                "schema_id": r[1],
                "seq_num": r[2],
                "value_float": r[3],
                "value_int": r[4],
                "is_float": bool(r[5]),
                "flags": r[6],
                "received_at": r[7]
            })
        return results

