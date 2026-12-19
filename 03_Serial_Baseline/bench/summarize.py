"""Summarise results/timings.csv: min, mean and standard deviation per tier and phase."""
import csv, statistics, sys
rows = list(csv.DictReader(open(sys.argv[1])))
cols = ["read_initial", "read_forcing", "stencil", "reductions", "write", "compute", "total"]
for tier in sorted({r["tier"] for r in rows}):
    rs = [r for r in rows if r["tier"] == tier]
    print(f"Tier {tier} ({len(rs)} runs)")
    print(f"  {'phase':<14}{'min (s)':>12}{'mean (s)':>12}{'stdev (s)':>12}{'% of total':>12}")
    mean_total = statistics.mean(float(r["total"]) for r in rs)
    for c in cols:
        v = [float(r[c]) for r in rs]
        sd = statistics.stdev(v) if len(v) > 1 else 0.0
        print(f"  {c:<14}{min(v):>12.4f}{statistics.mean(v):>12.4f}{sd:>12.4f}{100*statistics.mean(v)/mean_total:>11.1f}%")
