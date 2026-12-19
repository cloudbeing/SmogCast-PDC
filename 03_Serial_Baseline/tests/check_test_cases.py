"""Check the serial program's output for the synthetic cases against exact answers."""
import csv, math, sys

def final(out):
    rows = list(csv.DictReader(open(f"{out}/final_pm25.csv")))
    return {(int(r["row"]), int(r["col"])): float(r["pm25_ug_m3"]) for r in rows}

def steps(dx_m):
    dt_max = 0.9 / (6.0 / dx_m + 200.0 / dx_m**2)
    n = math.ceil(3600 / dt_max); return n, 3600 / n

root, fails = sys.argv[1], 0
def check(name, cond, detail):
    global fails
    print(f"{'PASS' if cond else 'FAIL'}  {name}: {detail}")
    fails += 0 if cond else 1

f = final(f"{root}/out_uniform"); err = max(abs(v - 80.0) for v in f.values())
check("uniform field stays uniform", err < 1e-12, f"max deviation {err:.2e}")

n, dt = steps(120000 / 16); lam = 1e-5
exact = 100.0 * (1 - lam * dt) ** (2 * n)
f = final(f"{root}/out_decay"); err = max(abs(v - exact) for v in f.values())
check("pure decay matches (1 - lambda dt)^n", err < 1e-9, f"exact {exact:.10f}, max error {err:.2e}")

f = final(f"{root}/out_diffusion_mass"); mass = sum(f.values())
check("diffusion conserves mass", abs(mass - 500.0) < 1e-9, f"total {mass:.12f} (expected 500)")
sym = max(abs(f[(10 + a, 10 + b)] - f[(10 - a, 10 - b)]) for a in range(11) for b in range(11))
check("diffusion is symmetric", sym < 1e-12, f"max asymmetry {sym:.2e}")

f = final(f"{root}/out_emission"); err = max(abs(v - (10.0 + 36.0 * 2)) for v in f.values())
check("emission adds E per hour", err < 1e-9, f"max error {err:.2e}")

rows = list(csv.DictReader(open(f"{root}/out_emission/hourly_summary.csv")))
got = [(int(r["cells_above_50"]), int(r["cells_above_100"])) for r in rows]
check("threshold counts (C=46 after 1 h, 82 after 2 h)", got == [(0, 0), (256, 0)], f"cells above 50/100 per hour: {got}")

f = final(f"{root}/out_advection_east")
cx = sum(j * v for (i, j), v in f.items()) / sum(f.values())
expected = 9.5 + 3.0 * 7200 / 3000   # u * t / dx = 7.2 cells in 2 hours
check("eastward wind moves the blob u*t/dx cells east", abs(cx - expected) < 0.3, f"centre of mass column {cx:.2f}, expected {expected:.2f}")
check("no negative concentrations", min(f.values()) >= 0.0, f"min {min(f.values()):.3e}")
sys.exit(1 if fails else 0)
