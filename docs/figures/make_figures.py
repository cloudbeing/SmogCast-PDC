"""Regenerate every figure used in the Phase 1 PDFs.
Run from the repository root:  python3 docs/figures/make_figures.py"""
import csv, os, statistics
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, FancyArrowPatch
import numpy as np

OUT = "docs/figures"
BASE = "03_Serial_Baseline"
S1, S2, S3, S4 = "#257de0", "#f47230", "#00b894", "#f2a600"
TXT, TXT2, GRID = "#191919", "#666666", "#e3e3e3"
plt.rcParams.update({"font.size": 10, "axes.edgecolor": TXT2, "axes.labelcolor": TXT,
                     "xtick.color": TXT2, "ytick.color": TXT2, "axes.spines.top": False,
                     "axes.spines.right": False, "figure.dpi": 150})

def load_grid(path):
    rows = list(csv.reader(open(path)))[1:]
    R = max(int(r[0]) for r in rows) + 1; C = max(int(r[1]) for r in rows) + 1
    g = np.zeros((R, C))
    for r in rows: g[int(r[0]), int(r[1])] = float(r[2])
    return g

# 1. Partition diagram ------------------------------------------------------
fig, axes = plt.subplots(1, 3, figsize=(11, 4))
N = 24
cols4 = [S1, S2, S3, S4]
ax = axes[0]
for t in range(4):
    ax.add_patch(Rectangle((0, t * 6), N, 6, facecolor=cols4[t], alpha=0.35, edgecolor="white", lw=2))
    ax.text(N / 2, t * 6 + 3, f"thread {t}: rows {t*6}-{t*6+5}", ha="center", va="center", color=TXT)
ax.set_title("OpenMP: static row blocks\n(shared current/next grids)", color=TXT)
ax = axes[1]
for p in range(4):
    y0 = p * 6
    ax.add_patch(Rectangle((0, y0), N, 6, facecolor=cols4[p], alpha=0.35, edgecolor="white", lw=2))
    ax.text(4, y0 + 3, f"rank {p}", ha="center", va="center", color=TXT)
    if p > 0:
        ax.add_patch(Rectangle((0, y0 - 0.5), N, 0.5, facecolor="none", edgecolor=TXT, hatch="////", lw=0.8))
    if p < 3:
        ax.add_patch(Rectangle((0, y0 + 6), N, 0.5, facecolor="none", edgecolor=TXT, hatch="////", lw=0.8))
ax.annotate("halo row (width 1)\nreceived from neighbour", xy=(18, 6.2), xytext=(13.5, 9.3),
            fontsize=8, color=TXT, arrowprops=dict(arrowstyle="->", color=TXT2))
ax.set_title("MPI: 1D row-block decomposition\n+ 1-row halo exchange per step", color=TXT)
ax = axes[2]
for bi in range(3):
    for bj in range(3):
        ax.add_patch(Rectangle((bj * 8, bi * 8), 8, 8, facecolor=S1 if (bi + bj) % 2 == 0 else S3,
                               alpha=0.3, edgecolor="white", lw=2))
for k in range(N + 1):
    ax.axhline(k, color="white", lw=0.4); ax.axvline(k, color="white", lw=0.4)
ax.text(4, 4, "block\n(16x16\nthreads)", ha="center", va="center", fontsize=8, color=TXT)
ax.text(12.5, 12.5, "1 thread\n= 1 cell", ha="center", va="center", fontsize=8, color=TXT)
ax.set_title("CUDA: 2D grid of thread blocks\n(one thread per cell, schematic)", color=TXT)
for ax in axes:
    ax.set_xlim(0, N); ax.set_ylim(N, 0); ax.set_aspect("equal"); ax.set_xticks([]); ax.set_yticks([])
    for s in ax.spines.values(): s.set_visible(True)
fig.tight_layout(); fig.savefig(f"{OUT}/fig_partition.png"); plt.close(fig)

# 2. Stencil and double buffering --------------------------------------------
fig, axes = plt.subplots(1, 2, figsize=(9, 3.6))
for ax, title in zip(axes, ["current_grid (read only)", "next_grid (write only)"]):
    for i in range(5):
        for j in range(5):
            fc = "#f4f4f4"
            if title.startswith("current") and (i, j) in [(1, 2), (3, 2), (2, 1), (2, 3)]: fc = S1
            if (i, j) == (2, 2): fc = S2
            ax.add_patch(Rectangle((j, i), 1, 1, facecolor=fc, edgecolor="white", lw=2, alpha=0.8))
    ax.set_xlim(0, 5); ax.set_ylim(5, 0); ax.set_aspect("equal"); ax.axis("off")
    ax.set_title(title, color=TXT)
