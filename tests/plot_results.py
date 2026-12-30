"""Plot measured archive ratios and end-to-end CLI throughput."""
import csv

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

from gen_logs import KINDS, ROOT, SIZES


def main():
    docs = ROOT / "docs"
    with (docs / "data/results.csv").open(newline="", encoding="utf-8") as file:
        rows = {(r["log_type"], r["mode"], r["size"]): r for r in csv.DictReader(file)}
    charts = docs / "charts"
    charts.mkdir(exist_ok=True)
    colors = {"freq": "#205D96", "tree": "#B54A22"}
    x = list(range(len(SIZES)))
    for metric in ("ratio", "speed"):
        fig, panels = plt.subplots(1, 2, sharey=True, figsize=(10, 4.3), layout="constrained")
        for ax, kind in zip(panels, KINDS):
            for i, (mode, color) in enumerate(colors.items()):
                samples = [rows[kind, mode, size] for size in SIZES]
                if metric == "ratio":
                    ax.bar([n + (i - 0.5) * 0.38 for n in x],
                           [float(r["ratio_pct"]) for r in samples],
                           width=0.38, color=color, label=mode)
                else:
                    for action, style in (("compress", "o-"), ("decompress", "s--")):
                        ax.plot(x, [float(r[f"{action}_MiB_s"]) for r in samples],
                                style, color=color, label=f"{mode} / {action}")
            ax.set_title(f"{kind.capitalize()} logs")
            ax.set_xticks(x, ["1 KiB", "100 KiB", "1 MiB", "10 MiB"])
            ax.set_xlabel("Input size")
            ax.set_axisbelow(True)
            ax.grid(axis="y", alpha=0.25)
            ax.set_ylim(bottom=0)
        panels[0].set_ylabel("Archive / original (%)" if metric == "ratio" else "Throughput (MiB/s)")
        handles, labels = panels[0].get_legend_handles_labels()
        fig.legend(handles, labels, loc="outside lower center", ncols=len(labels), frameon=False)
        fig.suptitle("Compressed archive size" if metric == "ratio" else "Compression and decompression speed")
        fig.savefig(charts / f"{metric}.png", dpi=160)
        plt.close(fig)


if __name__ == "__main__":
    main()
