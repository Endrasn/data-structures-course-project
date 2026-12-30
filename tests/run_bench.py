"""Run from any directory after the debug workflow and gen_logs.py."""
import csv
import platform
import re
import subprocess
from pathlib import Path
from statistics import median
from tempfile import TemporaryDirectory
from time import perf_counter

from gen_logs import KINDS, LOGS, ROOT, SIZES

BUILD = ROOT / "Temp/build/debug"


def timed(exe, work, *args):
    start = perf_counter()
    result = subprocess.run([exe, *args], cwd=work, stdout=subprocess.PIPE,
                            text=True, check=True)
    return perf_counter() - start, result.stdout


def measure(exe, work, kind, label, mode):
    source = LOGS / f"{kind}_{label}.log"
    size = source.stat().st_size
    if size != SIZES[label]:
        raise ValueError(f"Unexpected size: {source}")
    # Both directories are under Temp. Relative arguments also work with narrow Windows argv.
    source_arg = Path("..") / LOGS.name / source.name
    archive = work / "run.huf"
    restored = work / "run.restored"
    enc, dec = [], []
    for trial in range(6):
        seconds_c, report = timed(exe, work, "compress", "-H", mode, source_arg, archive.name)
        seconds_d, _ = timed(exe, work, "decompress", archive.name, restored.name)
        subprocess.run([exe, "verify", source_arg, restored.name], cwd=work,
                       check=True, stdout=subprocess.DEVNULL)
        header = int(re.search(r"^header size: (\d+) bytes$", report, re.M)[1])
        compressed, recovered = archive.stat().st_size, restored.stat().st_size
        archive.unlink()
        restored.unlink()
        if trial:
            enc.append(seconds_c)
            dec.append(seconds_d)
    c, d = median(enc), median(dec)
    return dict(log_type=kind, size=label, mode=mode, S_orig=size, S_comp=compressed,
                S_rest=recovered, header_bytes=header, ratio_pct=100 * compressed / size,
                compress_s=c, decompress_s=d, compress_MiB_s=size / 2**20 / c,
                decompress_MiB_s=recovered / 2**20 / d)


def find_exe():
    candidates = ("Debug/hufflog.exe", "hufflog.exe", "hufflog", "Debug/hufflog")
    exe = next((BUILD / name for name in candidates if (BUILD / name).is_file()), None)
    if exe is None:
        raise SystemExit("Build hufflog with cmake --workflow --preset debug first.")
    return exe


def main():
    exe = find_exe()
    config = max(BUILD.glob("CMakeFiles/*/CMakeCCompiler.cmake"), key=lambda p: p.stat().st_mtime)
    compiler = dict(re.findall(r'set\(CMAKE_C_COMPILER_(ID|VERSION) "([^"]+)"\)',
                               config.read_text(encoding="utf-8")))
    env = dict(system=platform.platform(), compiler=f"{compiler['ID']} {compiler['VERSION']}",
               build_type="Debug")
    rows = []
    with TemporaryDirectory(dir=ROOT / "Temp") as folder:
        for kind in KINDS:
            for label in SIZES:
                for mode in ("freq", "tree"):
                    print(kind, label, mode, flush=True)
                    rows.append({**env, **measure(exe, Path(folder), kind, label, mode)})
        draft = Path(folder) / "results.csv"
        with draft.open("w", newline="", encoding="utf-8") as output:
            writer = csv.DictWriter(output, fieldnames=rows[0])
            writer.writeheader()
            writer.writerows(rows)
        data_dir = ROOT / "docs/data"
        data_dir.mkdir(parents=True, exist_ok=True)
        draft.replace(data_dir / "results.csv")


if __name__ == "__main__":
    main()