axes[0].text(2.5, 2.5, "C[i][j]", ha="center", va="center", fontsize=8, color=TXT)
for (i, j, lab) in [(1, 2, "i-1"), (3, 2, "i+1"), (2, 1, "j-1"), (2, 3, "j+1")]:
    axes[0].text(j + 0.5, i + 0.5, lab, ha="center", va="center", fontsize=8, color="white")
axes[1].text(2.5, 2.5, "new\nC[i][j]", ha="center", va="center", fontsize=8, color=TXT)
fig.add_artist(FancyArrowPatch((0.45, 0.5), (0.56, 0.5), transform=fig.transFigure,
                               arrowstyle="-|>", mutation_scale=18, color=TXT2))
fig.text(0.505, 0.56, "5 reads\n1 write", ha="center", fontsize=8, color=TXT2)
fig.text(0.5, 0.03, "After every cell is written: swap(current, next). No cell ever reads a value written in the same step.",
         ha="center", fontsize=8, color=TXT2)
fig.savefig(f"{OUT}/fig_stencil.png", bbox_inches="tight"); plt.close(fig)

# 3. PM2.5 maps (tier S) -------------------------------------------------------
init = load_grid(f"{BASE}/dataset/data_S/initial_conditions.csv")
final = load_grid(f"{BASE}/output/tier_S/final_pm25.csv")
vmax = max(init.max(), final.max())
fig, axes = plt.subplots(1, 2, figsize=(9, 4))
for ax, g, t in zip(axes, [init, final], ["Hour 0 (initial conditions)", "Hour 48 (serial forecast)"]):
    im = ax.imshow(g, cmap="Oranges", vmin=0, vmax=vmax, origin="upper")
    ax.set_title(t, color=TXT); ax.set_xlabel("column j (east ->)"); ax.set_ylabel("row i")
    for d in (40, 80):
        ax.axhline(d - 0.5, color=TXT2, lw=0.6, ls="--"); ax.axvline(d - 0.5, color=TXT2, lw=0.6, ls="--")
cb = fig.colorbar(im, ax=axes, shrink=0.85); cb.set_label("PM2.5 (ug/m3)")
fig.savefig(f"{OUT}/fig_pm25_maps.png", bbox_inches="tight"); plt.close(fig)

# 4. Hourly summary (tier S and M) -------------------------------------------------
fig, ax = plt.subplots(figsize=(8, 3.6))
for tier, col in [("S", S1), ("M", S2)]:
    rows = list(csv.DictReader(open(f"{BASE}/output/tier_{tier}/hourly_summary.csv")))
    h = [int(r["hour"]) for r in rows]
    ax.plot(h, [float(r["pop_weighted_exposure"]) for r in rows], color=col, lw=2,
            label=f"tier {tier} population-weighted exposure")
    ax.plot(h, [float(r["domain_max"]) for r in rows], color=col, lw=2, ls=":",
            label=f"tier {tier} domain maximum")
ax.set_xlabel("forecast hour"); ax.set_ylabel("PM2.5 (ug/m3)"); ax.grid(axis="y", color=GRID)
ax.legend(frameon=False, fontsize=8, ncol=2)
fig.tight_layout(); fig.savefig(f"{OUT}/fig_hourly.png"); plt.close(fig)

# 5. Time breakdown -------------------------------------------------------------
rows = list(csv.DictReader(open(f"{BASE}/results/cloud_xeon/timings.csv")))
fig, ax = plt.subplots(figsize=(8, 2.6))
parts = [("read_forcing", "read hourly forcing CSV", S1), ("stencil", "stencil time loop", S2),
         ("other", "reductions + output + initial read", S3)]
for k, tier in enumerate(["S", "M"]):
    rs = [r for r in rows if r["tier"] == tier]
    m = {c: statistics.mean(float(r[c]) for r in rs) for c in rs[0] if c not in ("tier", "run")}
    vals = {"read_forcing": m["read_forcing"], "stencil": m["stencil"],
            "other": m["total"] - m["read_forcing"] - m["stencil"]}
    left = 0
    for key, lab, col in parts:
        pct = 100 * vals[key] / m["total"]
        ax.barh(k, pct, left=left, color=col, edgecolor="white", lw=2, label=lab if k == 0 else None)
        if pct > 6: ax.text(left + pct / 2, k, f"{pct:.0f}%", ha="center", va="center", color="white", fontsize=9)
        left += pct
    ax.text(101, k, f"{m['total']:.2f} s", va="center", fontsize=9, color=TXT)
ax.set_yticks([0, 1]); ax.set_yticklabels(["tier S (120x120)", "tier M (480x480)"])
ax.set_xlim(0, 112); ax.set_xlabel("share of mean wall-clock time (%)")
ax.legend(frameon=False, fontsize=8, ncol=3, loc="upper center", bbox_to_anchor=(0.5, 1.35))
fig.tight_layout(); fig.savefig(f"{OUT}/fig_timing.png", bbox_inches="tight"); plt.close(fig)
print("figures written to", OUT)
