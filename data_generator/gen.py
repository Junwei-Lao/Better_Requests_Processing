import psycopg2
import os
import random

DB = {
    "host": "127.0.0.1",
    "port": 5432,
    "dbname": "perf",
    "user": "perf",
    "password": "perf",
}

SIG_SPACE = 1024
ROWS_PER_SIG = 50
PAYLOAD_SIZE = 256

conn = psycopg2.connect(**DB)
cur = conn.cursor()

print("Generating data...")

for sig in range(SIG_SPACE):
    for _ in range(ROWS_PER_SIG):
        payload = os.urandom(PAYLOAD_SIZE)
        cur.execute(
            "INSERT INTO items (sig, payload) VALUES (%s, %s)",
            (sig, payload)
        )

conn.commit()
cur.close()
conn.close()

print("Done.")
