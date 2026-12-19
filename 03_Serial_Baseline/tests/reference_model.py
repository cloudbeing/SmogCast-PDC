"""Independent NumPy re-implementation of the SmogCast update, used ONLY to
check the C++ serial baseline. It is written differently on purpose (whole-array
NumPy slicing instead of loops) so that a bug in one is unlikely to be copied
into the other.

Usage: python3 reference_model.py <data_dir> <config> <cpp_final_pm25.csv>
Prints the maximum absolute and relative difference and exits 1 on failure.
"""
import csv, json, math, sys
import numpy as np

def read_cfg(path):
    cfg = {}
    for line in open(path):
        line = line.split("#")[0]
        if "=" in line:
            k, v = line.split("=", 1)
            cfg[k.strip()] = v.strip()
    return cfg

def main(data_dir, cfg_path, cpp_final):
    cfg = read_cfg(cfg_path)
    meta = json.load(open(f"{data_dir}/metadata.json"))
    R, C = meta["rows"], meta["columns"]
    hours = int(cfg.get("hours", 48))
    K = float(cfg.get("K", 50)); lam = float(cfg.get("lambda", 1e-5))
    umax = float(cfg.get("umax", 3)); vmax = float(cfg.get("vmax", 3))
    cfl = float(cfg.get("cfl", 0.9)); east = float(cfg.get("east_inflow", 120))
    dx = float(cfg.get("domain_km", 120)) * 1000.0 / C
    dt_max = cfl / ((umax + vmax) / dx + 4 * K / dx**2)
    nsteps = math.ceil(3600.0 / dt_max)
    dt = 3600.0 / nsteps

    init = np.loadtxt(f"{data_dir}/initial_conditions.csv", delimiter=",", skiprows=1)
    c = np.zeros((R, C)); c[init[:, 0].astype(int), init[:, 1].astype(int)] = init[:, 2]
    forcing = np.loadtxt(f"{data_dir}/hourly_forcing.csv", delimiter=",", skiprows=1)
    forcing = forcing.reshape(-1, R * C, 8)

    for h in range(hours):
        f = forcing[h]
        idx = (f[:, 1].astype(int), f[:, 2].astype(int))
        u = np.zeros((R, C)); v = np.zeros((R, C)); s = np.zeros((R, C))
        u[idx] = f[:, 4]; v[idx] = f[:, 5]; s[idx] = f[:, 3] / 3600.0
        for _ in range(nsteps):
            p = np.pad(c, 1, mode="edge")            # zero-gradient everywhere ...
            if east >= 0:
                p[1:-1, -1] = east                     # ... except fixed eastern inflow
            cc = p[1:-1, 1:-1]
            north, south = p[:-2, 1:-1], p[2:, 1:-1]
            west, eastn = p[1:-1, :-2], p[1:-1, 2:]
            diff = K * (north + south + west + eastn - 4 * cc) / dx**2
            ax = np.where(u > 0, u * (cc - west), u * (eastn - cc)) / dx
            ay = np.where(v > 0, v * (cc - north), v * (south - cc)) / dx
            c = cc + dt * (diff - ax - ay - lam * cc + s)

    cpp = np.loadtxt(cpp_final, delimiter=",", skiprows=1)
    other = np.zeros((R, C)); other[cpp[:, 0].astype(int), cpp[:, 1].astype(int)] = cpp[:, 2]
    abs_err = np.abs(other - c).max()
    rel_err = (np.abs(other - c) / np.maximum(np.abs(c), 1e-300)).max()
    print(f"grid {R}x{C}, {nsteps * hours} steps: max |cpp - numpy| = {abs_err:.3e}, max relative = {rel_err:.3e}")
    ok = rel_err < 1e-9
    print("PASS" if ok else "FAIL")
    return 0 if ok else 1

if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:4]))
