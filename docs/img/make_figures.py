import json
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

HERE = Path(__file__).resolve().parent
D = json.loads((HERE / "figures.json").read_text(encoding="utf-8"))

# Palette shared by all repos. OURS = our result; STOCK = baseline.
OURS, OURS_LIGHT, OURS_PALE = "#f47230", "#f9a77e", "#fcd3be"
STOCK, STOCK_DARK = "#8c8c8c", "#555555"
BLUE, SKY, GREEN, PURPLE = "#0072b2", "#56b4e9", "#009e73", "#cc79a7"
INK, MUTED = "#222222", "#666666"

plt.rcParams.update({
    "font.size": 11, "axes.titlesize": 12, "axes.labelsize": 11,
    "axes.edgecolor": "#cccccc", "axes.labelcolor": MUTED, "text.color": INK,
    "xtick.color": MUTED, "ytick.color": INK, "figure.dpi": 150, "savefig.dpi": 150,
    "axes.spines.top": False, "axes.spines.right": False, "axes.spines.left": False,
    "font.family": "DejaVu Sans",
})


def clean(ax, grid="x"):
    ax.grid(axis=grid, color="#e6e6e6", lw=0.8)
    ax.set_axisbelow(True)
    ax.tick_params(length=0)


def finish(fig, name, source, y=-0.06):
    fig.text(0.01, y, source, fontsize=8.5, color=MUTED, ha="left", va="top")
    fig.savefig(HERE / name, bbox_inches="tight", pad_inches=0.2, facecolor="white")
    plt.close(fig)


def strip_current():
    d = D["strip_current"]
    rows = d["stages"]
    fig, ax = plt.subplots(figsize=(7.2, 3.0))
    y = list(range(len(rows)))[::-1]
    for yi, r in zip(y, rows):
        ax.barh(yi, r["asked_ma"], color=STOCK, alpha=0.45, height=0.6)
        ax.barh(yi, r["sent_ma"], color=OURS, height=0.6)
        text = f'{r["sent_ma"]} mA'
        if r["asked_ma"] > r["sent_ma"]:
            text += f' (asked for {r["asked_ma"]})'
        ax.text(r["asked_ma"] + 80, yi, text, va="center", fontsize=10)
    ax.axvline(d["limit_ma"], color=STOCK_DARK, ls="--", lw=1)
    ax.text(d["limit_ma"], max(y) + 0.45, f'limit {d["limit_ma"]} mA', ha="center", va="bottom", fontsize=9, color=STOCK_DARK)
    ax.set_yticks(y, [r["label"] for r in rows])
    ax.set_xlim(0, 8800)
    ax.set_xlabel("estimated strip current (mA)")
    clean(ax)
    ax.set_title("The 5 A limit trims the top stage only", loc="left", pad=20)
    finish(fig, "strip-current.png", "Calculated from the firmware at 20 mA per channel, not measured (src/main.cpp, 2026-12-22).")


if __name__ == "__main__":
    strip_current()
