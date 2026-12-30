"""Exercise CLI failure paths in a fresh directory under Temp."""
import re
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

from run_bench import ROOT, find_exe


def check(exe, work):
    source = work / "input.log"
    source.write_bytes(b"ABAB")
    archive = work / "valid.huf"
    subprocess.run([exe, "compress", "-H", "tree", source.name, archive.name],
                   cwd=work, check=True, stdout=subprocess.DEVNULL)
    valid = archive.read_bytes()
    # Two leaves: 0 (branch), 1 + A, 1 + A, then zero padding.
    duplicate = int("0" + "101000001" * 2 + "00000", 2).to_bytes(3, "big")
    for name, data in {
        "magic.huf": b"BAD!" + valid[4:],
        "mode.huf": valid[:4] + b"\xff" + valid[5:],
        "short.huf": valid[:-1],
        "duplicate.huf": valid[:13] + duplicate + valid[16:],
    }.items():
        (work / name).write_bytes(data)
    (work / "different.log").write_bytes(b"ABBA")
    (work / "existing").write_bytes(b"keep this")
    cases = [
        ("compress", "missing", "out"),
        ("compress", "-H", "invalid", source.name, "out"),
        ("compress", source.name, source.name),
        ("decompress", archive.name, archive.name),
        ("compress", source.name, "existing"),
        ("decompress", archive.name, "existing"),
        ("verify", source.name, "different.log"),
    ]
    cases.extend(("decompress", name, "out") for name in
                 ("magic.huf", "mode.huf", "short.huf", "duplicate.huf"))
    before = {p.name: p.read_bytes() for p in work.iterdir()}
    for args in cases:
        result = subprocess.run([exe, *args], cwd=work, capture_output=True, text=True)
        if result.returncode == 0 or not result.stderr.strip():
            raise RuntimeError(f"Expected failure with diagnostic: {args}")
        if args[0] == "verify" and not re.search(r"offset 2\b", result.stderr):
            raise RuntimeError(result.stderr)
        if before != {p.name: p.read_bytes() for p in work.iterdir()}:
            raise RuntimeError(f"Unexpected file change: {args}")
        print("PASS", *args)


if __name__ == "__main__":
    with TemporaryDirectory(dir=ROOT / "Temp") as folder:
        check(find_exe(), Path(folder))
