"""Generate eight deterministic ASCII log samples, with exact byte sizes."""
import random
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LOGS = ROOT / "Temp" / "bench_logs"
SIZES = {"1KiB": 1024, "100KiB": 100 * 1024, "1MiB": 1024**2, "10MiB": 10 * 1024**2}
KINDS = ("access", "error")


def generate():
    LOGS.mkdir(parents=True, exist_ok=True)
    for kind in KINDS:
        for label, size in SIZES.items():
            rng = random.Random(2026)
            data = bytearray()
            while len(data) < size:
                stamp = f"12:{rng.randrange(60):02}:{rng.randrange(60):02}"
                if kind == "access":
                    path = rng.choice(("/index", "/images/logo.png", "/users", "/search"))
                    status = rng.choice((200, 200, 200, 304, 404))
                    line = f'192.0.2.{rng.randrange(1, 255)} [{stamp}] "GET {path} HTTP/1.1" {status} {rng.randrange(8192)}'
                else:
                    service = rng.choice(("worker", "gateway", "database"))
                    reason = rng.choice(("connection refused", "request timed out", "queue full"))
                    line = f"[{stamp}] ERROR {service} pid={rng.randrange(100, 999)}: {reason}"
                data.extend((line + "\n").encode("ascii"))
            (LOGS / f"{kind}_{label}.log").write_bytes(data[:size])


if __name__ == "__main__":
    generate()
